// Окно TMC_DN: прежние графики не изменились, фазовая диаграмма даёт известный ответ.
/// @file tst_tmc_dn.cpp
/// @brief Проверки окна TMC_DN на решётке с известной диаграммой.
///
/// Часть проверок (`tests`).
#include "c2DArray.h"
#include "langprobe.h"
#include "i18n/tmci18n.h"
#include "viewerprobe.h"

#include <QPainter>
#include <array>
#include <complex>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QMessageBox>
#include <QTableWidget>
#include <QTimer>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>

#include "arcwindow.h"
#include "echowindow.h"
#include "farwindow.h"
#include "knowndevices.h"
#include "phasetools.h"
#include "freqmapwindow.h"
#include "phasewindows.h"
#include "polarwindow.h"
#include "sensorwindow.h"

/// @brief Проверки окна TMC_DN.
class TestTmcDn : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Создаёт файл решётки: три излучателя, амплитуды и фазы разные.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();
    /// @brief График вместе с подписями кривых подгоняется под окно и под лист.
    void fitsWindow();
    /// @brief Окно «Параметры окна»: графики, картинка и данные активного документа.
    void viewportPanel();
    void language();
    /// @brief Цвета первых 16 кривых различимы между собой и на тёмном фоне.
    void curveColors();
    /// @brief Маркеры на графике: мышь, клавиши, таблица, прежнее поведение без маркеров.
    void markers();
    /// @brief Фазовая диаграмма трёх излучателей равна аргументу суммы полей; градусы и радианы согласованы.
    void phasePattern();
    /// @brief Один излучатель в начале координат — фаза постоянна; сдвинутый — k*d*sin(угла) без скачков.
    void singleEmitter();
    /// @brief Окно излучателей: фазы и амплитуды из файла, по номеру и по координате.
    void emitters();
    /// @brief Файл `.DAT` меняется при открытых окнах: диаграмма и фазы обновляются.
    void followsFile();
    /// @brief Масштаб и сдвиг не запускают полный расчёт заново, а значения равны полному расчёту; чужая правка документа читается.
    void ownWriteKeepsPattern();
    /// @brief Полярная диаграмма: те же значения, что на графике; цвет кривой; лепестки известной решётки.
    void polarEqualsGraph();
    /// @brief Луч на границе 0°/360° и решётка больше 400 излучателей.
    void polarSeamAndBigArray();
    /// @brief Файл `.DAT` меняется — полярная диаграмма обновляется, маркер остаётся; настройки сохраняются.
    void polarFollowsFile();
    /// @brief ДН, КНД и нормировка побитно равны прямой сумме по формуле при любом числе потоков.
    void threadsKeepNumbers_data();
    void threadsKeepNumbers();
    /// @brief Повторное открытие большой решётки берёт КНД из кэша; изменённый файл считается заново.
    void cacheKeepsDirectivity();
    /// @brief Одна команда открывает все частоты по порядку; лишние файлы не попадают, документы не портятся.
    void openAllFrequencies();
    /// @brief Карта «частота – угол»: строки равны диаграммам, пропуск частот пуст, луч сужается, щелчок выбирает угол.
    void frequencyMap();
    /// @brief КНД по частоте равен точному значению для синфазной решётки линейных источников.
    void directivityVersusFrequency();
    /// @brief ЭПР поворота по шагам: файлы находятся сами, значения и лепесток известны, виды и единицы переключаются.
    void farSensor();
    void echoAngles();
    /// @brief ЭПР обновляется по мере расчёта; недописанные файлы не показываются; пустая сцена меняется — пересчёт.
    void echoFollowsCalculation();
    /// @brief Имена файлов TPL Designer и комплекта, несколько целей, частоты отдельными файлами, `calib/empty.t`.
    void echoNames();
    /// @brief Геометрия цели из `.tpl`: сторона входа, направление поворота, кривая с той стороны, откуда приходит волна.
    void echoGeometry_data();
    /// @brief См. `echoGeometry_data`.
    void echoGeometry();

private:
    /// @brief Записывает файл `.t` с синусоидой на входе шириной 0,3 м.
    /// @param[in] name   имя файла относительно временной папки
    /// @param[in] ghz    частота, ГГц
    /// @param[in] gain   коэффициент отражения
    /// @param[in] total  длительность записи, нс
    void writeEcho(const QString &name, double ghz, double gain, double total = 10);
    /// @brief Записывает файл излучателей синфазной решётки вдоль оси Y.
    /// @param[in] file   имя файла
    /// @param[in] n      число излучателей
    /// @param[in] ghz    частота, ГГц
    /// @param[in] step   шаг, мм
    void writeRow(const QString &file, int n, double ghz, double step);
    /// @brief Записывает документ с одной кривой и диапазоном углов.
    /// @param[in] name  имя документа без расширения
    /// @param[in] file  файл излучателей
    /// @param[in] from  начало диапазона, градусы
    /// @param[in] to    конец диапазона
    /// @return Путь к документу.
    QString writeDocument(const QString &name, const QString &file, double from, double to);
    /// @brief Записывает файл решётки и документ с диапазоном -180 … 180°.
    /// @param[in] name   имя без расширения
    /// @param[in] lines  строки излучателей
    /// @return Путь к документу `.dop`.
    QString writeArray(const char *name, const QList<QByteArray> &lines);
    /// @brief Открывает файл и ждёт конца расчёта диаграммы (он идёт в своём потоке).
    /// @param[in] w     главное окно
    /// @param[in] path  документ `.dop`
    /// @return Вид; nullptr — расчёт не закончился за 20 с.
    CTMCGROUTView *openAndWait(MainWindow &w, const QString &path);

    /// Временная папка.
    QTemporaryDir m_dir;
    /// Документ решётки.
    QString m_array;
};

void TestTmcDn::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_array = m_dir.filePath(QStringLiteral("array.DAT"));
    probe::writeText(m_array,
                     "Frequence = 10 Ghz;\nN = 3;\n1.\n"
                     "1   X = 0 mm; Y = -15 mm; Amplitude = 1; Faza = 0 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n"
                     "2   X = 0 mm; Y = 0 mm; Amplitude = 2; Faza = 30 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n"
                     "3   X = 0 mm; Y = 15 mm; Amplitude = 1; Faza = -170 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n");
    // Диапазон углов задан явно: без документа вьювер берёт свои значения по умолчанию (1 … 10 рад).
    m_array = m_dir.filePath(QStringLiteral("array.dop"));
    probe::writeText(m_array, "#TMCGROTS\r\n#nXType 1\r\n#Xmin -180\r\n#Xmax 180\r\n#nAFlagX 1\r\n#nAFlagY 1\r\n"
                              "array.DAT array 1 1 1 1 1\r\n");
}

CTMCGROUTView *TestTmcDn::openAndWait(MainWindow &w, const QString &path)
{
    w.show();
    w.openDocument(path);
    CTMCGROUTView *v = probe::activeView(w);
    const bool done = v && QTest::qWaitFor([v]() {
        CTMCGROUTDoc *d = v->GetDocument();
        return v->tmcgrwin.nGraph > 0 && d->pcDirectionalPattern && v->tmcgrwin.psGraph
               && v->tmcgrwin.psGraph[0].nPoint > 0 && d->pcDirectionalPattern[0].GetdMax() > 0;
    }, 20000);
    QTest::qWait(300);   // последняя перерисовка из потока расчёта
    return done ? v : nullptr;
}

void TestTmcDn::markers()
{
    MainWindow w;
    QVERIFY(openAndWait(w, m_array));
    w.show();
    const QString wrong = probe::checkMarkers(w, 0);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

/// Язык: при английском интерфейсе во всех окнах нет русского текста — и если язык сменили при открытых окнах.
void TestTmcDn::language()
{
    QStringList bad;
    for (const bool switched : {false, true}) {
        tmci18n::setSetting(switched ? tmci18n::Lang::Ru : tmci18n::Lang::En);
        const QString how = switched ? QStringLiteral("смена языка") : QStringLiteral("сразу");
        MainWindow w;
        w.show();
        QVERIFY(openAndWait(w, m_array));
        for (const char *name : {"actionPolarPattern", "actionFrequencyMap", "actionPhasePattern", "actionEmitters", "actionMarkerTable"})
            probe::action(w, name)->trigger();
        w.openFar(m_dir.filePath(QStringLiteral("array.DAT")));
        for (ChartWidget *c : w.findChildren<ChartWidget *>())
            c->openSettings();
        QTest::qWait(150);
        if (switched)
            tmci18n::setSetting(tmci18n::Lang::En);
        QTest::qWait(150);
        bad += langprobe::russianTexts(how);
        for (CurveWindow *c : w.findChildren<CurveWindow *>())
            if (c->plot()->dataAsText().contains(QRegularExpression(QStringLiteral("[\\x{0400}-\\x{04FF}]"))))
                bad << how + QStringLiteral(" | график ") + c->objectName() + QStringLiteral(" | ") + c->plot()->dataAsText().section(QLatin1Char('\n'), 0, 0);
        QVERIFY(probe::withViewport(w, [&](QDialog *) { bad += langprobe::russianTexts(how + QStringLiteral(", Viewport")); }));
    }
    langprobe::report(bad);
    tmci18n::setSetting(tmci18n::Lang::System);
    QVERIFY2(bad.isEmpty(), qPrintable(QStringLiteral("%1: ").arg(bad.size()) + bad.mid(0, 5).join(QStringLiteral("; "))));
}

void TestTmcDn::viewportPanel()
{
    MainWindow w;
    CTMCGROUTView *v = openAndWait(w, m_array);
    QVERIFY(v);
    probe::setYType(v, 0);
    const QString wrong = probe::checkViewport(w, {{"actionPolarPattern", "polarWindow"}, {"actionFrequencyMap", "frequencyMapWindow"}, {"actionDirectivity", "frequencyMapWindow"}, {"actionPhasePattern", "phasePattern"},
                                                   {"actionEmitters", "emitterPhases"}},
                                               "IDC_GREDIT_SFILENAME6", m_dir.filePath(QStringLiteral("array.png")));
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcDn::fitsWindow()
{
    MainWindow w;
    QVERIFY(openAndWait(w, m_array));
    w.show();
    const QString wrong = probe::checkAutoFit(w);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcDn::legacyGraphsUnchanged()
{
    MainWindow w;
    CTMCGROUTView *v = openAndWait(w, m_array);
    QVERIFY(v);
    QString all;
    for (int y = 0; y <= 5; ++y) {
        probe::setYType(v, y);
        all += probe::dump(v, 3);
    }
    const QString diff = probe::compareWithReference("tmc_dn_5.1.0.txt", all);
    QVERIFY2(diff.isEmpty(), qPrintable(diff));
}

QString TestTmcDn::writeArray(const char *name, const QList<QByteArray> &lines)
{
    const QString base = m_dir.filePath(QString::fromLatin1(name));
    QByteArray t = "Frequence = 10 Ghz;\nN = " + QByteArray::number(lines.size()) + ";\n1.\n";
    for (int i = 0; i < lines.size(); ++i)
        t += QByteArray::number(i + 1) + "   " + lines[i] + "; FiMin = 0 degree; FiMax = 360 degree; 1.\n";
    probe::writeText(base + QStringLiteral(".DAT"), t);
    probe::writeText(base + QStringLiteral(".dop"), QByteArray("#TMCGROTS\r\n#nXType 1\r\n#Xmin -180\r\n#Xmax 180\r\n#nAFlagX 1\r\n#nAFlagY 1\r\n")
                                                        + name + ".DAT " + name + " 1 1 1 1 1\r\n");
    return base + QStringLiteral(".dop");
}

void TestTmcDn::phasePattern()
{
    MainWindow w;
    QVERIFY(openAndWait(w, m_array));
    probe::action(w, "actionPhasePattern")->trigger();
    PhasePatternWindow *d = w.findChild<PhasePatternWindow *>();
    QVERIFY(d);
    const PlotSeries deg = d->plot()->series()[0];
    QCOMPARE(deg.y.size(), size_t(400));
    const double k = 2 * known::kPi * 10e9 / known::kC, rad = known::kPi / 180;
    for (size_t i = 0; i < deg.y.size(); ++i) {
        std::complex<double> f;
        const double ys[] = {-0.015, 0, 0.015}, amp[] = {1, 2, 1}, ph[] = {0, 30, -170};
        for (int n = 0; n < 3; ++n)
            f += std::polar(amp[n], ph[n] * rad + k * ys[n] * std::sin(deg.x[i] * rad));
        QVERIFY2(std::fabs(tmcphase::wrapSigned(deg.y[i] - std::arg(f) / rad, 360)) < 0.05,
                 qPrintable(QStringLiteral("угол %1: %2, ждали %3").arg(deg.x[i]).arg(deg.y[i]).arg(std::arg(f) / rad)));
        QVERIFY(deg.y[i] > -180.0 && deg.y[i] <= 180.0);
    }
    d->findChild<QComboBox *>(QStringLiteral("units"))->setCurrentIndex(1);
    for (size_t i = 0; i < deg.y.size(); ++i)
        QVERIFY(std::fabs(d->plot()->series()[0].y[i] - deg.y[i] * rad) < 1e-9);
    QVERIFY(!d->grab().isNull());
}

void TestTmcDn::singleEmitter()
{
    for (const double shift : {0.0, 90.0}) {
        const QString doc = writeArray(shift == 0 ? "centre" : "shifted",
                                       {"X = 0 mm; Y = " + QByteArray::number(shift) + " mm; Amplitude = 1; Faza = 40 degree"});
        MainWindow w;
        QVERIFY(openAndWait(w, doc));
        probe::action(w, "actionPhasePattern")->trigger();
        PhasePatternWindow *d = w.findChild<PhasePatternWindow *>();
        d->findChild<QCheckBox *>(QStringLiteral("continuous"))->setChecked(true);
        const PlotSeries s = d->plot()->series()[0];
        const double kd = 360.0 * 10e9 / known::kC * shift * 1e-3;   // около трёх оборотов при 90 мм
        for (size_t i = 0; i < s.y.size(); ++i)
            QVERIFY2(std::fabs(s.y[i] - s.y[0] - kd * (std::sin(s.x[i] * known::kPi / 180) - std::sin(s.x[0] * known::kPi / 180))) < 0.05,
                     qPrintable(QStringLiteral("сдвиг %1, угол %2: %3").arg(shift).arg(s.x[i]).arg(s.y[i])));
        QVERIFY(std::fabs(tmcphase::wrapSigned(s.y[0] - 40 - kd * std::sin(s.x[0] * known::kPi / 180), 360)) < 0.05);
    }
}

void TestTmcDn::emitters()
{
    MainWindow w;
    QVERIFY(openAndWait(w, m_array));
    probe::action(w, "actionEmitters")->trigger();
    EmitterWindow *d = w.findChild<EmitterWindow *>();
    QVERIFY(d);
    const auto equals = [](const std::vector<double> &v, const std::vector<double> &want) {
        for (size_t i = 0; i < want.size(); ++i)
            if (v.size() != want.size() || std::fabs(v[i] - want[i]) > 1e-3)
                return false;
        return true;
    };
    QVERIFY(equals(d->plot()->series()[0].y, {0, 30, -170}));
    QVERIFY(equals(d->plot()->series()[0].x, {1, 2, 3}));
    d->findChild<QComboBox *>(QStringLiteral("axis"))->setCurrentIndex(2);
    QVERIFY(equals(d->plot()->series()[0].x, {-15, 0, 15}));
    d->findChild<QComboBox *>(QStringLiteral("value"))->setCurrentIndex(1);
    QVERIFY(equals(d->plot()->series()[0].y, {0, 30, 190}));
    d->findChild<QComboBox *>(QStringLiteral("value"))->setCurrentIndex(2);
    QVERIFY(equals(d->plot()->series()[0].y, {1, 2, 1}));
    QVERIFY(!d->grab().isNull());
}

void TestTmcDn::followsFile()
{
    const QString doc = writeArray("live", {"X = 0 mm; Y = 0 mm; Amplitude = 1; Faza = 10 degree"});
    MainWindow w;
    QVERIFY(openAndWait(w, doc));
    probe::action(w, "actionPhasePattern")->trigger();
    probe::action(w, "actionEmitters")->trigger();
    PhasePatternWindow *p = w.findChild<PhasePatternWindow *>();
    EmitterWindow *e = w.findChild<EmitterWindow *>();
    QVERIFY(std::fabs(p->plot()->series()[0].y[7] - 10) < 1e-3);
    // Модуль ДН тот же, меняется только фаза: окно должно заметить и это.
    writeArray("live", {"X = 0 mm; Y = 0 mm; Amplitude = 1; Faza = 75 degree"});
    QTRY_VERIFY_WITH_TIMEOUT(!p->plot()->series().isEmpty() && std::fabs(p->plot()->series()[0].y[7] - 75) < 1e-3, 8000);
    QTRY_VERIFY_WITH_TIMEOUT(!e->plot()->series().isEmpty() && std::fabs(e->plot()->series()[0].y[0] - 75) < 1e-3, 4000);
}

void TestTmcDn::ownWriteKeepsPattern()
{
    const QString doc = m_dir.filePath(QStringLiteral("own.dop"));
    QVERIFY(QFile::copy(m_array, doc));
    MainWindow w;
    CTMCGROUTView *v = openAndWait(w, doc);
    QVERIFY(v);
    const auto press = [&w](const char *text) {
        for (QAction *a : w.findChildren<QAction *>())
            if (a->text().remove(QLatin1Char('&')) == QLatin1String(text))
                return a->trigger();
        QFAIL(text);
    };
    // Толщину линии задаёт чтение документа: своё значение пропадёт, если документ прочитан заново.
    const int mark = 77;
    for (const char *command : {"Auto Y size", "Auto X size", "Zoom +X", "Zoom -Y", "Zoom +"}) {
        press(command);
        v->GetDocument()->grdoc.psGraph[0].LineWidth = mark;
        QTest::qWait(2600);
        QVERIFY2(v->GetDocument()->grdoc.psGraph[0].LineWidth == mark, command);
    }
    const TMC_GR_DOC1_DN *g = v->GetDocument()->grdoc.psGraph;
    const std::vector<double> angle(g->pFreq, g->pFreq + g->nPoint);
    std::vector<double> level;
    for (int i = 0; i < g->nPoint; ++i)
        level.push_back(g->pSmatr[i].x);
    QVERIFY2(std::fabs(angle.front() * 180 / 3.141592653589 - v->GetDocument()->grdoc.Xmin) < 1e-3, qPrintable(QString::number(angle.front())));
    press("Redraw data");
    QTRY_VERIFY_WITH_TIMEOUT(v->GetDocument()->grdoc.nGraph > 0 && v->GetDocument()->grdoc.psGraph[0].LineWidth != mark && v->tmcgrwin.psGraph[0].nPoint > 0, 10000);
    QTest::qWait(300);
    g = v->GetDocument()->grdoc.psGraph;
    QCOMPARE(size_t(g->nPoint), angle.size());
    for (int i = 0; i < g->nPoint; ++i)
        QVERIFY(std::fabs(g->pFreq[i] - angle[i]) < 1e-4 && std::fabs(g->pSmatr[i].x - level[i]) < 1e-3);
    // Документ изменила другая программа.
    v->GetDocument()->grdoc.psGraph[0].LineWidth = mark;
    probe::writeText(doc, "#TMCGROTS\r\n#nXType 1\r\n#Xmin -40\r\n#Xmax 40\r\narray.DAT array 1 1 1 1 1\r\n");
    QTRY_VERIFY_WITH_TIMEOUT(v->GetDocument()->grdoc.nGraph > 0 && v->GetDocument()->grdoc.psGraph[0].LineWidth != mark, 6000);
}

void TestTmcDn::writeRow(const QString &file, int n, double ghz, double step)
{
    QByteArray t = "Frequence = " + QByteArray::number(ghz) + " Ghz;\nN = " + QByteArray::number(n) + ";\n1.\n";
    for (int i = 0; i < n; ++i)
        t += QByteArray::number(i + 1) + "   X = 0 mm; Y = " + QByteArray::number((i - (n - 1) / 2.0) * step, 'g', 10)
             + " mm; Amplitude = 1; Faza = 0 degree; FiMin = -90 degree; FiMax = 90 degree; 1.\n";
    probe::writeText(m_dir.filePath(file), t);
}

QString TestTmcDn::writeDocument(const QString &name, const QString &file, double from, double to)
{
    const QString path = m_dir.filePath(name + QStringLiteral(".dop"));
    probe::writeText(path, "#TMCGROTS\r\n#nXType 1\r\n#Xmin " + QByteArray::number(from) + "\r\n#Xmax " + QByteArray::number(to)
                               + "\r\n#nAFlagX 1\r\n#nAFlagY 1\r\n" + file.toLocal8Bit() + " " + name.toLocal8Bit() + " 1 1 1 1 1\r\n");
    return path;
}

void TestTmcDn::polarEqualsGraph()
{
    MainWindow w;
    CTMCGROUTView *v = openAndWait(w, m_array);
    QVERIFY(v);
    probe::action(w, "actionPolarPattern")->trigger();
    PolarWindow *p = w.findChild<PolarWindow *>();
    QVERIFY(p);
    const PolarPattern f = p->chart()->patterns()[0];
    const auto &g = v->GetDocument()->grdoc.psGraph[0];
    QCOMPARE(int(f.angle.size()), g.nPoint);
    const double k = 2 * known::kPi * 10e9 / known::kC, rad = known::kPi / 180;
    double worst = 0, scale = 0;
    for (int i = 0; i < g.nPoint; ++i) {
        // Обычный график рисует pSmatr[].x от угла pFreq[].
        QVERIFY2(std::fabs(f.value[size_t(i)] - g.pSmatr[i].x) < 1e-9, qPrintable(QString::number(i)));
        QVERIFY(std::fabs(f.angle[size_t(i)] * rad - g.pFreq[i]) < 1e-9 || std::fabs(f.angle[size_t(i)] - g.pFreq[i]) < 1e-9);
        std::complex<double> sum;
        const double ys[] = {-0.015, 0, 0.015}, amp[] = {1, 2, 1}, ph[] = {0, 30, -170};
        for (int n = 0; n < 3; ++n)
            sum += std::polar(amp[n], ph[n] * rad + k * ys[n] * std::sin(f.angle[size_t(i)] * rad));
        if (i == 0)
            scale = f.value[0] / std::abs(sum);
        worst = std::max(worst, std::fabs(f.value[size_t(i)] - scale * std::abs(sum)));
    }
    QVERIFY2(worst < 1e-4, qPrintable(QString::number(worst)));
    // Сравнение с тем, что обычный график рисует в нормированных видах: |F| и децибелы.
    for (const int type : {TMC_GROTS_TYPE_PHAS_R, TMC_GROTS_TYPE_PHAS_G}) {
        probe::setYType(v, type);
        const auto &drawn = v->tmcgrwin.psGraph[0];
        QCOMPARE(drawn.nPoint, int(f.angle.size()));
        for (int i = 0; i < drawn.nPoint; ++i) {
            const double polar = p->chart()->valueOf(std::abs(p->chart()->curves()[0].point[size_t(i)]));
            const double expected = type == TMC_GROTS_TYPE_PHAS_R ? double(drawn.pPoint[i].y) : std::pow(10.0, drawn.pPoint[i].y / 20);
            QVERIFY2(std::fabs(polar - expected) < 1e-6 || expected < 0.01, qPrintable(QStringLiteral("%1: %2 и %3").arg(i).arg(polar).arg(expected)));
        }
    }
    QCOMPARE(f.color, TmcPenColor(COLORREF(g.LineColor)));
    QCOMPARE(f.name, QStringLiteral("array"));
}

void TestTmcDn::polarSeamAndBigArray()
{
    // 10 излучателей через полволны: 10,19° по уровню -3 дБ, боковой лепесток -12,97 дБ.
    writeRow(QStringLiteral("row10.DAT"), 10, 10, 1000 * known::kC / 10e9 / 2);
    // 500 излучателей через 1/25 длины волны: раскрыв 20 длин волн, ширина 0,886/20 рад = 2,54°, -13,26 дБ.
    writeRow(QStringLiteral("row500.DAT"), 500, 10, 1000 * known::kC / 10e9 / 25);
    const struct { const char *file; double from, to, width, side; } cases[] = {
        {"row10.DAT", 0, 360, 10.19, -12.97}, {"row10.DAT", -180, 180, 10.19, -12.97}, {"row500.DAT", -180, 180, 2.54, -13.26}};
    int n = 0;
    for (const auto &c : cases) {
        MainWindow w;
        QVERIFY(openAndWait(w, writeDocument(QStringLiteral("row_%1").arg(n++), QString::fromLatin1(c.file), c.from, c.to)));
        probe::action(w, "actionPolarPattern")->trigger();
        PolarWindow *p = w.findChild<PolarWindow *>();
        const QTableWidget *t = p->findChild<QTableWidget *>(QStringLiteral("lobes"));
        const double at = t->item(0, 1)->text().toDouble();
        QVERIFY2(std::min(std::fabs(at), std::fabs(at - 360)) < 0.2, qPrintable(t->item(0, 1)->text()));
        QVERIFY2(std::fabs(t->item(0, 2)->text().toDouble() - c.width) < 0.06 * c.width, qPrintable(t->item(0, 2)->text()));
        QVERIFY2(std::fabs(t->item(0, 4)->text().toDouble() - c.side) < 0.35, qPrintable(t->item(0, 4)->text()));
    }
}

/// @brief Модуль и мощность поля прямой суммой, без подготовки излучателей: эталон для `threadsKeepNumbers`.
static std::complex<double> directSum(const std::vector<std::array<double, 7>> &e, double ghz, double angle)
{
    double re = 0, im = 0;
    for (const auto &[x, y, a, f, from, to, type] : e) {
        cIzl one;
        one.SetdAmplituda(a);
        one.SetdFimin(from);
        one.SetdFimax(to);
        char law[3][8] = {"1.", "sin(f)", "cos(f)"};
        one.SetcsEmitterDirectPat(law[int(type)]);
        const double amp = one.GetdAmplituda(angle);
        const double phase = f + 2 * 3.141592653589 * (ghz * 1000000000) * std::sqrt(x * x + y * y) * std::cos(angle - std::atan2(y, x)) / 299792458.;
        re += amp * std::cos(phase);
        im += amp * std::sin(phase);
    }
    return {re, im};
}

void TestTmcDn::threadsKeepNumbers_data()
{
    QTest::addColumn<int>("count");
    QTest::newRow("3") << 3;
    QTest::newRow("60") << 60;
    QTest::newRow("400") << 400;
    QTest::newRow("401") << 401;
    QTest::newRow("900") << 900;
}

void TestTmcDn::threadsKeepNumbers()
{
    QFETCH(int, count);
    const double ghz = 5.5;
    std::vector<std::array<double, 7>> e;
    QByteArray t = "Frequence = 5.5 Ghz;\nN = " + QByteArray::number(count) + ";\n1.\n";
    const char *law[] = {"1.", "sin(f)", "cos(f)"};
    const int from[] = {-90, 0, 170, -180, 300}, to[] = {90, 180, -10, 360, 30};
    for (int i = 0; i < count; ++i) {
        const int x = (i * 37) % 201 - 100, y = (i * 53) % 181 - 90, a = i % 7, f = (i * 71) % 360 - 180;
        t += QByteArray::number(i + 1) + "   X = " + QByteArray::number(x) + " mm; Y = " + QByteArray::number(y) + " mm; Amplitude = "
             + QByteArray::number(a) + "; Faza = " + QByteArray::number(f) + " degree; FiMin = " + QByteArray::number(from[i % 5])
             + " degree; FiMax = " + QByteArray::number(to[i % 5]) + " degree; " + law[i % 3] + "\n";
        e.push_back({x / 1000., y / 1000., double(a), f * 3.141592653589 / 180., from[i % 5] * 3.141592653589 / 180.,
                     to[i % 5] * 3.141592653589 / 180., double(i % 3)});
    }
    double knd = 0;
    for (const int threads : {1, 2, 7, 0}) {
        const QString path = m_dir.filePath(QStringLiteral("threads_%1_%2.DAT").arg(count).arg(threads));   // свой файл: без кэша
        probe::writeText(path, t);
        c2DArray::nThreads = threads;
        c2DArray d;
        QByteArray in = path.toLocal8Bit(), out = in + "~~tempDia";
        d.CalculateDiagrNapr(in.data(), out.data());
        c2DArray::nThreads = 0;
        QVERIFY2(!d.IsError(), d.GetError());
        QCOMPARE(int(d.iN), d.GetnAngle());
        for (int i = 0; i < d.GetnAngle(); ++i) {
            const std::complex<double> f = directSum(e, ghz, d.GetdAngle(i));
            // Те же действия, что в программе: равенство точное, а не «с допуском».
            QVERIFY2(d.GetdAmplitudeDiagrNapr(i) == std::sqrt(f.real() * f.real() + f.imag() * f.imag()) / d.GetdMax(), qPrintable(QString::number(i)));
            QVERIFY(d.GetdFazaDiagrNapr(i) == std::atan2(f.imag(), f.real()));
        }
        if (threads == 1)
            knd = d.GetKnd();
        QVERIFY(d.GetKnd() == knd && knd > 0);
    }
}

void TestTmcDn::cacheKeepsDirectivity()
{
    writeRow(QStringLiteral("cache.DAT"), 700, 10, 2);
    QByteArray in = m_dir.filePath(QStringLiteral("cache.DAT")).toLocal8Bit(), out = in + "~~tempDia";
    const auto open = [&](double *knd, double *power) {
        c2DArray d;
        d.CalculateDiagrNapr(in.data(), out.data());
        *knd = d.GetKnd();
        *power = d.GetKip();
        return !d.IsError();
    };
    const auto cached = [&]() {
        QFile c(QString::fromLocal8Bit(in) + QStringLiteral("_Temp1"));
        return c.open(QIODevice::ReadOnly) ? c.readAll() : QByteArray();
    };
    double knd[4], power[4];
    QVERIFY(open(&knd[0], &power[0]));
    const QByteArray curve = cached();
    QVERIFY(open(&knd[1], &power[1]));
    QVERIFY(!curve.isEmpty() && cached() == curve);   // повторное открытие кэш не портит
    QVERIFY(knd[0] == knd[1] && power[0] == power[1]);
    // КНД действительно берётся из подписи: правим её и видим правку; строка прежней версии — счёт заново.
    const QString sign = QString::fromLocal8Bit(in) + QStringLiteral("_Temp1.chk");
    QFile f(sign);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray first = f.readLine();
    f.close();
    probe::writeText(sign, first + "KND 12.5; Power 3;\n");
    QVERIFY(open(&knd[2], &power[2]));
    QCOMPARE(knd[2], 12.5);
    probe::writeText(sign, first);
    QVERIFY(open(&knd[2], &power[2]) && knd[2] == knd[0] && power[2] == power[0]);
    // Другой файл .DAT — кэш не годен.
    writeRow(QStringLiteral("cache.DAT"), 750, 10, 2);
    QVERIFY(open(&knd[3], &power[3]));
    QVERIFY(std::fabs(knd[3] / knd[0] - 1) > 0.01);
}

void TestTmcDn::polarFollowsFile()
{
    writeRow(QStringLiteral("grow.DAT"), 4, 10, 15);
    MainWindow w;
    QVERIFY(openAndWait(w, writeDocument(QStringLiteral("grow"), QStringLiteral("grow.DAT"), -180, 180)));
    probe::action(w, "actionPolarPattern")->trigger();
    PolarWindow *p = w.findChild<PolarWindow *>();
    p->chart()->addMarker(0, 10);
    const QTableWidget *t = p->findChild<QTableWidget *>(QStringLiteral("lobes"));
    const double before = t->item(0, 2)->text().toDouble();
    writeRow(QStringLiteral("grow.DAT"), 8, 10, 15);
    QTRY_VERIFY_WITH_TIMEOUT(t->rowCount() == 1 && t->item(0, 2)->text().toDouble() < 0.6 * before, 12000);
    QCOMPARE(p->chart()->markers().size(), 1);
    QVERIFY(p->chart()->pointOf(p->chart()->markers()[0]) >= 0);

    p->findChild<QComboBox *>(QStringLiteral("scale"))->setCurrentIndex(0);
    p->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-10);
    p->close();
    QTRY_VERIFY(!w.findChild<PolarWindow *>());
    probe::action(w, "actionPolarPattern")->trigger();
    p = w.findChild<PolarWindow *>();
    QCOMPARE(p->findChild<QComboBox *>(QStringLiteral("scale"))->currentIndex(), 0);
    QCOMPARE(p->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->value(), -10.0);
}

void TestTmcDn::frequencyMap()
{
    for (const int mhz : {8000, 8500, 9000, 9500, 10000, 12000})    // 10,5–11,5 ГГц пропущены
        writeRow(QStringLiteral("map_%1MHz.DAT").arg(mhz), 8, mhz / 1000.0, 15);
    MainWindow w;
    w.show();
    w.openAllFrequencies(m_dir.filePath(QStringLiteral("map_8000MHz.DAT")));
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    CTMCGROUTDoc *d = v->GetDocument();
    QVERIFY(QTest::qWaitFor([d]() { return d->pcDirectionalPattern && d->pcDirectionalPattern[5].GetdMax() > 0; }, 20000));
    QTest::qWait(300);
    probe::action(w, "actionFrequencyMap")->trigger();
    FrequencyMapWindow *m = w.findChild<FrequencyMapWindow *>();
    QVERIFY(m->map()->isVisibleTo(m) && !m->plot()->isVisibleTo(m));
    const tmcsens::Grid &g = m->map()->data();
    QCOMPARE(g.ny, 9);
    QVERIFY(std::fabs(g.y0 - 8) < 1e-9 && std::fabs(g.dy - 0.5) < 1e-9);
    for (int j = 0; j < 9; ++j) {
        float top = -1e9f;
        for (int i = 0; i < g.nx; ++i)
            top = std::isnan(g.at(i, j)) ? top : std::max(top, g.at(i, j));
        QVERIFY2(j >= 5 && j < 8 ? top < -1e8f : std::fabs(top) < 0.01f, qPrintable(QStringLiteral("%1 %2").arg(j).arg(top)));
    }
    // Таблица: ширина луча обратно пропорциональна частоте.
    const QTableWidget *t = m->findChild<QTableWidget *>();
    QCOMPARE(t->rowCount(), 6);
    const double ratio = t->item(0, 2)->text().toDouble() / t->item(5, 2)->text().toDouble();
    QVERIFY2(std::fabs(ratio - 1.5) < 0.06, qPrintable(QString::number(ratio)));
    // Общий максимум: самая сильная частота на нуле, остальные — ниже.
    m->findChild<QComboBox *>(QStringLiteral("reference"))->setCurrentIndex(1);
    float most = -1e9f;
    for (const float x : m->map()->data().v)
        most = std::isnan(x) ? most : std::max(most, x);
    QVERIFY(std::fabs(most) < 0.01f);
    m->findChild<QComboBox *>(QStringLiteral("reference"))->setCurrentIndex(0);
    QVERIFY(!m->grab().isNull());
    QComboBox *view = m->findChild<QComboBox *>(QStringLiteral("view"));
    view->setCurrentIndex(FREQ_VIEW_SURFACE);
    QVERIFY(m->map()->surface() && !m->grab().isNull());
    view->setCurrentIndex(FREQ_VIEW_BEAM);
    QVERIFY(m->plot()->isVisibleTo(m) && !m->map()->isVisibleTo(m));
    QCOMPARE(m->plot()->series().size(), 4);
    QVERIFY(m->plot()->series()[3].right && m->plot()->series()[3].y[0] > m->plot()->series()[3].y[5]);
    // Щелчок по карте.
    view->setCurrentIndex(FREQ_VIEW_MAP);
    emit m->map()->picked(t->item(0, 1)->text().toDouble(), 8);
    QCOMPARE(view->currentIndex(), int(FREQ_VIEW_ANGLE));
    QCOMPARE(m->plot()->series()[0].y.size(), size_t(6));
    QVERIFY(std::fabs(m->plot()->series()[0].y[0]) < 0.05);
    view->setCurrentIndex(FREQ_VIEW_MAP);
    // Одна частота: подсказка вместо карты.
    MainWindow one;
    QVERIFY(openAndWait(one, m_array));
    probe::action(one, "actionFrequencyMap")->trigger();
    FrequencyMapWindow *n = one.findChild<FrequencyMapWindow *>();
    QVERIFY(n->map()->data().v.empty() && !n->note().isEmpty() && !n->grab().isNull());
}

void TestTmcDn::directivityVersusFrequency()
{
    const QList<int> list{6000, 8000, 10000, 12000};
    const int n = 6;
    const double step = 0.015;
    for (const int mhz : list) {
        QByteArray t = "Frequence = " + QByteArray::number(mhz / 1000.0) + " Ghz;\nN = " + QByteArray::number(n) + ";\n1.\n";
        for (int i = 0; i < n; ++i)
            t += QByteArray::number(i + 1) + "   X = 0 mm; Y = " + QByteArray::number((i - (n - 1) / 2.0) * step * 1000, 'g', 10)
                 + " mm; Amplitude = 1; Faza = 0 degree; FiMin = 0 degree; FiMax = 360 degree; 1.\n";
        probe::writeText(m_dir.filePath(QStringLiteral("knd_%1MHz.DAT").arg(mhz)), t);
    }
    MainWindow w;
    w.show();
    w.openAllFrequencies(m_dir.filePath(QStringLiteral("knd_6000MHz.DAT")));
    CTMCGROUTDoc *d = probe::activeView(w)->GetDocument();
    QVERIFY(QTest::qWaitFor([d]() { return d->pcDirectionalPattern && d->pcDirectionalPattern[3].GetdMax() > 0; }, 20000));
    QTest::qWait(300);
    const int saved = AfxGetApp()->GetProfileInt("Settings", "FreqMapView", 0);
    probe::action(w, "actionDirectivity")->trigger();
    FrequencyMapWindow *m = w.findChildren<FrequencyMapWindow *>().last();
    QCOMPARE(m->findChild<QComboBox *>(QStringLiteral("view"))->currentIndex(), int(FREQ_VIEW_DIRECTIVITY));
    QCOMPARE(int(AfxGetApp()->GetProfileInt("Settings", "FreqMapView", 0)), saved);
    QVERIFY(m->plot()->isVisibleTo(m) && !m->map()->isVisibleTo(m));
    const PlotSeries s = m->plot()->series()[0];
    QCOMPARE(s.y.size(), size_t(4));
    const QTableWidget *t = m->findChild<QTableWidget *>();
    for (int k = 0; k < 4; ++k) {
        // Среднее |F|^2 по кругу: N + 2*sum (N - m)*J0(k*d*m).
        double mean = n;
        for (int j = 1; j < n; ++j)
            mean += 2 * (n - j) * std::cyl_bessel_j(0.0, 2 * known::kPi * list[k] * 1e6 / known::kC * step * j);
        const double exact = 10 * std::log10(n * n / mean);
        QVERIFY2(std::fabs(s.y[size_t(k)] - exact) < 0.005, qPrintable(QStringLiteral("%1 ГГц: %2, точно %3").arg(s.x[size_t(k)]).arg(s.y[size_t(k)]).arg(exact)));
        QVERIFY(std::fabs(t->item(k, 5)->text().toDouble() - exact) < 0.01);
        QVERIFY(std::fabs(t->item(k, 6)->text().toDouble() / (n * n / mean) - 1) < 0.002);
        // То же число — в подписи главного графика.
        QCOMPARE(s.y[size_t(k)], d->pcDirectionalPattern[k].GetKnd_dB());
    }
    QVERIFY(!m->grab().isNull());
}

void TestTmcDn::openAllFrequencies()
{
    for (const double ghz : {10.0, 9.0, 11.5})
        writeRow(QStringLiteral("ant_%1MHz.DAT").arg(ghz * 1000), 6, ghz, 15);
    writeRow(QStringLiteral("ant_9000.5MHz.DAT"), 6, 9.0005, 15);   // другой расчёт: иное число знаков
    writeRow(QStringLiteral("ant2_9000MHz.DAT"), 6, 9, 15);         // другое задание
    writeRow(QStringLiteral("ant.DAT"), 6, 9, 15);
    const QString first = m_dir.filePath(QStringLiteral("ant_10000MHz.DAT"));

    QString document;
    {
        MainWindow w;
        w.show();
        w.openAllFrequencies(first);
        CTMCGROUTView *v = probe::activeView(w);
        QVERIFY(v);
        CTMCGROUTDoc *d = v->GetDocument();
        QCOMPARE(d->grdoc.nGraph, 3);
        QVERIFY(QTest::qWaitFor([d]() { return d->pcDirectionalPattern && d->pcDirectionalPattern[2].GetdMax() > 0; }, 20000));
        QTest::qWait(300);
        const char *names[] = {"9GHz", "10GHz", "11.5GHz"};
        double width = 1000;
        probe::action(w, "actionPolarPattern")->trigger();
        const QTableWidget *t = w.findChild<PolarWindow *>()->findChild<QTableWidget *>(QStringLiteral("lobes"));
        QCOMPARE(t->rowCount(), 3);
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(QString::fromLocal8Bit(d->grdoc.psGraph[i].szGrapPodp), QString::fromLatin1(names[i]));
            QVERIFY(t->item(i, 2)->text().toDouble() < width);   // с частотой луч сужается
            width = t->item(i, 2)->text().toDouble();
        }
        document = QString::fromLocal8Bit(d->GetPathName());
    }
    QCOMPARE(QFileInfo(document).fileName(), QStringLiteral("ant_all.dop"));

    const auto documents = [this]() { return QDir(m_dir.path()).entryList({QStringLiteral("ant_all*.dop")}); };
    // Настроенный документ с тем же набором открывается без изменений.
    QFile f(document);
    QVERIFY(f.open(QIODevice::Append) && f.write("#nYType 0\n") > 0);
    f.close();
    const auto content = [](const QString &path) { QFile q(path); return q.open(QIODevice::ReadOnly) ? q.readAll() : QByteArray(); };
    const QByteArray tuned = content(document);
    {
        MainWindow w;
        w.show();
        w.openAllFrequencies(first);
        QVERIFY(probe::activeView(w));
        QTest::qWait(500);
        QCOMPARE(documents().size(), 1);
        QCOMPARE(content(document), tuned);
    }
    // Набор изменился: новый документ, прежний цел.
    writeRow(QStringLiteral("ant_12000MHz.DAT"), 6, 12, 15);
    {
        MainWindow w;
        w.show();
        w.openAllFrequencies(first);
        QVERIFY(probe::activeView(w));
        QTest::qWait(500);
        QCOMPARE(probe::activeView(w)->GetDocument()->grdoc.nGraph, 4);
        QCOMPARE(documents().size(), 2);
        QCOMPARE(content(document), tuned);
    }
    // Не набор и имя с пробелом: сообщение, окно документа не появляется, файл не создаётся.
    writeRow(QStringLiteral("my ant_9000MHz.DAT"), 6, 9, 15);
    for (const char *wrong : {"ant.DAT", "my ant_9000MHz.DAT"}) {
        MainWindow w;
        w.show();
        QString message;
        QTimer::singleShot(200, &w, [&message]() {
            if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                message = box->text();
                box->accept();
            }
        });
        w.openAllFrequencies(m_dir.filePath(QString::fromLatin1(wrong)));
        QVERIFY2(message.contains(QString::fromLatin1(wrong)), wrong);
        QVERIFY(!probe::activeView(w));
    }
    QVERIFY(QDir(m_dir.path()).entryList({QStringLiteral("my ant*.dop")}).isEmpty());
}

/// @brief Точка входа: настройки — во временной папке, окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
void TestTmcDn::writeEcho(const QString &name, double ghz, double gain, double total)
{
    QByteArray text = "#TMC_GROTS_Wideband 0\n#TMC_GROTS_Port 4 0.001 0.3 " + QByteArray::number(ghz * 1e9, 'g', 12) + " 0\n";
    for (int i = 0; i * 0.01 <= total + 1e-9; ++i) {
        const double u = std::sin(2 * 3.14159265358979323846 * ghz * i * 0.01);
        text += QString::asprintf("%d %.9e 4 %.9g %.9g\n", i, i * 1e-11, u, gain * u).toLatin1();
    }
    const QString path = m_dir.filePath(name);
    QDir().mkpath(QFileInfo(path).absolutePath());
    probe::writeText(path, text);
}

void TestTmcDn::curveColors()
{
    CTMCGROUTDoc doc;
    QList<QColor> all{QColor(0x0a, 0x0e, 0x16)};    // фон
    for (const auto &g : doc.sGrDoc) {
        const QColor c = TmcPenColor(COLORREF(g.LineColor));
        for (const QColor &o : all)
            QVERIFY2(std::max({std::abs(c.red() - o.red()), std::abs(c.green() - o.green()), std::abs(c.blue() - o.blue())}) > 40,
                     qPrintable(c.name() + QLatin1Char(' ') + o.name()));
        all << c;
    }
}

/// @brief ЭПР входа 0,3 м, дБ·м.
/// @param[in] ghz   частота, ГГц
/// @param[in] gain  отражение объекта без отражения пустой сцены
/// @return Уровень.
static double echoLevel(double ghz, double gain)
{
    return 10 * std::log10(2 * 3.14159265358979323846 * ghz * 1e9 / 299792458 * 0.09 * gain * gain);
}

/// Дальний датчик: окно находит задание и сигналы, пишет файлы и открывает окна датчиков.
void TestTmcDn::farSensor()
{
    const QDir dir(m_dir.path());
    for (int k = 0; k <= 20; ++k)
        writeRow(QStringLiteral("fs_%1MHz.DAT").arg(8000 + 200 * k), 6, 8 + 0.2 * k, 15);
    QByteArray t = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000\n!nT\tnBlock\tUp\tUo\n";
    for (int i = 0; i < 3000; ++i) {
        const double ns = i * 0.002, u = std::exp(-std::pow((ns - 1) / 0.25, 2)) * std::cos(2 * 3.14159265358979 * 10 * ns);
        t += QByteArray::number(i) + ' ' + QByteArray::number(ns * 1e-9, 'g', 7) + " 7 " + QByteArray::number(u) + " 0\n";
    }
    probe::writeText(dir.filePath(QStringLiteral("sig.t")), t);
    probe::writeText(dir.filePath(QStringLiteral("other.tpl")), "#TMC_RT_H\n#STEP\n#PARM\n LONG_UNIT mm;\n TIME_UNIT ns;\n FREQ_UNIT GHz;\n DELTA 1;\n TIME 0; 6;\n X_MIN 0;\n"
        " X_MAX 100;\n Y_MIN 0;\n Y_MAX 100;\n FREQ 10;\n#END_PARM\n#TOPOLOGY\n BLOCK 1;\n  RECT_STAT METAL; 10; 20; 10; 20;\n END_B\n#END_TOPOLOGY\n"
        "#LINK_LIST\n T 1; 0; 0;\n#END_LINK\n#OUTPUT\n FILE sig;\n FIELD_DISTRIBUTION_M fs; 10; 0; 5.95;\n#END_OUTPUT\n#END_STEP\n#EOF\n");
    probe::writeText(dir.filePath(QStringLiteral("fs-far_mine.sns")), "чужой файл");

    const FarSource s = farSource(dir.filePath(QStringLiteral("fs_9000MHz.DAT")));
    QCOMPARE(s.files.size(), 21);
    QVERIFY(s.task && !s.xKernel);
    QCOMPARE(QFileInfo(s.signalFile).fileName(), QStringLiteral("sig.t"));
    QVERIFY(std::fabs(s.to - 5.95e-9) < 1e-14 && s.freq == 10e9);

    MainWindow w;
    w.show();
    w.openFar(dir.filePath(QStringLiteral("fs_9000MHz.DAT")));
    FarWindow *f = w.findChild<FarWindow *>();
    QVERIFY(f);
    auto *run = f->findChild<QPushButton *>(QStringLiteral("run"));
    auto *note = f->findChild<QLabel *>(QStringLiteral("note"));
    auto *angles = f->findChild<QLineEdit *>(QStringLiteral("angles"));
    auto *r = f->findChild<QDoubleSpinBox *>(QStringLiteral("distance"));
    QVERIFY(run->isEnabled());
    // Ядро по файлам не узнать: поле можно выбрать и при найденном задании.
    QVERIFY(f->findChild<QComboBox *>(QStringLiteral("field"))->isEnabled());
    QVERIFY(!f->findChild<QDoubleSpinBox *>(QStringLiteral("windowTo"))->isEnabled());
    r->setValue(0.03);  // внутри контура
    QTest::mouseClick(run, Qt::LeftButton);
    QVERIFY(note->text().contains(QChar(0x26A0)));
    angles->setText(QStringLiteral("0; abc"));
    QTest::mouseClick(run, Qt::LeftButton);
    QVERIFY(note->text().contains(QStringLiteral("abc")));
    QVERIFY(dir.entryList({QStringLiteral("fs-far*.t")}).isEmpty());

    r->setValue(30);
    angles->setText(QStringLiteral("0; -12.5"));
    f->findChild<QDoubleSpinBox *>(QStringLiteral("arcStep"))->setValue(5);
    QTest::mouseClick(run, Qt::LeftButton);
    QVERIFY2(!note->text().contains(QChar(0x26A0)), qPrintable(note->text()));
    // Чужой файл цел: результат получил имя с номером.
    QCOMPARE(dir.entryList({QStringLiteral("fs-far*")}, QDir::Files, QDir::Name),
             (QStringList{QStringLiteral("fs-far2.t"), QStringLiteral("fs-far2_arc.sns"), QStringLiteral("fs-far2_deg0.sns"),
                          QStringLiteral("fs-far2_degm12p5.sns"), QStringLiteral("fs-far_mine.sns")}));
    SensorWindow *points = w.findChild<SensorWindow *>();
    ArcWindow *arc = w.findChild<ArcWindow *>();
    QVERIFY(points && arc);
    QTest::qWait(100);

    // Синфазный ряд с одинаковыми амплитудами на всех частотах: на оси — короткий импульс через R/c.
    QFile file(dir.filePath(QStringLiteral("fs-far2_deg0.sns")));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray text = file.readAll();
    tmcsens::Sensor sensor;
    sensor.feed(text.constData(), size_t(text.size()));
    const tmcsens::Field field = tmcsens::field(sensor);
    const tmcsens::Pulse p = tmcsens::pulse(field.t, field.ez, sensor.dt);
    QVERIFY2(std::fabs(p.topTime - 30 / 299792458.0) < 3e-11, qPrintable(QString::number(p.topTime * 1e9)));
    QVERIFY(p.peak > 0);
    file.close();

    // Повторный расчёт заменяет свои файлы, открытые окна остаются.
    angles->setText(QStringLiteral("20"));
    f->findChild<QCheckBox *>(QStringLiteral("arc"))->setChecked(false);
    QTest::mouseClick(run, Qt::LeftButton);
    QCOMPARE(dir.entryList({QStringLiteral("fs-far2*")}, QDir::Files, QDir::Name),
             (QStringList{QStringLiteral("fs-far2.t"), QStringLiteral("fs-far2_deg20.sns")}));
    QCOMPARE(w.findChildren<SensorWindow *>().size(), 1);
    f->close();

    // Без задания: окно накопления — вся запись, программа просит его проверить.
    QVERIFY(QFile::remove(dir.filePath(QStringLiteral("other.tpl"))));
    QVERIFY(QFile::rename(dir.filePath(QStringLiteral("sig.t")), dir.filePath(QStringLiteral("fs.t"))));
    w.openFar(dir.filePath(QStringLiteral("fs_9000MHz.DAT")));
    QTest::qWait(50);
    f = w.findChildren<FarWindow *>().constLast();
    QVERIFY(f->findChild<QDoubleSpinBox *>(QStringLiteral("windowTo"))->isEnabled());
    QVERIFY(f->findChild<QLabel *>(QStringLiteral("note"))->text().contains(QStringLiteral("FIELD_DISTRIBUTION_M")));
    QVERIFY(f->findChild<QPushButton *>(QStringLiteral("run"))->isEnabled());
    f->close();

    // Мало частот: причина названа, кнопка недоступна.
    w.openFar(dir.filePath(QStringLiteral("ant_9000MHz.DAT")));
    QTest::qWait(50);
    f = w.findChildren<FarWindow *>().constLast();
    QVERIFY(!f->findChild<QPushButton *>(QStringLiteral("run"))->isEnabled());
    QVERIFY(f->findChild<QLabel *>(QStringLiteral("note"))->text().contains(QChar(0x26A0)));
}

void TestTmcDn::echoAngles()
{
    // Лепесток с известной шириной: на -3 дБ — при отклонении на 10° от 90°.
    writeEcho(QStringLiteral("echo/strip_ref.t"), 5, 0.01);
    const auto gain = [](double deg) { return 0.2 * std::pow(10.0, -3.0 / 20 * std::pow((deg - 90) / 10, 2)); };
    for (int a = 60; a <= 120; a += 2)
        writeEcho(QStringLiteral("echo/strip_a%1.t").arg(a), 5, 0.01 + gain(a));
    MainWindow w;
    w.show();
    w.openDocument(m_dir.filePath(QStringLiteral("echo/strip_a90.t")));   // как из командной строки
    EchoWindow *e = w.findChild<EchoWindow *>();
    QVERIFY(e);
    QVERIFY(!probe::activeView(w));
    QCOMPARE(e->targets().size(), 1);
    const EchoTarget &t = e->targets()[0];
    QCOMPARE(t.name, QStringLiteral("strip"));
    QCOMPARE(t.emptyName, QStringLiteral("strip_ref"));
    QCOMPARE(t.angle.size(), size_t(31));
    for (size_t i = 0; i < t.angle.size(); ++i)
        QVERIFY(std::fabs(tmcecho::decibels(t.sigma[i][0]) - echoLevel(5, gain(t.angle[i]))) < 1e-3);

    // Полярная диаграмма: радиус точки отвечает уровню от внешней окружности, кратной 5 дБ.
    QVERIFY(e->chart()->isVisible() && !e->plot()->isVisible());
    const double rim = 5 * std::ceil(echoLevel(5, 0.2) / 5);
    const RoundCurve c = e->chart()->curves()[0];
    QVERIFY(std::fabs(std::abs(c.point[15]) - (1 - (rim - echoLevel(5, 0.2)) / 40)) < 1e-4);
    QTableWidget *summary = e->findChild<QTableWidget *>(QStringLiteral("summary"));
    QVERIFY(std::fabs(summary->item(0, 1)->text().toDouble() - echoLevel(5, 0.2)) < 0.01);
    QCOMPARE(summary->item(0, 2)->text(), QStringLiteral("90"));
    QVERIFY(std::fabs(summary->item(0, 3)->text().toDouble() - 20) < 0.3);

    e->chart()->addMarker(0, 90);
    const QTableWidget *markers = e->findChild<QTableWidget *>(QStringLiteral("markers"));
    QVERIFY(std::fabs(markers->item(0, 3)->text().toDouble() - echoLevel(5, 0.2)) < 0.01);

    // График от угла, метры, копирование.
    QComboBox *view = e->findChild<QComboBox *>(QStringLiteral("view")), *unit = e->findChild<QComboBox *>(QStringLiteral("unit"));
    view->setCurrentIndex(1);
    unit->setCurrentIndex(1);
    QVERIFY(e->plot()->isVisible() && !e->chart()->isVisible());
    QVERIFY(std::fabs(e->plot()->series()[0].y[15] / std::pow(10.0, echoLevel(5, 0.2) / 10) - 1) < 1e-3);
    e->findChild<QPushButton *>(QStringLiteral("copyData"))->click();
    QCOMPARE(QGuiApplication::clipboard()->text().count(QLatin1Char('\n')), 32);
    // Частота одна: графика от частоты нет.
    QVERIFY(!(view->model()->flags(view->model()->index(2, 0)) & Qt::ItemIsEnabled));

    // Настройки запомнены.
    w.openEcho(m_dir.filePath(QStringLiteral("echo/strip_ref.t")));
    const QList<EchoWindow *> both = w.findChildren<EchoWindow *>();
    QCOMPARE(both.size(), 2);
    for (EchoWindow *x : both) {
        QCOMPARE(x->findChild<QComboBox *>(QStringLiteral("unit"))->currentIndex(), 1);
        QCOMPARE(x->targets()[0].angle.size(), size_t(31));
    }
    view->setCurrentIndex(0);
    unit->setCurrentIndex(0);
}

void TestTmcDn::echoFollowsCalculation()
{
    writeEcho(QStringLiteral("live/x_ref.t"), 4, 0);
    writeEcho(QStringLiteral("live/x_a0.t"), 4, 0.1);
    MainWindow w;
    w.show();
    w.openEcho(m_dir.filePath(QStringLiteral("live/x_a0.t")));
    EchoWindow *e = w.findChild<EchoWindow *>();
    QVERIFY(e);
    QCOMPARE(e->targets()[0].angle.size(), size_t(1));
    writeEcho(QStringLiteral("live/x_a10.t"), 4, 0.2);
    writeEcho(QStringLiteral("live/x_am10.t"), 4, 0.3, 4);   // ещё считается
    QTRY_COMPARE_WITH_TIMEOUT(e->targets()[0].angle.size(), size_t(2), 5000);
    QTRY_COMPARE_WITH_TIMEOUT(e->targets()[0].unfinished, 1, 5000);
    writeEcho(QStringLiteral("live/x_am10.t"), 4, 0.3);
    QTRY_COMPARE_WITH_TIMEOUT(e->targets()[0].angle.size(), size_t(3), 5000);
    QCOMPARE(e->targets()[0].angle[0], -10.0);
    QVERIFY(std::fabs(tmcecho::decibels(e->targets()[0].sigma[0][0]) - echoLevel(4, 0.3)) < 1e-3);
    writeEcho(QStringLiteral("live/x_ref.t"), 4, 0.05);
    QTRY_VERIFY_WITH_TIMEOUT(std::fabs(tmcecho::decibels(e->targets()[0].sigma[0][0]) - echoLevel(4, 0.25)) < 1e-3, 5000);
}

void TestTmcDn::echoGeometry_data()
{
    QTest::addColumn<bool>("top");       // вход сверху или слева
    QTest::addColumn<int>("turn");       // +1 — цель крутится против часовой стрелки
    QTest::addColumn<bool>("results");   // файлы .t в папке results
    QTest::newRow("TPL Designer: слева, против часовой") << false << 1 << false;
    QTest::newRow("комплект: сверху, по часовой") << true << -1 << false;
    QTest::newRow("пример 07_RCS: сверху, против часовой, results") << true << 1 << true;
}

void TestTmcDn::echoGeometry()
{
    QFETCH(bool, top);
    QFETCH(int, turn);
    QFETCH(bool, results);
    const QString folder = QStringLiteral("geo_%1_%2/").arg(top).arg(turn), out = folder + (results ? QStringLiteral("results/") : QString());
    // Несимметричный треугольник с осью (100, 60): длинная вершина в 40 мм от оси, направлена вверх.
    const QList<QPointF> own = {{0, 40}, {-10, -20}, {25, -20}};
    const auto step = [&](const QString &name, double angle, bool target) {
        QString s = QStringLiteral("#STEP\n#PARM\n ANGLE_UNIT gradus;\n FREQ_UNIT GHz;\n LONG_UNIT mm;\n TIME_UNIT ns;\n DELTA 1;\n TIME 0.; 10;\n"
                                   " X_MIN 0;\n X_MAX 200;\n Y_MIN 0;\n Y_MAX 150;\n FREQ 5;\n#END_PARM\n#TOPOLOGY\n"
                                   " BLOCK 1;\n  RECT_STAT ABSORBER; 0; 200; 0; 5;\n END_B\n");
        if (target) {
            s += QStringLiteral(" BLOCK 2;\n  POLYGON_STAT METAL;\n");
            const double a = turn * angle * 3.14159265358979323846 / 180;
            for (const int i : {0, 1, 2, 0})
                s += QStringLiteral("   L %1; %2;\n").arg(100 + own[i].x() * std::cos(a) - own[i].y() * std::sin(a), 0, 'f', 4)
                         .arg(60 + own[i].x() * std::sin(a) + own[i].y() * std::cos(a), 0, 'f', 4);
            s += QStringLiteral(" END_B\n");
        }
        s += top ? QStringLiteral(" BLOCK 3;\n  INPUT_Y MAGNETIC; 10; 190; 0; 10; 1; 0;\n END_B\n") : QStringLiteral(" BLOCK 3;\n  INPUT_X MAGNETIC; 10; 140; 0; 10; 1; 0;\n END_B\n");
        s += QStringLiteral("#END_TOPOLOGY\n#LINK_LIST\n T 1; 0; 0;\n") + (target ? QStringLiteral(" T 2; 0; 0;\n") : QString())
             + (top ? QStringLiteral(" T 3; 0; 150;\n") : QStringLiteral(" T 3; 0; 0;\n"));
        return s + QStringLiteral("#END_LINK\n#OUTPUT\n FILE %1;\n#END_OUTPUT\n#END_STEP\n").arg(name);
    };
    QString task = QStringLiteral("#TMC_RT_H\n") + step(QStringLiteral("cone_ref"), 0, false);
    writeEcho(out + QStringLiteral("cone_ref.t"), 5, 0);
    for (int a = 0; a < 360; a += 30) {
        task += step(QStringLiteral("cone_a%1").arg(a), a, true);
        writeEcho(out + QStringLiteral("cone_a%1.t").arg(a), 5, a == 60 ? 0.3 : 0.1);
    }
    probe::writeText(m_dir.filePath(folder + QStringLiteral("cone.tpl")), (task + QStringLiteral("#EOF\n")).toLatin1());

    MainWindow w;
    w.show();
    w.openEcho(m_dir.filePath(out + QStringLiteral("cone_a0.t")));
    EchoWindow *e = w.findChild<EchoWindow *>();
    QVERIFY(e);
    QComboBox *view = e->findChild<QComboBox *>(QStringLiteral("view")), *geometry = e->findChild<QComboBox *>(QStringLiteral("geometry"));
    view->setCurrentIndex(0);
    const EchoShape *s = e->shape();
    QVERIFY(s && s->valid());
    QCOMPARE(s->parts.size(), 1);
    QCOMPARE(s->facing, top ? 90.0 : 180.0);
    QVERIFY(s->turnKnown);
    QCOMPARE(s->turn, turn);
    QVERIFY(std::fabs(s->radius - 40) < 0.01);   // ось поворота найдена
    const QRectF box = s->parts[0].path.boundingRect();
    QVERIFY(std::fabs(box.left() + 10) < 0.01 && std::fabs(box.right() - 25) < 0.01 && std::fabs(box.bottom() - 40) < 0.01);

    // Волна приходит со стороны входа; цель, повёрнутая на 60°, подставляет ей сторону facing - turn * 60.
    const RoundCurve c = e->chart()->curves()[0];
    const double at = std::arg(c.point[2]) * 180 / 3.14159265358979323846;
    QVERIFY(std::fabs(std::remainder(at - (s->facing - turn * 60), 360)) < 1e-6);
    QVERIFY(std::fabs(e->chart()->angleAt(c.point[2]) - 60) < 1e-6);
    QVERIFY(std::abs(c.point[2]) > std::abs(c.point[3]));

    // Цель видна на экране и при печати: точка внутри неё, в стороне от линий сетки, закрашена.
    const auto inside = [&](bool shown) {
        geometry->setCurrentIndex(shown ? 1 : 0);
        QImage paper(600, 600, QImage::Format_RGB32);
        paper.fill(Qt::white);
        QPainter p(&paper);
        e->chart()->paintOnPaper(p, QRectF(0, 0, 600, 600));
        const QPoint at = e->chart()->toScreen({0.03, -0.05}).toPoint();
        return std::pair(e->chart()->grab().toImage().pixelColor(at), paper);
    };
    const auto with = inside(true), without = inside(false);
    QVERIFY(with.first.lightness() > without.first.lightness() + 20);
    QVERIFY(with.second != without.second);
    geometry->setCurrentIndex(1);

    // Геометрия — только на полярной диаграмме; выключенная возвращает обычную шкалу углов.
    QVERIFY(geometry->isVisible());
    view->setCurrentIndex(1);
    QVERIFY(!geometry->isVisible());
    view->setCurrentIndex(0);
    geometry->setCurrentIndex(0);
    QVERIFY(!e->shape());
    QVERIFY(std::fabs(std::arg(e->chart()->curves()[0].point[2]) * 180 / 3.14159265358979323846 - 60) < 1e-6);
    geometry->setCurrentIndex(1);
    QVERIFY(e->shape());
}

void TestTmcDn::echoNames()
{
    QCOMPARE(echoName(QStringLiteral("strip_a12p5")).angle, 12.5);
    QCOMPARE(echoName(QStringLiteral("strip_am15")).angle, -15.0);
    QCOMPARE(echoName(QStringLiteral("plane_04325")).angle, 43.25);
    QCOMPARE(echoName(QStringLiteral("plane_04325")).target, QStringLiteral("plane"));
    QCOMPARE(echoName(QStringLiteral("cyl_body_f3p5")).target, QStringLiteral("cyl_body"));
    QVERIFY(std::isnan(echoName(QStringLiteral("su_35")).angle));

    // Варианты и частоты отдельными файлами; третья частота без пустой сцены.
    for (const double f : {2.0, 2.5}) {
        const QString tag = QString::number(f).replace(QLatin1Char('.'), QLatin1Char('p'));
        writeEcho(QStringLiteral("var/c_ref_f%1.t").arg(tag), f, 0);
        writeEcho(QStringLiteral("var/c_metal_f%1.t").arg(tag), f, 0.1);
        writeEcho(QStringLiteral("var/c_plasma_f%1.t").arg(tag), f, 0.05);
    }
    writeEcho(QStringLiteral("var/c_metal_f3.t"), 3, 0.1);
    // Комплект: цель в своей папке, пустая сцена в соседней.
    writeEcho(QStringLiteral("kit/calib/empty.t"), 2, 0);
    for (int a = 0; a < 3; ++a)
        writeEcho(QStringLiteral("kit/plane/plane_%1.t").arg(a * 25, 5, 10, QLatin1Char('0')), 2, 0.1);

    MainWindow w;
    w.show();
    w.openEcho(m_dir.filePath(QStringLiteral("var/c_metal_f2.t")));
    EchoWindow *e = w.findChild<EchoWindow *>();
    QVERIFY(e);
    QCOMPARE(e->targets().size(), 2);
    QCOMPARE(e->targets()[0].name, QStringLiteral("c_metal"));
    QCOMPARE(e->targets()[1].name, QStringLiteral("c_plasma"));
    QCOMPARE(e->targets()[0].freq, (std::vector<double>{2, 2.5}));
    QCOMPARE(e->targets()[0].unusable, 1);
    QVERIFY(e->plot()->isVisible());   // углов нет — график от частоты
    QCOMPARE(e->plot()->series().size(), 2);
    QVERIFY(std::fabs(e->plot()->series()[1].y[1] - echoLevel(2.5, 0.05)) < 1e-3);
    e->close();

    EchoSeries series;
    QCOMPARE(series.add(m_dir.filePath(QStringLiteral("kit/plane/plane_00025.t"))), EchoSeries::Added);
    QCOMPARE(series.targets()[0].angle, (std::vector<double>{0, 0.25, 0.5}));
    QVERIFY(series.targets()[0].emptyFolder.endsWith(QStringLiteral("kit/calib")));
    // Без пустой сцены цель не добавляется, с указанной — добавляется к уже открытой.
    writeEcho(QStringLiteral("alone/y_a0.t"), 2, 0.1);
    QCOMPARE(series.add(m_dir.filePath(QStringLiteral("alone/y_a0.t"))), EchoSeries::NeedsEmpty);
    QCOMPARE(series.targets().size(), 1);
    QCOMPARE(series.add(m_dir.filePath(QStringLiteral("alone/y_a0.t")), m_dir.filePath(QStringLiteral("kit/calib/empty.t"))), EchoSeries::Added);
    QCOMPARE(series.targets().size(), 2);
    QCOMPARE(series.add(m_array), EchoSeries::NotEcho);
}

int main(int argc, char *argv[])
{
    QTemporaryDir settings;
    probe::setup(settings.path(), "TMC_DN");
    QApplication app(argc, argv);
    theme::apply();   // шрифты программы: без них текст рисуется квадратиками
    TestTmcDn t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmc_dn.moc"

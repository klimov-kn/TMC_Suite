// Окно TMC_DN: прежние графики не изменились, фазовая диаграмма даёт известный ответ.
/// @file tst_tmc_dn.cpp
/// @brief Проверки окна TMC_DN на решётке с известной диаграммой.
///
/// Часть проверок (`tests`).
#include "c2DArray.h"
#include "viewerprobe.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QMessageBox>
#include <QTableWidget>
#include <QTimer>

#include "knowndevices.h"
#include "phasetools.h"
#include "phasewindows.h"
#include "polarwindow.h"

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
    /// @brief Одна команда открывает все частоты по порядку; лишние файлы не попадают, документы не портятся.
    void openAllFrequencies();

private:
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

void TestTmcDn::viewportPanel()
{
    MainWindow w;
    CTMCGROUTView *v = openAndWait(w, m_array);
    QVERIFY(v);
    probe::setYType(v, 0);
    const QString wrong = probe::checkViewport(w, {{"actionPolarPattern", "polarWindow"}, {"actionPhasePattern", "phasePattern"},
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

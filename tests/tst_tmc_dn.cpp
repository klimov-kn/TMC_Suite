// Окно TMC_DN: прежние графики не изменились, фазовая диаграмма даёт известный ответ.
/// @file tst_tmc_dn.cpp
/// @brief Проверки окна TMC_DN на решётке с известной диаграммой.
///
/// Часть проверок (`tests`).
#include "c2DArray.h"
#include "viewerprobe.h"

#include <QCheckBox>
#include <QComboBox>

#include "knowndevices.h"
#include "phasetools.h"
#include "phasewindows.h"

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
    /// @brief Фазовая диаграмма трёх излучателей равна аргументу суммы полей; градусы и радианы согласованы.
    void phasePattern();
    /// @brief Один излучатель в начале координат — фаза постоянна; сдвинутый — k*d*sin(угла) без скачков.
    void singleEmitter();
    /// @brief Окно излучателей: фазы и амплитуды из файла, по номеру и по координате.
    void emitters();
    /// @brief Файл `.DAT` меняется при открытых окнах: диаграмма и фазы обновляются.
    void followsFile();

private:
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

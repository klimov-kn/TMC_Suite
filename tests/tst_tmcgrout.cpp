// Окно TMCGROUT: прежние графики не изменились, новые виды фазы дают известный ответ.
/// @file tst_tmcgrout.cpp
/// @brief Проверки окна TMCGROUT на устройстве с известной S-матрицей.
///
/// Часть проверок (`tests`).
#include "viewerprobe.h"

#include <QCheckBox>
#include <QComboBox>
#include <QWheelEvent>

#include "TmcPhaseView.h"
#include "curvewindow.h"
#include "knowndevices.h"
#include "phasetools.h"

/// @brief Проверки окна TMCGROUT.
class TestTmcgrout : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Создаёт файл `.s` с известным ответом и документ: четыре элемента S и кривая-выражение.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();
    /// @brief График вместе с подписями кривых подгоняется под окно и под лист.
    void fitsWindow();
    /// @brief Вид +-180°: фаза каждого элемента S равна заданной.
    void wrappedPhase();
    /// @brief Непрерывный вид: наклон фазы равен -2*pi*L/c без скачков; в радианах — то же.
    void continuousPhase();
    /// @brief Групповая задержка S21 и выражения — L/c, S11 — 2L/c, S22 — 0.
    void groupDelay();
    /// @brief Линейная фаза даёт нулевое отклонение.
    void deviationFromLinear();
    /// @brief Меню: ось переключается на фазу, вид запоминается, возврат «как раньше» даёт прежний график.
    void menuSwitchesView();
    /// @brief Выбранный вид восстанавливается при следующем запуске.
    void viewIsRestored();
    /// @brief Файл `.s` дописывается при открытом окне: график, задержка и окно разности достраиваются.
    void followsCalculation();
    /// @brief Обновление данных не сбрасывает масштаб дополнительного окна.
    void plotKeepsZoom();
    /// @brief Вид фазы не действует на КСВ, L и |S|.
    void otherAxesUntouched();
    /// @brief В единицах X пользователя разворота нет, приведение к +-180° есть.
    void userUnits();
    /// @brief Редкий шаг по частоте отмечается в строке состояния, обычный — нет.
    void coarseStepIsReported();
    /// @brief Точка S = 0, одна точка и отсутствующий файл не дают нечисел и не роняют программу.
    void degenerateData();
    /// @brief Без документов команды фазы ничего не делают.
    void noDocument();
    /// @brief Окно разности фаз: arg S12 - arg S21 равна 0,5 рад; B = A даёт ноль.
    void phaseDifferenceWindow();

private:
    /// @brief Открывает документ и включает вид фазы пунктом меню.
    /// @param[in] w     главное окно
    /// @param[in] doc   документ
    /// @param[in] name  имя объекта пункта меню
    /// @return Вид документа.
    CTMCGROUTView *openWithView(MainWindow &w, const QString &doc, const char *name);
    /// @brief Возвращает заданную задержку элемента, с.
    /// @param[in] graph  номер кривой документа `known.soc`
    /// @return 2L/c, L/c или 0.
    static double delayOf(int graph);

    /// Временная папка: данные, документ, настройки.
    QTemporaryDir m_dir;
    /// Документ с пятью кривыми.
    QString m_doc;
};

void TestTmcgrout::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("known.s")), 1e9, 5e7, 41, known::line2x2::s));
    m_doc = m_dir.filePath(QStringLiteral("known.soc"));
    probe::writeText(m_doc,
                     "#TMCGROUT\r\n"
                     "known.s S11 1 1 1 1 1\r\n"
                     "known.s S21 1 2 1 1 1\r\n"
                     "known.s S12 1 1 1 2 1\r\n"
                     "known.s S22 1 2 1 2 1\r\n"
                     "{[*2;1;1;1*known.s]} E21 1 1 1 1 1\r\n");
}

void TestTmcgrout::fitsWindow()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    const QString wrong = probe::checkAutoFit(w);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcgrout::legacyGraphsUnchanged()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    QCOMPARE(v->tmcgrwin.nGraph, 5);
    QCOMPARE(v->tmcgrwin.psGraph[1].nPoint, 41);
    QString all;
    for (int y : {TMC_GR_TYPE_WSVR, TMC_GR_TYPE_L, TMC_GR_TYPE_SM, TMC_GR_TYPE_SFR, TMC_GR_TYPE_SFD}) {
        probe::setYType(v, y);
        all += probe::dump(v);
    }
    const QString diff = probe::compareWithReference("tmcgrout_5.1.0.txt", all);
    QVERIFY2(diff.isEmpty(), qPrintable(diff));
}

CTMCGROUTView *TestTmcgrout::openWithView(MainWindow &w, const QString &doc, const char *name)
{
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    probe::setYType(v, TMC_GR_TYPE_SFD);
    probe::action(w, name)->trigger();
    return v;
}

double TestTmcgrout::delayOf(int graph)
{
    const double tau = known::line2x2::kLength / known::kC;
    return graph == 0 ? 2 * tau : graph == 3 ? 0.0 : tau;
}

void TestTmcgrout::wrappedPhase()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewWrapped");
    const int rows[] = {1, 2, 1, 2}, cols[] = {1, 1, 2, 2};
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 41; ++j) {
            const double truth = std::arg(known::line2x2::s(rows[i], cols[i], 1e9 + 5e7 * j)) * 180 / known::kPi;
            const double got = v->tmcgrwin.psGraph[i].pPoint[j].y;
            QVERIFY(got > -180.0 && got <= 180.0);
            QVERIFY2(std::fabs(tmcphase::wrapSigned(got - truth, 360)) < 1e-3,
                     qPrintable(QStringLiteral("кривая %1 точка %2: %3, ждали %4").arg(i).arg(j).arg(got).arg(truth)));
        }
    }
    QVERIFY(v->tmcgrwin.sGrWin.Ymin >= -180.0 && v->tmcgrwin.sGrWin.Ymax <= 180.0);
}

void TestTmcgrout::continuousPhase()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewContinuous");
    for (const bool radians : {false, true}) {
        probe::setYType(v, radians ? TMC_GR_TYPE_SFR : TMC_GR_TYPE_SFD);
        const double turn = radians ? 2 * known::kPi : 360.0;
        for (int i = 0; i < 5; ++i) {
            const TMC_POINT *p = v->tmcgrwin.psGraph[i].pPoint;
            for (int j = 0; j < 41; ++j)
                QVERIFY2(std::fabs(p[j].y - p[0].y + turn * delayOf(i) * 5e7 * j) < 1e-5 * turn,
                         qPrintable(QStringLiteral("кривая %1 точка %2").arg(i).arg(j)));
        }
    }
}

void TestTmcgrout::groupDelay()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewDelay");
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 41; ++j)
            QVERIFY2(std::fabs(v->tmcgrwin.psGraph[i].pPoint[j].y - 1e9 * delayOf(i)) < 1e-3,
                     qPrintable(QStringLiteral("кривая %1 точка %2: %3").arg(i).arg(j).arg(v->tmcgrwin.psGraph[i].pPoint[j].y)));
    QCOMPARE(QString::fromLatin1(TmcPhaseViewName("old", TMC_GR_TYPE_SFD, TMC_GR_TYPE_FGHz)), QStringLiteral("Group delay - ns"));
}

void TestTmcgrout::deviationFromLinear()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewDeviation");
    for (int i = 0; i < 5; ++i)
        for (int j = 0; j < 41; ++j)
            QVERIFY(std::fabs(v->tmcgrwin.psGraph[i].pPoint[j].y) < 1e-2);
}

void TestTmcgrout::menuSwitchesView()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    probe::action(w, "actionPhaseViewLegacy")->trigger();
    probe::setYType(v, TMC_GR_TYPE_SFD);
    const QString before = probe::dump(v);

    probe::setYType(v, TMC_GR_TYPE_SM);
    probe::action(w, "actionPhaseViewContinuous")->trigger();
    QCOMPARE(v->tmcgrwin.nYType, TMC_GR_TYPE_SFD);
    QVERIFY(!probe::action(w, "actionPhaseUnwrap")->isEnabled());
    QCOMPARE(AfxGetApp()->GetProfileInt("Settings", "PhaseView", 0), UINT(TMC_PHASE_CONTINUOUS));
    QVERIFY(probe::dump(v) != before);

    probe::action(w, "actionPhaseViewLegacy")->trigger();
    QCOMPARE(probe::dump(v), before);
    QVERIFY(probe::action(w, "actionPhaseUnwrap")->isEnabled());
    probe::action(w, "actionPhaseViewDelay")->trigger();
}

void TestTmcgrout::viewIsRestored()
{
    // Вид, выбранный предыдущей проверкой, действует в новом окне программы.
    MainWindow w;
    QVERIFY(probe::action(w, "actionPhaseViewDelay")->isChecked());
    QVERIFY(!probe::action(w, "actionPhaseUnwrap")->isEnabled());
    probe::action(w, "actionPhaseViewLegacy")->trigger();
}

void TestTmcgrout::followsCalculation()
{
    const QString data = m_dir.filePath(QStringLiteral("live.s")), doc = m_dir.filePath(QStringLiteral("live.soc"));
    QVERIFY(known::writeS2x2(data, 1e9, 5e7, 3, known::line2x2::s));
    probe::writeText(doc, "#TMCGROUT\r\nlive.s S21 1 2 1 1 1\r\nlive.s S12 1 1 1 2 1\r\n");
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, doc, "actionPhaseViewDelay");
    probe::action(w, "actionPhaseDifference")->trigger();
    PhaseDifferenceWindow *d = w.findChild<PhaseDifferenceWindow *>();
    QCOMPARE(v->tmcgrwin.psGraph[0].nPoint, 3);
    QCOMPARE(d->plot()->series()[0].y.size(), size_t(3));

    // Ядро закончило ещё пять шагов по частоте.
    QVERIFY(known::writeS2x2(data, 1.15e9, 5e7, 5, known::line2x2::s));
    QTRY_COMPARE_WITH_TIMEOUT(v->tmcgrwin.psGraph[0].nPoint, 8, 4000);
    for (int j = 0; j < 8; ++j)
        QVERIFY(std::fabs(v->tmcgrwin.psGraph[0].pPoint[j].y - 1e9 * delayOf(1)) < 1e-3);
    QVERIFY(std::fabs(v->tmcgrwin.sGrWin.Xmax - 1.35) < 1e-9);
    QTRY_COMPARE_WITH_TIMEOUT(d->plot()->series()[0].y.size(), size_t(8), 4000);

    // Слежение выключено: новые точки сами не появляются.
    probe::action(w, "actionLiveRefresh")->setChecked(false);
    QVERIFY(known::writeS2x2(data, 1.4e9, 5e7, 2, known::line2x2::s));
    QTest::qWait(2500);
    QCOMPARE(v->tmcgrwin.psGraph[0].nPoint, 8);
    probe::action(w, "actionLiveRefresh")->setChecked(true);
    QTRY_COMPARE_WITH_TIMEOUT(v->tmcgrwin.psGraph[0].nPoint, 10, 4000);
    probe::action(w, "actionPhaseViewLegacy")->trigger();
}

void TestTmcgrout::plotKeepsZoom()
{
    PlotWidget p;
    p.resize(760, 460);
    PlotSeries s;
    for (int i = 0; i < 100; ++i) {
        s.x.push_back(i);
        s.y.push_back(std::sin(0.1 * i));
    }
    p.setSeries({s});
    const QRectF whole = p.range();
    const QPointF at(380, 200);
    QWheelEvent wheel(at, at, QPoint(), QPoint(0, 240), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&p, &wheel);
    const QRectF zoomed = p.range();
    QVERIFY(zoomed.width() < whole.width());
    s.x.push_back(200);
    s.y.push_back(5);
    p.setSeries({s}, true);
    QCOMPARE(p.range(), zoomed);
    p.setSeries({s}, false);
    QVERIFY(p.range().right() >= 200);
}

void TestTmcgrout::otherAxesUntouched()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewLegacy");
    QString before, after;
    for (int y : {TMC_GR_TYPE_WSVR, TMC_GR_TYPE_L, TMC_GR_TYPE_SM}) {
        probe::setYType(v, y);
        before += probe::dump(v);
    }
    probe::action(w, "actionPhaseViewDelay")->trigger();
    for (int y : {TMC_GR_TYPE_WSVR, TMC_GR_TYPE_L, TMC_GR_TYPE_SM}) {
        probe::setYType(v, y);
        after += probe::dump(v);
    }
    QCOMPARE(after, before);
}

void TestTmcgrout::userUnits()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewLegacy");
    v->tmcgrwin.nXType = TMC_GR_TYPE_F_USER;
    v->RedrawViewGr();
    const QString before = probe::dump(v);
    probe::action(w, "actionPhaseViewContinuous")->trigger();
    QCOMPARE(probe::dump(v), before);
    QVERIFY(TmcPhaseViewNote(TMC_GR_TYPE_SFD, TMC_GR_TYPE_F_USER)[0] != 0);
    probe::action(w, "actionPhaseViewWrapped")->trigger();
    for (int j = 0; j < 41; ++j)
        QVERIFY(std::fabs(v->tmcgrwin.psGraph[1].pPoint[j].y) <= 180.0);
}

void TestTmcgrout::coarseStepIsReported()
{
    MainWindow w;
    openWithView(w, m_doc, "actionPhaseViewContinuous");
    QCOMPARE(TmcPhaseViewNote(TMC_GR_TYPE_SFD, TMC_GR_TYPE_FGHz)[0], '\0');
    // Шаг 250 МГц: фаза S21 меняется на 150° между точками.
    const QString sparse = m_dir.filePath(QStringLiteral("sparse.s"));
    QVERIFY(known::writeS2x2(sparse, 1e9, 2.5e8, 9, known::line2x2::s));
    const QString doc = m_dir.filePath(QStringLiteral("sparse.soc"));
    probe::writeText(doc, "#TMCGROUT\r\nsparse.s S21 1 2 1 1 1\r\n");
    openWithView(w, doc, "actionPhaseViewContinuous");
    QVERIFY(TmcPhaseViewNote(TMC_GR_TYPE_SFD, TMC_GR_TYPE_FGHz)[0] != 0);
}

void TestTmcgrout::degenerateData()
{
    const auto zeroInside = [](int row, int col, double f) {
        return f > 1.08e9 && f < 1.12e9 ? std::complex<double>() : known::line2x2::s(row, col, f);
    };
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("zero.s")), 1e9, 5e7, 9, zeroInside));
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("one.s")), 1e9, 5e7, 1, known::line2x2::s));
    const QString doc = m_dir.filePath(QStringLiteral("edge.soc"));
    probe::writeText(doc, "#TMCGROUT\r\nzero.s Z 1 2 1 1 1\r\none.s O 1 2 1 1 1\r\nmissing.s M 1 2 1 1 1\r\n");
    MainWindow w;
    for (const char *name : {"actionPhaseViewWrapped", "actionPhaseViewContinuous", "actionPhaseViewDelay", "actionPhaseViewDeviation"}) {
        CTMCGROUTView *v = openWithView(w, doc, name);
        for (int i = 0; i < v->tmcgrwin.nGraph; ++i)
            for (int j = 0; j < v->tmcgrwin.psGraph[i].nPoint; ++j)
                QVERIFY(std::isfinite(v->tmcgrwin.psGraph[i].pPoint[j].y));
        QVERIFY(v->tmcgrwin.sGrWin.Ymin < v->tmcgrwin.sGrWin.Ymax);
        w.grab();
    }
}

void TestTmcgrout::noDocument()
{
    MainWindow empty;
    empty.show();
    probe::action(empty, "actionPhaseViewDelay")->trigger();
    QVERIFY(!probe::action(empty, "actionPhaseDifference")->isEnabled());
}

void TestTmcgrout::phaseDifferenceWindow()
{
    MainWindow w;
    openWithView(w, m_doc, "actionPhaseViewLegacy");
    probe::action(w, "actionPhaseDifference")->trigger();
    PhaseDifferenceWindow *d = w.findChild<PhaseDifferenceWindow *>();
    QVERIFY(d);
    d->findChild<QComboBox *>(QStringLiteral("curveA"))->setCurrentIndex(2);
    d->findChild<QComboBox *>(QStringLiteral("curveB"))->setCurrentIndex(1);
    QCOMPARE(d->plot()->series().size(), 1);
    QCOMPARE(d->plot()->series()[0].y.size(), size_t(41));
    for (const double y : d->plot()->series()[0].y)
        QVERIFY2(std::fabs(y - 0.5 * 180 / known::kPi) < 1e-3, qPrintable(QString::number(y)));
    QVERIFY(d->plot()->dataAsText().count(QLatin1Char('\n')) == 42);
    d->findChild<QComboBox *>(QStringLiteral("curveA"))->setCurrentIndex(1);
    d->findChild<QCheckBox *>(QStringLiteral("continuous"))->setChecked(true);
    for (const double y : d->plot()->series()[0].y)
        QVERIFY(std::fabs(y) < 1e-9);
    QVERIFY(!d->grab().isNull());
}

/// @brief Точка входа: настройки — во временной папке, окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QTemporaryDir settings;
    probe::setup(settings.path(), "TMCGROUT");
    QApplication app(argc, argv);
    theme::apply();   // шрифты программы: без них текст рисуется квадратиками
    TestTmcgrout t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmcgrout.moc"

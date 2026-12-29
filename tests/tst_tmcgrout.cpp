// Окно TMCGROUT: прежние графики не изменились, новые виды фазы дают известный ответ.
/// @file tst_tmcgrout.cpp
/// @brief Проверки окна TMCGROUT на устройстве с известной S-матрицей.
///
/// Часть проверок (`tests`).
#include "axisnames.h"
#include "langprobe.h"
#include "i18n/tmci18n.h"
#include "viewerprobe.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSvgRenderer>
#include <QTableWidget>
#include <QWheelEvent>

#include "TmcPhaseView.h"
#include "curvename.h"
#include "curvewindow.h"
#include "elementwindows.h"
#include "faultwindow.h"
#include "matchwindow.h"
#include "missingnote.h"
#include "networkwindow.h"
#include "viewpicture.h"
#include "mfcviewwidget.h"
#include "knowndevices.h"
#include "phasetools.h"
#include "smithwindow.h"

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
    /// @brief Маркеры на графике: мышь, клавиши, таблица, прежнее поведение без маркеров.
    void markers();
    /// @brief Маркеры: правый щелчок мимо них открывает окно, прокрутка учтена, отсчёты входят в размер рисунка.
    void markersLayout();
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
    /// @brief Окно «Параметры окна»: графики, картинка, данные; вид фазы выбирается списком.
    /// @brief Щелчок по ошибке в подписи открывает окно с пояснением; у других подписей ничего не меняется.
    void errorInLabel();
    /// @brief Пустое окно показывает недавние файлы; открыт документ — список скрыт.
    void recentInEmptyWindow();
    void viewportPanel();
    void language();
    /// @brief Окно разности фаз: arg S12 - arg S21 равна 0,5 рад; B = A даёт ноль.
    void phaseDifferenceWindow();
    /// @brief Диаграмма Смита: только S11 и S22 из пяти кривых; КСВ маркера равен прежнему графику.
    void smithChart();
    /// @brief Элемент S невозбуждённого входа: фазы нет, на диаграмме Смита он назван нерассчитанным.
    void notCalculatedElement();
    /// @brief Диаграмма Смита растёт вслед за расчётом, маркер остаётся на своей частоте.
    void smithFollowsCalculation();
    /// @brief Металлическая стенка в расчётах обоих ядер — короткое замыкание (для X-ядра — с флажком).
    void smithShortCircuitOfKernels();
    /// @brief Документ без данных: окно открывается и сообщает об этом.
    void smithWithoutData();
    /// @brief Анализ согласования: f0, добротность и полоса контура без потерь равны заданным, S11 и S21 согласны.
    void matchingBand();
    /// @brief Баланс мощности: 0 у устройства без потерь, 0,1 у устройства с потерями; сложен весь столбец файла.
    void matchingBalance();
    /// @brief Re и Im — как в файле; z(f) равно пересчёту S11; у передачи сопротивления нет.
    void matchingReImAndImpedance();
    /// @brief Согласующая цепь: после неё отражение на выбранной частоте исчезает, миллиметры равны долям длины волны.
    void matchingNetwork();
    /// @brief Окно растёт вслед за расчётом; выбранные кривая, вид, частота и строка таблицы остаются.
    void matchingFollowsCalculation();
    /// @brief Вид и уровни восстанавливаются в новом окне; уровень отражения и передачи — свои.
    void matchingSettings();
    /// @brief Нет данных, невозбуждённый вход, одна точка, нули: окно не падает и называет причину.
    void matchingDegenerate();
    /// @brief Полярная S: точки по модулю и фазе, край по наибольшему значению, S21 берётся из файла, где кривой нет.
    void polarElements();
    /// @brief Две оси: децибелы слева, фаза справа, логарифм частоты, задержка.
    void twoAxes();
    /// @brief Z, Y, ABCD из файла; второй вход из другого файла и допущения.
    void networkMatrices();
    /// @brief Невзаимность: отношение S21 и S12 известного устройства.
    void nonReciprocity();
    /// @brief Расстояния по S11: известные места, шкалы, ширина входа из `.t`, расчёт ядра X.
    void faultDistance();
    /// @brief Имя файла в подписи: на графике, в маркерах и окнах; правило сохраняется.
    void fileInLabel();
    /// @brief Главный график в SVG и PDF.
    void mainGraphVector();
    /// @brief Список «График»; надпись, когда файлов с данными нет.
    void graphKindsAndMissingData();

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
    /// @brief Открывает документ и окно анализа согласования.
    /// @param[in] w     главное окно
    /// @param[in] doc   документ
    /// @param[in] view  вид (`MatchView`)
    /// @return Окно анализа.
    static MatchWindow *openMatching(MainWindow &w, const QString &doc, int view);
    /// @brief Создаёт `.s` и документ проходного контура без потерь: S21 = 1/(1 + jQ(f/f0 - f0/f)), S11 = 1 - S21.
    /// @param[in] name  имя без расширения
    /// @param[in] n     число частот с 9 ГГц через 20 МГц; формат `.s` вмещает не больше 99
    /// @return Документ с кривыми S11 и S21.
    QString writeResonator(const char *name, int n);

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

/// Список «График» и надпись о ненайденных данных.
void TestTmcgrout::graphKindsAndMissingData()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    QCOMPARE(probe::chooseGraphKind(w, "IDC_GREDIT_SFILENAME3"), int(TMC_GR_TYPE_SM));
    QCOMPARE(probe::chooseGraphKind(w, "IDC_GREDIT_SFILENAME5"), int(TMC_GR_TYPE_SFD));
    QCOMPARE(probe::chooseGraphKind(w, "IDC_GREDIT_SFILENAME2"), int(TMC_GR_TYPE_L));
    MissingNote *note = probe::activeHost(w)->findChild<MissingNote *>();
    QVERIFY(note && note->isHidden());      // данные есть — надписи нет

    // Данных нет: названы файлы, предложен документ из results; данные появились — надпись ушла.
    const QString doc = m_dir.filePath(QStringLiteral("later.soc"));
    probe::writeText(doc, "#TMCGROUT\r\nlater.s A 1 1 1 1 1\r\n");
    QVERIFY(QDir(m_dir.path()).mkpath(QStringLiteral("results")));
    const QString ready = m_dir.filePath(QStringLiteral("results/later.soc"));
    probe::writeText(ready, "#TMCGROUT\r\nlater.s A 1 1 1 1 1\r\n");
    QVERIFY(QFile::copy(m_dir.filePath(QStringLiteral("known.s")), m_dir.filePath(QStringLiteral("results/later.s"))));
    w.openDocument(doc);
    note = probe::activeHost(w)->findChild<MissingNote *>();
    QVERIFY(note && note->isVisible());
    QVERIFY2(note->text().contains(QStringLiteral("later.s")) && note->text().contains(QStringLiteral("results/later.soc")), qPrintable(note->text()));
    QVERIFY(probe::activeHost(w)->viewport()->rect().contains(note->geometry()));
    emit note->linkActivated(ready);
    QTRY_VERIFY(probe::activeView(w)->tmcgrwin.psGraph[0].nPoint > 0);
    QVERIFY(probe::activeHost(w)->findChild<MissingNote *>()->isHidden());
    QVERIFY(QFile::copy(m_dir.filePath(QStringLiteral("known.s")), m_dir.filePath(QStringLiteral("later.s"))));
    QTRY_VERIFY_WITH_TIMEOUT(note->isHidden(), 6000);
}

void TestTmcgrout::markers()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    const QString wrong = probe::checkMarkers(w, 0);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcgrout::markersLayout()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    MfcViewWidget *host = probe::activeHost(w);
    QWidget *area = host->viewport();
    auto *m = host->findChild<GraphMarkers *>();
    const auto settle = [&]() {
        for (int i = 0; i < 4; ++i) {
            area->repaint();
            QTest::qWait(5);
        }
    };
    probe::setYType(v, TMC_GR_TYPE_SFD);
    probe::resizeTo(w, 1000, 700);
    const tmcmark::Curve c = m->graph().curves[1];
    const double param = c.param[12];

    // Правый щелчок мимо маркера открывает «Область просмотра» и маркер не убирает.
    m->add(1, param);
    bool opened = false;
    QTimer::singleShot(300, [&opened]() {
        if (QWidget *dialog = QApplication::activeModalWidget()) {
            opened = true;
            dialog->close();
        }
    });
    const tmcmark::Frame f = m->graph().frame;
    QTest::mouseClick(area, Qt::RightButton, Qt::NoModifier, QPoint(int(f.right) - 30, int(f.bottom) - 20));
    QTRY_VERIFY(opened);
    QCOMPARE(m->count(), 1);

    // Маркер левее видимого участка на графике не рисуется (слева от осей пусто).
    const float from = v->tmcgrwin.sGrWin.Xmin;
    const auto leftSide = [&]() { return area->grab(QRect(0, 0, int(f.left) - 2, area->height())).toImage(); };
    v->tmcgrwin.sGrWin.nAFlagX = FALSE;
    v->tmcgrwin.sGrWin.Xmin = float(c.x(12) + 0.02 * (f.xmax - f.xmin));
    settle();
    const QImage with = leftSide();
    m->clear();
    settle();
    QVERIFY(with == leftSide());
    v->tmcgrwin.sGrWin.Xmin = from;

    // Маркер не уходит за край видимого участка, даже если указатель ушёл.
    v->tmcgrwin.sGrWin.Xmax = float(c.x(20));
    settle();
    m->add(1, param);
    const tmcmark::Frame half = m->graph().frame;
    const QPoint grip(qRound(half.px(c.x(12))), qRound(half.py(c.y(12))) - 5);
    QTest::mousePress(area, Qt::LeftButton, Qt::NoModifier, grip);
    probe::dragTo(area, QPoint(int(half.right) + 100, grip.y()));
    QTest::mouseRelease(area, Qt::LeftButton, Qt::NoModifier, QPoint(int(half.right) + 100, grip.y()));
    QCOMPARE(m->count(), 1);
    QVERIFY2(std::fabs(m->readings(m->graph())[0].x - c.x(20)) < 1e-3, qPrintable(QString::number(m->readings(m->graph())[0].x)));
    // Второе нажатие двойного щелчка по маркеру — тоже его, а не графика.
    const QPointF on(qRound(half.px(c.x(20))), qRound(half.py(c.y(20))) - 5);
    QMouseEvent twice(QEvent::MouseButtonDblClick, on, area->mapToGlobal(on), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QVERIFY(static_cast<QObject *>(m)->eventFilter(area, &twice));
    QTest::mouseRelease(area, Qt::LeftButton, Qt::NoModifier, on.toPoint());
    m->clear();
    v->tmcgrwin.sGrWin.Xmax = float(f.xmax);

    // Отсчёты входят в размер рисунка: до них можно прокрутить, после удаления маркеров размер прежний.
    // Остаётся одна кривая с короткой подписью: отсчёты шире неё.
    probe::action(w, "actionAutoFit")->setChecked(false);
    for (const int other : {0, 2, 3, 4})
        v->GetDocument()->grdoc.psGraph[other].OutFlag = FALSE;
    settle();
    const CSize before = v->FitSize();
    m->add(1, c.param[40]);
    settle();
    const CSize one = v->FitSize();
    for (int i = 0; i < 40; ++i) {
        m->add(1, c.param[i]);
        v->tmcgrwin.psGraph[1].pPoint[i].y = -1.23456e-5f;
    }
    settle();
    QVERIFY2(v->FitSize().cx > before.cx, qPrintable(QStringLiteral("%1 и %2").arg(v->FitSize().cx).arg(before.cx)));
    QVERIFY2(v->FitSize().cy > before.cy + 200, qPrintable(QStringLiteral("%1 и %2").arg(v->FitSize().cy).arg(before.cy)));
    m->clear();
    settle();
    QCOMPARE(v->FitSize().cx, before.cx);
    QCOMPARE(v->FitSize().cy, before.cy);
    m->add(1, c.param[40]);   // ширина прежних длинных отсчётов забыта
    settle();
    QCOMPARE(v->FitSize().cx, one.cx);
    m->clear();

    // Прокрученный график: маркер встаёт под указателем.
    probe::setYType(v, TMC_GR_TYPE_SFD);
    v->SetScrollSizes(MM_HIMETRIC, CSize(60000, 40000));
    QVERIFY2(host->horizontalScrollBar()->maximum() > 20 && host->verticalScrollBar()->maximum() > 20,
             qPrintable(QStringLiteral("%1 и %2").arg(host->horizontalScrollBar()->maximum()).arg(host->verticalScrollBar()->maximum())));
    host->horizontalScrollBar()->setValue(20);
    host->verticalScrollBar()->setValue(20);
    settle();
    const tmcmark::Frame g = m->graph().frame;
    const tmcmark::Curve d = m->graph().curves[1];
    const QPoint click(qRound(g.px(d.x(12))) - host->horizontalScrollBar()->value(), qRound(g.py(d.y(12))) - host->verticalScrollBar()->value());
    QVERIFY(area->rect().contains(click));
    QTest::mouseClick(area, Qt::LeftButton, Qt::ControlModifier, click);
    QCOMPARE(m->count(), 1);
    const double where = m->readings(m->graph())[0].x;
    QVERIFY2(std::fabs(g.px(where) - g.px(d.x(12))) < 3, qPrintable(QStringLiteral("%1 вместо %2").arg(where).arg(d.x(12))));
    probe::action(w, "actionAutoFit")->setChecked(true);
}

/// Язык: при английском интерфейсе во всех окнах нет русского текста — и если язык сменили при открытых окнах.
void TestTmcgrout::language()
{
    QStringList bad;
    for (const bool switched : {false, true}) {
        tmci18n::setSetting(switched ? tmci18n::Lang::Ru : tmci18n::Lang::En);
        const QString how = switched ? QStringLiteral("смена языка") : QStringLiteral("сразу");
        MainWindow w;
        w.show();
        w.openDocument(m_doc);
        for (const char *name : {"actionSmithChart", "actionPolarElements", "actionTwoAxes", "actionNetwork", "actionMatching", "actionPhaseDifference", "actionMarkerTable"})
            probe::action(w, name)->trigger();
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

void TestTmcgrout::viewportPanel()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    probe::setYType(v, TMC_GR_TYPE_WSVR);
    const QString wrong = probe::checkViewport(w, {{"actionSmithChart", "smithWindow"}, {"actionPolarElements", "polarElementWindow"},
                                                   {"actionTwoAxes", "twoAxesWindow"}, {"actionNetwork", "networkWindow"}, {"actionMatching", "matchWindow"},
                                                   {"actionFault", "faultWindow"}, {"actionFamily", "familyWindow"}, {"actionBalance", "balanceWindow"}, {"actionReference", "referenceWindow"}, {"actionPhaseDifference", "phaseDifference"}},
                                               "IDC_GREDIT_SFILENAME2", m_dir.filePath(QStringLiteral("known.png")));
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));

    // Вид фазы: список сам включает фазу, флажок разворота доступен только при прежнем виде.
    const auto choose = [&w](int index, const char *radio) {
        bool unwrap = true;
        probe::withViewport(w, [&](QDialog *d) {
            QComboBox *list = d->findChild<QComboBox *>(QStringLiteral("phaseView"));
            list->setCurrentIndex(index);
            emit list->activated(index);
            unwrap = d->findChild<QCheckBox *>(QStringLiteral("actionPhaseUnwrap"))->isEnabled();
            if (radio)
                d->findChild<QRadioButton *>(QString::fromLatin1(radio))->click();
            d->findChild<QAbstractButton *>(QStringLiteral("IDOK"))->click();
        });
        return unwrap;
    };
    probe::setYType(v, TMC_GR_TYPE_L);
    QVERIFY(!choose(TMC_PHASE_DELAY, nullptr));
    QCOMPARE(g_nTmcPhaseView, int(TMC_PHASE_DELAY));
    QCOMPARE(int(v->tmcgrwin.nYType), TMC_GR_TYPE_SFD);
    QVERIFY(QString::fromLocal8Bit(v->AxisYName()).contains(QStringLiteral("ns")));
    // Другая величина, выбранная после вида фазы, остаётся.
    choose(TMC_PHASE_CONTINUOUS, "IDC_GREDIT_SFILENAME2");
    QCOMPARE(g_nTmcPhaseView, int(TMC_PHASE_CONTINUOUS));
    QCOMPARE(int(v->tmcgrwin.nYType), TMC_GR_TYPE_L);
    // Радианы не заменяются градусами.
    probe::setYType(v, TMC_GR_TYPE_SFR);
    choose(TMC_PHASE_WRAPPED, nullptr);
    QCOMPARE(int(v->tmcgrwin.nYType), TMC_GR_TYPE_SFR);
    QVERIFY(choose(TMC_PHASE_LEGACY, nullptr));
    QCOMPARE(g_nTmcPhaseView, int(TMC_PHASE_LEGACY));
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
    // Маркер показывает задержку и называет её, а не фазу.
    auto *markers = w.findChild<GraphMarkers *>();
    QVERIFY(markers && markers->addExtreme(1, true));
    const MarkerGraph g = markers->graph();
    QCOMPARE(g.yName, tmcAxisName("Group delay - ns"));
    QVERIFY(std::fabs(markers->readings(g).constFirst().y - 1e9 * delayOf(1)) < 1e-3);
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

void TestTmcgrout::errorInLabel()
{
    QFile good(m_doc), bad(m_dir.filePath(QStringLiteral("faults.soc")));
    QVERIFY(good.open(QIODevice::ReadOnly) && bad.open(QIODevice::WriteOnly));
    QByteArray text = good.readAll();
    const qsizetype at = text.lastIndexOf("known.s");       // последняя кривая ищет несуществующий файл
    QVERIFY(at > 0);
    bad.write(text.replace(at, 7, "gone.s"));
    bad.close();
    MainWindow w;
    w.resize(1300, 800);
    CTMCGROUTView *v = openWithView(w, bad.fileName(), "actionPhaseViewLegacy");
    QVERIFY(v);
    MfcViewWidget *host = probe::activeHost(w);
    QWidget *area = host->viewport();
    host->grab();       // подписи получают место при рисовании
    QPoint hit(-1, -1);
    int hands = 0;
    for (int k = 0; k < 40 * (area->height() / 6); ++k) {
        const QPoint p(area->width() * (k % 40) / 40, 4 + 6 * (k / 40));
        QMouseEvent e(QEvent::MouseMove, p, area->mapToGlobal(p), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(area, &e);
        if (area->cursor().shape() == Qt::PointingHandCursor) {
            hands += hit.y() != p.y();
            hit = p;
        }
    }
    QVERIFY2(hands > 0 && hands < 8, qPrintable(QString::number(hands)));        // одна строка, а не весь столбец
    QTest::mouseClick(area, Qt::LeftButton, Qt::NoModifier, hit);
    QDialog *d = w.findChild<QDialog *>(QStringLiteral("errorDialog"));
    QVERIFY(d && d->isVisible());
    QVERIFY(d->findChild<QLabel *>(QStringLiteral("errorMeaning"))->text().contains(QLatin1String("gone.s")));
    d->close();
}

void TestTmcgrout::recentInEmptyWindow()
{
    MainWindow w;
    w.show();
    auto *panel = w.findChild<QWidget *>(QStringLiteral("welcomePanel"));
    QVERIFY(panel);
    QTRY_VERIFY(panel->isVisible());
    w.openDocument(m_doc);
    QTRY_VERIFY(!panel->isVisible());
    w.findChild<QMdiArea *>()->activeSubWindow()->close();
    QTRY_VERIFY(panel->isVisible());
    auto *list = panel->findChild<QListWidget *>(QStringLiteral("recentList"));
    QVERIFY(list && list->count() >= 1);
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

void TestTmcgrout::smithChart()
{
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, m_doc, "actionPhaseViewLegacy");
    probe::action(w, "actionSmithChart")->trigger();
    SmithWindow *s = w.findChild<SmithWindow *>();
    QVERIFY(s && s->isVisible());
    QCOMPARE(s->chart()->curves().size(), 2);
    QCOMPARE(s->chart()->curves()[0].id, 0);
    QCOMPARE(s->chart()->curves()[1].id, 3);
    for (const char *name : {"S21", "S12", "E21"})
        QVERIFY(s->note().contains(QLatin1String(name)));

    probe::setYType(v, TMC_GR_TYPE_WSVR);
    for (const int j : {0, 17, 40}) {
        s->chart()->addMarker(0, 1 + 0.05 * j);
        s->chart()->addMarker(3, 1 + 0.05 * j);
    }
    const QTableWidget *t = s->findChild<QTableWidget *>();
    QCOMPARE(t->rowCount(), 6);
    for (int k = 0; k < 6; ++k) {
        const int j = k < 2 ? 0 : k < 4 ? 17 : 40;
        QVERIFY(std::fabs(t->item(k, 6)->text().toDouble() - v->tmcgrwin.psGraph[k % 2 ? 3 : 0].pPoint[j].y) < 1e-3);
        const std::complex<double> truth = k % 2 ? known::line2x2::s(2, 2, 1e9 + 5e7 * j) : known::line2x2::s(1, 1, 1e9 + 5e7 * j);
        QVERIFY(std::fabs(tmcphase::wrapSigned(t->item(k, 3)->text().toDouble() - std::arg(truth) * 180 / known::kPi, 360)) < 0.01);
    }
}

void TestTmcgrout::notCalculatedElement()
{
    // Возбуждался только вход 1, как в большинстве заданий: S12 и S22 в файле не заполнены.
    const QString path = m_dir.filePath(QStringLiteral("one_port.s")), doc = m_dir.filePath(QStringLiteral("one_port.soc"));
    QByteArray name = path.toLocal8Bit();
    for (int k = 0; k < 3; ++k) {
        _complex column[2];
        for (int row = 0; row < 2; ++row) {
            column[row].x = known::line2x2::s(row + 1, 1, 1e9 + 5e7 * k).real();
            column[row].y = known::line2x2::s(row + 1, 1, 1e9 + 5e7 * k).imag();
        }
        QCOMPARE(save_S_matrix_element(1, name.data(), column, 1e9 + 5e7 * k, 2), 0);
    }
    probe::writeText(doc, "#TMCGROUT\r\none_port.s S11 1 1 1 1 1\r\none_port.s S22 1 2 1 2 1\r\n"
                          "{[*1;1;1;1*one_port.s]} E11 1 1 1 1 1\r\n");
    MainWindow w;
    CTMCGROUTView *v = openWithView(w, doc, "actionPhaseViewLegacy");
    for (const double p : TmcPhaseCurve(v->GetDocument()->grdoc.psGraph[1], 3, false, false))
        QVERIFY2(std::isnan(p), qPrintable(QString::number(p)));
    probe::action(w, "actionSmithChart")->trigger();
    SmithWindow *s = w.findChild<SmithWindow *>();
    QCOMPARE(s->chart()->curves().size(), 1);
    QCOMPARE(s->chart()->curves()[0].name, QStringLiteral("S11"));
    QVERIFY(s->note().contains(QStringLiteral("S22")));
    QVERIFY(s->note().contains(QStringLiteral("E11")));   // у выражения сопротивления нет
}

void TestTmcgrout::smithFollowsCalculation()
{
    const QString data = m_dir.filePath(QStringLiteral("smith.s")), doc = m_dir.filePath(QStringLiteral("smith.soc"));
    QVERIFY(known::writeS2x2(data, 1e9, 5e7, 2, known::line2x2::s));
    probe::writeText(doc, "#TMCGROUT\r\nsmith.s S11 1 1 1 1 1\r\n");
    MainWindow w;
    openWithView(w, doc, "actionPhaseViewLegacy");
    probe::action(w, "actionSmithChart")->trigger();
    SmithWindow *s = w.findChild<SmithWindow *>();
    QCOMPARE(s->chart()->curves()[0].point.size(), size_t(2));
    s->chart()->addMarker(0, 1.05);
    for (int step = 3; step <= 5; ++step) {   // каждая посчитанная частота добавляет точку
        QVERIFY(known::writeS2x2(data, 1e9 + 5e7 * (step - 1), 5e7, 1, known::line2x2::s));
        QTRY_COMPARE_WITH_TIMEOUT(s->chart()->curves()[0].point.size(), size_t(step), 4000);
    }
    QCOMPARE(s->chart()->markers()[0].param, 1.05);
    QVERIFY(std::abs(s->chart()->curves()[0].point.back() - known::line2x2::s(1, 1, 1.2e9)) < 1e-6);
}

void TestTmcgrout::smithShortCircuitOfKernels()
{
    // Стенка в 150 мм от входа: в H-ядре METAL (канал 60 мм, волна H10), в X-ядре MAGNETIC (волна ТЕМ).
    const double c = known::kC, f = 3.6e9, length = 0.150;
    const double betaH = 2 * known::kPi / c * std::sqrt(f * f - std::pow(c / 0.12, 2)), betaX = 2 * known::kPi / c * f;
    for (const bool x : {false, true}) {
        const QString name = x ? QStringLiteral("short_x") : QStringLiteral("short_h");
        const QString data = m_dir.filePath(name + QStringLiteral(".s")), doc = m_dir.filePath(name + QStringLiteral(".soc"));
        QVERIFY(QFile::copy(QStringLiteral(TMC_TEST_DATA "/") + name + QStringLiteral(".s"), data));
        probe::writeText(doc, "#TMCGROUT\r\n" + name.toLatin1() + ".s S11 1 1 1 1 1\r\n");
        MainWindow w;
        openWithView(w, doc, "actionPhaseViewLegacy");
        probe::action(w, "actionSmithChart")->trigger();
        SmithWindow *s = w.findChild<SmithWindow *>();
        s->findChild<QCheckBox *>(QStringLiteral("xKernel"))->setChecked(x);
        QCOMPARE(s->chart()->curves().size(), 1);
        // Перенос плоскости отсчёта к стенке.
        const tmcsmith::Complex g = s->chart()->curves()[0].point[0] * std::polar(1.0, 2 * (x ? betaX : betaH) * length);
        QVERIFY2(std::abs(g + 1.0) < 0.03, qPrintable(QStringLiteral("%1: %2 %3").arg(name).arg(g.real()).arg(g.imag())));
    }
}

void TestTmcgrout::smithWithoutData()
{
    const QString doc = m_dir.filePath(QStringLiteral("nodata.soc"));
    probe::writeText(doc, "#TMCGROUT\r\nmissing.s M 1 1 1 1 1\r\n");
    MainWindow w;
    openWithView(w, doc, "actionPhaseViewLegacy");
    probe::action(w, "actionSmithChart")->trigger();
    SmithWindow *s = w.findChild<SmithWindow *>();
    QVERIFY(s->chart()->curves().isEmpty());
    QVERIFY(!s->note().isEmpty());
    QVERIFY(!s->grab().isNull());
    MainWindow empty;
    QVERIFY(!probe::action(empty, "actionSmithChart")->isEnabled());
}

/// Резонансная частота проходного контура, ГГц.
static constexpr double kResonance = 10.005;
/// Его нагруженная добротность.
static constexpr double kQuality = 40;

/// @brief Элементы S проходного контура без потерь.
/// @param[in] row  строка
/// @param[in] col  столбец
/// @param[in] f    частота, Гц
/// @return Коэффициент.
static std::complex<double> resonator(int row, int col, double f)
{
    const double u = f * 1e-9 / kResonance;
    const std::complex<double> t = 1.0 / std::complex<double>(1, kQuality * (u - 1 / u));
    return row == col ? 1.0 - t : t;
}

QString TestTmcgrout::writeResonator(const char *name, int n)
{
    const QString base = m_dir.filePath(QString::fromLatin1(name));
    known::writeS2x2(base + QStringLiteral(".s"), 9e9, 2e7, n, resonator);
    probe::writeText(base + QStringLiteral(".soc"), QByteArray("#TMCGROUT\r\n") + name + ".s S11 1 1 1 1 1\r\n" + name + ".s S21 1 2 1 1 1\r\n");
    return base + QStringLiteral(".soc");
}

MatchWindow *TestTmcgrout::openMatching(MainWindow &w, const QString &doc, int view)
{
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionMatching")->trigger();
    MatchWindow *m = w.findChildren<MatchWindow *>().last();
    m->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(view);
    return m;
}

void TestTmcgrout::matchingBand()
{
    const QString doc = writeResonator("res", 99);
    MainWindow w;
    MatchWindow *m = openMatching(w, doc, MATCH_VIEW_BAND);
    const QTableWidget *t = m->findChild<QTableWidget *>();
    QCOMPARE(t->rowCount(), 1);
    QCOMPARE(t->columnCount(), 8);
    const auto cell = [t](int c) { return t->item(0, c)->text().toDouble(); };
    QVERIFY(std::fabs(cell(0) - kResonance) < 1e-3);
    QVERIFY2(std::fabs(cell(7) - kQuality) < 0.5, qPrintable(t->item(0, 7)->text()));
    QVERIFY(std::fabs(cell(5) - 1000 * kResonance / (3 * kQuality)) < 1);   // |S11|^2 = 0,1 при расстройке 1/3
    QVERIFY(std::fabs(cell(4) - cell(3) - 1e-3 * cell(5)) < 1e-3);
    QCOMPARE(m->plot()->series()[0].y.size(), size_t(99));

    // Передача того же контура: те же f0 и Q, ширина по половине мощности — f0/Q.
    m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
    QCOMPARE(t->columnCount(), 7);
    QCOMPARE(m->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->value(), -3.0);
    QVERIFY(std::fabs(cell(0) - kResonance) < 1e-3 && std::fabs(cell(6) - kQuality) < 0.5);
    QVERIFY(std::fabs(cell(4) - 1000 * kResonance / kQuality) < 2);
    // Строка, выбранная в таблице с другими столбцами, не остаётся выделенной наполовину.
    m->findChild<QTableWidget *>()->setCurrentCell(0, 0);
    m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(0);
    QVERIFY(t->selectedItems().isEmpty());
    m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
    m->findChild<QPushButton *>(QStringLiteral("copyTable"))->click();
    QCOMPARE(QApplication::clipboard()->text().count(QLatin1Char('\n')), 2);
    QVERIFY(!m->grab().isNull());

    // Полоса за краем графика: 9 … 10,02 ГГц.
    MatchWindow *cut = openMatching(w, writeResonator("cut", 52), MATCH_VIEW_BAND);
    const QTableWidget *c = cut->findChild<QTableWidget *>();
    QCOMPARE(c->rowCount(), 1);
    QCOMPARE(c->item(0, 4)->text(), QStringLiteral("> 10.02"));
    QVERIFY(c->item(0, 5)->text().startsWith(QLatin1String("> ")));
}

void TestTmcgrout::matchingBalance()
{
    MainWindow w;
    // В документе нет S21: сумма всё равно берётся по всему столбцу.
    const QString base = m_dir.filePath(QStringLiteral("lossless"));
    QVERIFY(known::writeS2x2(base + QStringLiteral(".s"), 9e9, 2e7, 99, resonator));
    probe::writeText(base + QStringLiteral(".soc"), "#TMCGROUT\r\nlossless.s S11 1 1 1 1 1\r\n");
    MatchWindow *m = openMatching(w, base + QStringLiteral(".soc"), MATCH_VIEW_BALANCE);
    QCOMPARE(m->plot()->series()[0].y.size(), size_t(99));
    for (const double y : m->plot()->series()[0].y)
        QVERIFY2(std::fabs(y) < 1e-6, qPrintable(QString::number(y)));
    QVERIFY(m->plot()->range().height() >= 0.02);   // ошибки округления не растянуты на весь график

    MatchWindow *lossy = openMatching(w, m_doc, MATCH_VIEW_BALANCE);
    QComboBox *curve = lossy->findChild<QComboBox *>(QStringLiteral("curve"));
    QCOMPARE(curve->count(), 4);   // выражение не анализируется
    for (int i = 0; i < 4; ++i) {
        curve->setCurrentIndex(i);   // S11 и S21 — возбуждён вход 1, S12 и S22 — вход 2
        double loss = 1;
        for (const int row : {1, 2})
            loss -= std::norm(known::line2x2::s(row, i < 2 ? 1 : 2, 1e9));
        for (const double y : lossy->plot()->series()[0].y)
            QVERIFY(std::fabs(y - loss) < 1e-6);
    }
}

void TestTmcgrout::matchingReImAndImpedance()
{
    MainWindow w;
    MatchWindow *m = openMatching(w, m_doc, MATCH_VIEW_REIM);
    QCOMPARE(m->plot()->series().size(), 2);
    for (int j = 0; j < 41; ++j) {
        const std::complex<double> s = known::line2x2::s(1, 1, 1e9 + 5e7 * j);
        QVERIFY(std::fabs(m->plot()->series()[0].y[size_t(j)] - s.real()) < 1e-6);
        QVERIFY(std::fabs(m->plot()->series()[1].y[size_t(j)] - s.imag()) < 1e-6);
    }
    QComboBox *view = m->findChild<QComboBox *>(QStringLiteral("view"));
    view->setCurrentIndex(MATCH_VIEW_Z);
    QCheckBox *x = m->findChild<QCheckBox *>(QStringLiteral("xKernel"));
    for (const double sign : {1.0, -1.0}) {
        x->setChecked(sign < 0);
        for (int j = 0; j < 41; ++j) {
            const std::complex<double> s = sign * known::line2x2::s(1, 1, 1e9 + 5e7 * j), z = (1.0 + s) / (1.0 - s);
            QVERIFY(std::fabs(m->plot()->series()[0].y[size_t(j)] - z.real()) < 1e-5);
            QVERIFY(std::fabs(m->plot()->series()[1].y[size_t(j)] - z.imag()) < 1e-5);
        }
    }
    m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
    QVERIFY(m->plot()->series().isEmpty());
    QVERIFY(m->note().contains(QStringLiteral("S11")));   // объяснено, для чего сопротивление есть
}

void TestTmcgrout::matchingNetwork()
{
    MainWindow w;
    MatchWindow *m = openMatching(w, m_doc, MATCH_VIEW_NETWORK);
    QDoubleSpinBox *freq = m->findChild<QDoubleSpinBox *>(QStringLiteral("freq")), *width = m->findChild<QDoubleSpinBox *>(QStringLiteral("width"));
    QTableWidget *t = m->findChild<QTableWidget *>();
    freq->setValue(2.21);   // ближайшая точка — 2,2 ГГц
    for (const double a : {0.0, 100.0}) {
        width->setValue(a);
        const double fc = a > 0 ? known::kC / 0.2 : 0, wave = 1000 * known::kC / std::sqrt(2.2e9 * 2.2e9 - fc * fc);
        QCOMPARE(t->rowCount(), 6);
        for (int r = 0; r < 6; ++r) {
            t->setCurrentCell(r, 0);
            QCOMPARE(m->plot()->series().size(), 3);
            QCOMPARE(m->plot()->series()[1].y[24], -60.0);   // отражения нет; ниже кривая не рисуется
            QVERIFY(std::fabs(m->plot()->series()[0].y[24] - 20 * std::log10(0.3)) < 1e-4);
            for (const int c : {1, 4})
                QVERIFY(std::fabs(t->item(r, c + 1)->text().toDouble() - wave * t->item(r, c)->text().toDouble()) < 1e-3 * wave);
            QVERIFY(t->item(r, 6)->text() != QStringLiteral("—"));
        }
        // Ниже критической частоты 1,5 ГГц линия волну не проводит.
        QCOMPARE(std::isfinite(m->plot()->series()[1].y[0]), a == 0);
    }
    // Исходную и согласованную кривые и линию уровня видно по отдельности, какого бы цвета ни была кривая документа.
    const QList<PlotSeries> shown = m->plot()->series();
    QVERIFY(shown[0].color != shown[1].color && shown[1].color != shown[2].color && shown[0].color != shown[2].color);
    // Смена кривой не сбрасывает введённую частоту.
    QComboBox *curve = m->findChild<QComboBox *>(QStringLiteral("curve"));
    curve->setCurrentIndex(3);
    QCOMPARE(freq->value(), 2.21);
    curve->setCurrentIndex(0);
    QCOMPARE(freq->value(), 2.21);
    freq->setValue(1.2);
    QCOMPARE(t->item(0, 2)->text(), QStringLiteral("—"));
    QVERIFY(std::isfinite(t->item(0, 1)->text().toDouble()) && t->item(0, 1)->text() != QStringLiteral("—"));
    QVERIFY(!m->grab().isNull());
    width->setValue(0);
}

void TestTmcgrout::matchingFollowsCalculation()
{
    const QString doc = writeResonator("grow", 30), data = m_dir.filePath(QStringLiteral("grow.s"));
    MainWindow w;
    MatchWindow *m = openMatching(w, doc, MATCH_VIEW_BAND);
    const QTableWidget *t = m->findChild<QTableWidget *>();
    QCOMPARE(t->rowCount(), 0);   // до резонанса ещё не посчитано
    QVERIFY(!m->note().isEmpty());
    QVERIFY(known::writeS2x2(data, 9.6e9, 2e7, 60, resonator));
    QTRY_COMPARE_WITH_TIMEOUT(m->plot()->series()[0].y.size(), size_t(90), 5000);
    QCOMPARE(t->rowCount(), 1);

    m->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(MATCH_VIEW_NETWORK);
    m->findChild<QDoubleSpinBox *>(QStringLiteral("freq"))->setValue(9.5);
    m->findChild<QTableWidget *>()->setCurrentCell(3, 0);
    QVERIFY(known::writeS2x2(data, 10.8e9, 2e7, 5, resonator));
    QTRY_COMPARE_WITH_TIMEOUT(m->plot()->series()[0].y.size(), size_t(95), 5000);
    QCOMPARE(m->findChild<QDoubleSpinBox *>(QStringLiteral("freq"))->value(), 9.5);
    QCOMPARE(t->currentRow(), 3);
    QCOMPARE(m->findChild<QComboBox *>(QStringLiteral("curve"))->currentIndex(), 0);
}

void TestTmcgrout::matchingSettings()
{
    const QString doc = writeResonator("set", 99);
    {
        MainWindow w;
        MatchWindow *m = openMatching(w, doc, MATCH_VIEW_BAND);
        QDoubleSpinBox *level = m->findChild<QDoubleSpinBox *>(QStringLiteral("level"));
        level->setValue(-20);
        m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
        level->setValue(-1);
        m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(0);
        QCOMPARE(level->value(), -20.0);
        m->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(MATCH_VIEW_NETWORK);
    }
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionMatching")->trigger();
    MatchWindow *m = w.findChild<MatchWindow *>();
    QCOMPARE(m->findChild<QComboBox *>(QStringLiteral("view"))->currentIndex(), int(MATCH_VIEW_NETWORK));
    QDoubleSpinBox *level = m->findChild<QDoubleSpinBox *>(QStringLiteral("level"));
    QCOMPARE(level->value(), -20.0);
    m->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(MATCH_VIEW_BAND);
    level->setValue(-10);
    m->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
    QCOMPARE(level->value(), -1.0);
    level->setValue(-3);
}

void TestTmcgrout::matchingDegenerate()
{
    const QString empty = m_dir.filePath(QStringLiteral("empty_match.soc")), doc = m_dir.filePath(QStringLiteral("odd_match.soc"));
    probe::writeText(empty, "#TMCGROUT\r\nmissing.s M 1 1 1 1 1\r\n");
    const auto zeroInside = [](int row, int col, double f) {
        return f > 1.08e9 && f < 1.12e9 ? std::complex<double>() : known::line2x2::s(row, col, f);
    };
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("zero_match.s")), 1e9, 5e7, 9, zeroInside));
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("one_match.s")), 1e9, 5e7, 1, known::line2x2::s));
    QByteArray name = m_dir.filePath(QStringLiteral("port_match.s")).toLocal8Bit();
    for (int k = 0; k < 3; ++k) {   // возбуждался только вход 1
        _complex column[2];
        column[0].x = column[1].x = 0.5;
        column[0].y = column[1].y = 0.1 * k;
        QCOMPARE(save_S_matrix_element(1, name.data(), column, 1e9 + 5e7 * k, 2), 0);
    }
    probe::writeText(doc, "#TMCGROUT\r\nzero_match.s Z 1 1 1 1 1\r\none_match.s O 1 1 1 1 1\r\nport_match.s P 1 2 1 2 1\r\n");
    MainWindow w;
    for (int view = MATCH_VIEW_BAND; view <= MATCH_VIEW_NETWORK; ++view) {
        MatchWindow *none = openMatching(w, empty, view);
        QVERIFY(none->plot()->series().isEmpty() && !none->note().isEmpty());
        QVERIFY(!none->grab().isNull());
        MatchWindow *m = openMatching(w, doc, view);
        QComboBox *curve = m->findChild<QComboBox *>(QStringLiteral("curve"));
        QCOMPARE(curve->count(), 3);
        QVERIFY(std::isnan(m->plot()->series()[0].y[2]));   // частота с ошибкой расчёта — не согласование
        for (int i = 0; i < 3; ++i) {
            curve->setCurrentIndex(i);
            QVERIFY(!m->grab().isNull());
            QVERIFY(!m->note().isEmpty());
            QVERIFY(std::isfinite(m->plot()->range().height()) && m->plot()->range().height() > 0);
        }
        for (const PlotSeries &s : m->plot()->series().mid(0, 1))
            for (const double y : s.y)
                QVERIFY(std::isnan(y));   // вход 2 не возбуждался
    }
    MainWindow none;
    QVERIFY(!probe::action(none, "actionMatching")->isEnabled());
}

void TestTmcgrout::polarElements()
{
    // Документ с одним S11: передача всё равно предлагается, и окно открывается на ней.
    const QString only = m_dir.filePath(QStringLiteral("only.soc"));
    probe::writeText(only, "#TMCGROUT\r\nknown.s S11 1 1 1 1 1\r\n");
    MainWindow w;
    w.show();
    w.openDocument(only);
    probe::action(w, "actionPolarElements")->trigger();
    PolarElementWindow *p = w.findChildren<PolarElementWindow *>().last();
    ElementBox *what = p->findChild<ElementBox *>();
    QCOMPARE(what->currentText(), QStringLiteral("S21 known"));
    QCOMPARE(what->count(), 3 + 4);     // график, передача, отражение и четыре элемента
    QCOMPARE(p->chart()->curves().size(), 1);
    RoundCurve c = p->chart()->curves()[0];
    QCOMPARE(c.point.size(), size_t(41));
    for (size_t j = 0; j < 41; ++j)     // край диаграммы — 1: 0,9 округлено вверх
        QVERIFY(std::abs(c.point[j] - known::line2x2::s(2, 1, 1e9 + 5e7 * double(j))) < 1e-6);
    p->chart()->addMarker(c.id, 2.0);
    const QTableWidget *t = p->findChild<QTableWidget *>(QStringLiteral("markers"));
    QVERIFY(std::fabs(t->item(0, 2)->text().toDouble() - 0.9) < 1e-4 && std::fabs(t->item(0, 3)->text().toDouble() - 20 * std::log10(0.9)) < 1e-3);
    QVERIFY(std::fabs(t->item(0, 4)->text().toDouble() - std::arg(known::line2x2::s(2, 1, 2e9)) * 180 / known::kPi) < 0.01);
    QCOMPARE(p->dataAsText().count(QLatin1Char('\n')), 42);

    // Децибелы: 0,9 = -0,9 дБ, край — 0 дБ, центр — -40 дБ.
    p->findChild<QComboBox *>(QStringLiteral("scale"))->setCurrentIndex(1);
    c = p->chart()->curves()[0];
    QVERIFY(std::fabs(std::abs(c.point[3]) - (1 + 20 * std::log10(0.9) / 40)) < 1e-6);
    p->findChild<QComboBox *>(QStringLiteral("scale"))->setCurrentIndex(0);
    // Отражение; знак X-ядра — поворот на 180°.
    what->setCurrentIndex(what->findData(int(ELEMENTS_REFLECTION)));
    QCOMPARE(p->chart()->curves().size(), 2);
    const std::complex<double> before = p->chart()->curves()[0].point[5];
    QVERIFY(std::fabs(std::abs(before) - 1) < 1e-5);    // край — 0,3
    p->findChild<QCheckBox *>(QStringLiteral("xKernel"))->setChecked(true);
    QVERIFY(std::abs(before + p->chart()->curves()[0].point[5]) < 1e-9);
    QVERIFY(!p->grab().isNull());
    MainWindow empty;
    QVERIFY(!probe::action(empty, "actionPolarElements")->isEnabled());
}

void TestTmcgrout::twoAxes()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    probe::action(w, "actionTwoAxes")->trigger();
    TwoAxesWindow *a = w.findChildren<TwoAxesWindow *>().last();
    QCOMPARE(a->plot()->series().size(), 2);
    const QList<PlotSeries> s = a->plot()->series();
    QVERIFY(!s[0].right && s[1].right && s[1].dash && s[0].color != s[1].color);
    for (size_t j = 0; j < 41; ++j) {
        const std::complex<double> v = known::line2x2::s(2, 1, 1e9 + 5e7 * double(j));
        QVERIFY(std::fabs(s[0].y[j] - 20 * std::log10(0.9)) < 1e-5);
        QVERIFY(std::fabs(std::remainder(s[1].y[j] - std::arg(v) * 180 / known::kPi, 360)) < 1e-3);
    }
    QVERIFY(a->plot()->visibleRight().second < 200);
    // Задержка линии 0,5 м.
    a->findChild<QComboBox *>(QStringLiteral("phase"))->setCurrentIndex(2);
    for (const double v : a->plot()->series()[1].y)
        QVERIFY2(std::fabs(v - 1e9 * known::line2x2::kLength / known::kC) < 1e-3, qPrintable(QString::number(v)));
    // Логарифмическая ось: место 2 ГГц между 1 и 3 ГГц — не посередине. Другие окна её не наследуют.
    QCheckBox *log = a->findChild<QCheckBox *>(QStringLiteral("logX"));
    log->setChecked(true);
    QVERIFY(a->plot()->log(ChartWidget::X));
    QVERIFY(!a->grab().isNull());
    MatchWindow *m = openMatching(w, m_doc, MATCH_VIEW_BAND);
    QVERIFY(!m->plot()->log(ChartWidget::X));
    a->plot()->setLog(ChartWidget::X, false, false);
    QVERIFY(!log->isChecked());
    // Все кривые графика: выражение не показывается.
    ElementBox *what = a->findChild<ElementBox *>();
    what->setCurrentIndex(what->findData(int(ELEMENTS_GRAPH)));
    QCOMPARE(a->plot()->series().size(), 8);
    a->findChild<QComboBox *>(QStringLiteral("phase"))->setCurrentIndex(0);
}

/// @brief S последовательного сопротивления z = 0,4 + j f / 2 ГГц в линии.
static std::complex<double> seriesElement(int row, int col, double f)
{
    const std::complex<double> z(0.4, f / 2e9);
    return row == col ? z / (z + 2.0) : 2.0 / (z + 2.0);
}

void TestTmcgrout::networkMatrices()
{
    // Каждый вход возбуждался в своём файле, как это делают в расчётах.
    for (const int port : {1, 2}) {
        QByteArray name = m_dir.filePath(QStringLiteral("series%1.s").arg(port)).toLocal8Bit();
        for (int k = 0; k < 21; ++k) {
            const double f = 1e9 + 1e8 * k;
            _complex column[2];
            for (const int row : {1, 2}) {
                column[row - 1].x = seriesElement(row, port, f).real();
                column[row - 1].y = seriesElement(row, port, f).imag();
            }
            QCOMPARE(save_S_matrix_element(port, name.data(), column, f, 2), 0);
        }
    }
    const QString one = m_dir.filePath(QStringLiteral("series_one.soc")), both = m_dir.filePath(QStringLiteral("series_both.soc"));
    probe::writeText(one, "#TMCGROUT\r\nseries1.s S11 1 1 1 1 1\r\n");
    probe::writeText(both, "#TMCGROUT\r\nseries1.s S11 1 1 1 1 1\r\nseries2.s S22 1 2 1 2 1\r\n");
    for (const QString &doc : {one, both}) {
        MainWindow w;
        w.show();
        w.openDocument(doc);
        probe::action(w, "actionNetwork")->trigger();
        NetworkWindow *n = w.findChildren<NetworkWindow *>().last();
        QCOMPARE(n->note().contains(QRegularExpression(QStringLiteral("ДОПУЩЕНИЕ|ASSUMPTION"))), doc == one);
        QComboBox *view = n->findChild<QComboBox *>(QStringLiteral("view"));
        view->setCurrentIndex(NETWORK_VIEW_ABCD);
        QCOMPARE(n->plot()->series().size(), 8);
        for (size_t j = 0; j < 21; ++j) {
            const double x = 0.5 * n->plot()->series()[0].x[j];
            const double expected[8] = {1, 0, 0.4, x, 0, 0, 1, 0};
            for (int c = 0; c < 8; ++c)
                QVERIFY2(std::fabs(n->plot()->series()[c].y[j] - expected[c]) < 1e-5, qPrintable(QStringLiteral("%1 %2").arg(c).arg(n->plot()->series()[c].y[j])));
        }
        n->findChild<QDoubleSpinBox *>(QStringLiteral("z0"))->setValue(50);
        n->findChild<QDoubleSpinBox *>(QStringLiteral("freq"))->setValue(2.02);     // ближайшая точка — 2 ГГц
        const QTableWidget *t = n->findChild<QTableWidget *>();
        QCOMPARE(t->rowCount(), 4);
        QVERIFY(std::fabs(t->item(1, 1)->text().toDouble() - 20) < 1e-3 && std::fabs(t->item(1, 2)->text().toDouble() - 50) < 1e-3);
        n->findChild<QDoubleSpinBox *>(QStringLiteral("z0"))->setValue(0);
        // Один элемент модулем и фазой; матрицы Z у последовательного сопротивления нет, Y есть.
        n->findChild<QComboBox *>(QStringLiteral("element"))->setCurrentIndex(2);
        n->findChild<QComboBox *>(QStringLiteral("part"))->setCurrentIndex(1);
        QCOMPARE(n->plot()->series().size(), 2);
        QVERIFY(std::fabs(n->plot()->series()[0].y[10] - std::hypot(0.4, 1)) < 1e-5 && n->plot()->series()[1].right);
        view->setCurrentIndex(NETWORK_VIEW_Z);
        QVERIFY(std::isnan(n->plot()->series()[0].y[10]));
        QVERIFY(n->note().contains(QStringLiteral("21")));
        view->setCurrentIndex(NETWORK_VIEW_Y);
        QVERIFY(std::fabs(n->plot()->series()[0].y[10] - 1 / std::hypot(0.4, 1)) < 1e-5);
        n->findChild<QComboBox *>(QStringLiteral("part"))->setCurrentIndex(0);
        QVERIFY(!n->grab().isNull());
        // Невзаимность по одному расчёту не определяется — окно говорит об этом.
        view->setCurrentIndex(NETWORK_VIEW_DIFFERENCE);
        QCOMPARE(n->plot()->series().isEmpty(), doc == one);
        QVERIFY(!n->note().isEmpty());
        view->setCurrentIndex(NETWORK_VIEW_Z);
        // Тот же вход дважды — объяснение вместо графика.
        n->findChild<QComboBox *>(QStringLiteral("second"))->setCurrentIndex(0);
        QVERIFY(n->plot()->series().isEmpty() && !n->note().isEmpty());
    }
}

void TestTmcgrout::nonReciprocity()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    probe::action(w, "actionNetwork")->trigger();
    NetworkWindow *n = w.findChildren<NetworkWindow *>().last();
    n->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(NETWORK_VIEW_DIFFERENCE);
    const QList<PlotSeries> s = n->plot()->series();
    QCOMPARE(s.size(), 4);
    for (size_t j = 0; j < 41; ++j) {
        const double f = 1e9 + 5e7 * double(j);
        QVERIFY(std::fabs(s[0].y[j] - s[1].y[j] - 20 * std::log10(1.5)) < 1e-4);
        QVERIFY(std::fabs(s[2].y[j] - 20 * std::log10(std::abs(known::line2x2::s(2, 1, f) - known::line2x2::s(1, 2, f)))) < 1e-4);
        QVERIFY(std::fabs(s[3].y[j] + 0.5 * 180 / known::kPi) < 1e-3);
    }
    QVERIFY(n->note().contains(QStringLiteral("3.522")) && n->note().contains(QStringLiteral("28.65")));
    n->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(NETWORK_VIEW_Z);
}

/// Два отражения, 0,4 на 150 мм и -0,2 на 600 мм, в волноводе 60 мм; второй вход согласован.
static std::complex<double> twoFaults(int row, int col, double f)
{
    if (row != 1 || col != 1)
        return row == col ? 0.01 : 0.8;
    const double b = tmctdr::Line{0.06, 1, 1}.beta(f);
    return 0.4 * std::polar(1.0, -2 * b * 0.15) - 0.2 * std::polar(1.0, -2 * b * 0.6);
}

void TestTmcgrout::faultDistance()
{
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("fault.s")), 3e9, 2.5e7, 81, twoFaults));
    probe::writeText(m_dir.filePath(QStringLiteral("fault.t")), "#TMC_GROTS_Port 7 0.0015 0.06 3800000000 0\n#TMC_GROTS_Port 12 0.0015 0.03 3800000000 0\n"
                                                                " 0 0 7 0 0 12 0 0\n 1 1e-12 7 1 0.5 12 0 0.1\n");
    // В документе только S21: S11 берётся из файла.
    for (const char *line : {"fault.s S11 1 1 1 1 1\r\n", "fault.s S21 1 2 1 1 1\r\n"}) {
        const QString doc = m_dir.filePath(QStringLiteral("fault.soc"));
        probe::writeText(doc, QByteArray("#TMCGROUT\r\n") + line);
        MainWindow w;
        w.show();
        w.openDocument(doc);
        probe::action(w, "actionFault")->trigger();
        FaultWindow *f = w.findChildren<FaultWindow *>().last();
        QCOMPARE(f->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->value(), 60.0);
        QCOMPARE(f->findChild<QSpinBox *>(QStringLiteral("mode"))->value(), 1);
        QVERIFY(!f->note().contains(QRegularExpression(QStringLiteral("ВНИМАНИЕ|WARNING"))));
        QComboBox *curve = f->findChild<QComboBox *>(QStringLiteral("curve"));
        if (QByteArray(line).contains("S21"))
            curve->setCurrentIndex(1);      // S22 из файла тоже отражение, нужна только S11
        const QTableWidget *t = f->findChild<QTableWidget *>();
        QCOMPARE(t->rowCount(), 2);
        const double expected[2][2] = {{150, 0.4}, {600, 0.2}};
        for (int i = 0; i < 2; ++i) {
            const double z = t->item(i, 1)->text().toDouble(), g = t->item(i, 3)->text().toDouble();
            QVERIFY2(std::fabs(z - expected[i][0]) < 2 && std::fabs(g - expected[i][1]) < 0.01, qPrintable(QStringLiteral("%1 %2").arg(z).arg(g)));
            QVERIFY(std::fabs(t->item(i, 4)->text().toDouble() - (1 + g) / (1 - g)) < 0.01);
            QVERIFY(std::fabs(t->item(i, 5)->text().toDouble() + 20 * std::log10(g)) < 0.05);
        }
        // Пики подписаны расстоянием.
        const PlotSeries s = f->plot()->series()[0];
        QCOMPARE(s.tags.size(), size_t(2));
        QVERIFY(std::fabs(s.x[s.tags[1].first] - 600) < 2 && s.tags[1].second.startsWith(t->item(1, 1)->text()));
        QComboBox *scale = f->findChild<QComboBox *>(QStringLiteral("scale"));
        scale->setCurrentIndex(FAULT_VSWR);
        QVERIFY(std::fabs(f->plot()->series()[0].y[s.tags[0].first] - 1.4 / 0.6) < 0.05);
        scale->setCurrentIndex(FAULT_DECIBELS);
        QVERIFY(std::fabs(f->plot()->series()[0].y[s.tags[0].first] - 20 * std::log10(0.4)) < 0.3);
        QVERIFY(!f->grab().isNull());
        scale->setCurrentIndex(FAULT_MAGNITUDE);
        // Волна не распространяется — объяснение вместо графика.
        f->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->setValue(20);
        QVERIFY(f->plot()->series().isEmpty() && !f->note().isEmpty() && !f->grab().isNull());
    }
    AfxGetApp()->WriteProfileString("Settings", "FaultWidth", "0");
    // Настоящий расчёт ядра X: вставка eps = 2 от 150 до 250 мм, диафрагма на 400 мм, волна ТЕМ.
    const QString doc = m_dir.filePath(QStringLiteral("reflect_s.soc"));
    QVERIFY(QFile::copy(QStringLiteral(TMC_TEST_DATA "/reflect_s.s"), m_dir.filePath(QStringLiteral("reflect_s.s"))));
    probe::writeText(doc, "#TMCGROUT\r\nreflect_s.s S11 1 1 1 1 1\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionFault")->trigger();
    FaultWindow *f = w.findChildren<FaultWindow *>().last();
    QCOMPARE(f->findChild<QSpinBox *>(QStringLiteral("mode"))->value(), 0);
    // Файла .t рядом нет — окно предупреждает, пока линию не подтвердил пользователь.
    QVERIFY(f->note().contains(QRegularExpression(QStringLiteral("ВНИМАНИЕ|WARNING"))));
    f->findChild<QDoubleSpinBox *>(QStringLiteral("eps"))->setValue(1.1);
    f->findChild<QDoubleSpinBox *>(QStringLiteral("eps"))->setValue(1);
    QVERIFY(!f->note().contains(QRegularExpression(QStringLiteral("ВНИМАНИЕ|WARNING"))));
    const QTableWidget *t = f->findChild<QTableWidget *>();
    QString all;
    for (int i = 0; i < t->rowCount(); ++i)
        all += t->item(i, 1)->text() + QStringLiteral(" (") + t->item(i, 3)->text() + QStringLiteral(")  ");
    qInfo("%s", qPrintable(QStringLiteral("ядро X: ") + all));
    QVERIFY2(t->rowCount() >= 3, qPrintable(all));
    const double expected[3] = {150, 150 + 100 * std::sqrt(2.0), 300 + 100 * std::sqrt(2.0)};
    for (int i = 0; i < 3; ++i)
        QVERIFY2(std::fabs(t->item(i, 1)->text().toDouble() - expected[i]) < 6, qPrintable(all));
}

void TestTmcgrout::fileInLabel()
{
    const QString doc = m_dir.filePath(QStringLiteral("labels.soc"));
    QVERIFY(known::writeS2x2(m_dir.filePath(QStringLiteral("second.s")), 1e9, 5e7, 41, known::line2x2::s));
    probe::writeText(doc, "#TMCGROUT\r\nknown.s S11 1 1 1 1 1\r\nsecond.s S11 1 1 1 1 1\r\nsecond.s S21second 1 2 1 1 1\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    const TMC_GR_DOC &g = probe::activeView(w)->GetDocument()->grdoc;
    const auto names = [&g]() { return QStringList{tmcCurveName(g, 0), tmcCurveName(g, 1), tmcCurveName(g, 2)}; };
    QCOMPARE(names(), (QStringList{QStringLiteral("S11 [known]"), QStringLiteral("S11 [second]"), QStringLiteral("S21second")}));
    probe::action(w, "actionMatching")->trigger();
    const QComboBox *list = w.findChildren<MatchWindow *>().last()->findChild<QComboBox *>(QStringLiteral("curve"));
    QVERIFY(list && list->itemText(1).contains(QStringLiteral("[second]")));
    const QImage with = probe::activeView(w)->GetDocument() ? w.grab().toImage() : QImage();
    probe::action(w, "actionFileLabelNever")->trigger();
    QCOMPARE(names(), (QStringList{QStringLiteral("S11"), QStringLiteral("S11"), QStringLiteral("S21second")}));
    QCOMPARE(AfxGetApp()->GetProfileInt("Settings", "FileInLabel", 0), UINT(tmclabel::NEVER));
    QVERIFY(w.grab().toImage() != with);    // подпись на главном графике стала короче
    QTRY_VERIFY(!list->itemText(1).contains(QStringLiteral("[second]")));
    // Данные заданий: различающиеся N — сами, все — по выбору.
    const auto task = [this](const char *name, const char *n) {
        probe::writeText(m_dir.filePath(QStringLiteral("%1.tpl").arg(QLatin1String(name))),
                         QByteArray("#TMC_RT_H\r\n#STEP\r\n#PARM\r\n ANGLE_UNIT radian;\r\n FREQ_UNIT GHz;\r\n LONG_UNIT mm;\r\n TIME_UNIT ns;\r\n"
                                    " DELTA 0.5;\r\n TIME 0.; 5.0;\r\n X_MIN 0.0;\r\n X_MAX 60.0;\r\n Y_MIN 0.0;\r\n Y_MAX 30.0;\r\n FREQ 9.0;\r\n"
                                    "#END_PARM\r\n#TOPOLOGY\r\n BLOCK 1;\r\n  RECT_STAT_N ")
                             + n + "; 20.0; 30.0; 5.0; 20.0;\r\n END_B\r\n BLOCK 2;\r\n  RECT_STAT_B 0.2; 20.0; 30.0; 5.0; 20.0;\r\n END_B\r\n"
                                   " BLOCK 3;\r\n  INPUT_X 5.0; 20.0; 0.0; 5.0; 1.0; 0.0;\r\n END_B\r\n#END_TOPOLOGY\r\n#LINK_LIST\r\n T 1; 0.0; 0.0;\r\n"
                                   " T 2; 0.0; 0.0;\r\n T 3; 0.0; 0.0;\r\n#END_LINK\r\n#OUTPUT\r\n FILE " + name + ";\r\n SMATRIX " + name
                             + "; 9.0; 3.0; 5.0;\r\n#END_OUTPUT\r\n#END_STEP\r\n#EOF\r\n");
    };
    task("known", "100000000000000000.0");
    task("second", "300000000000000000.0");
    QTRY_COMPARE(names(), (QStringList{QStringLiteral("S11 {N=1e+17 m^-3}"), QStringLiteral("S11 {N=3e+17 m^-3}"),
                                       QStringLiteral("S21second {N=3e+17 m^-3}")}));
    probe::action(w, "actionTaskLabelAlways")->trigger();
    QCOMPARE(names()[1], QStringLiteral("S11 {second.tpl, N=3e+17 m^-3, B=0.2 T, DELTA=0.5 mm}"));
    if (const QByteArray shots = qgetenv("TMC_SHOTS"); !shots.isEmpty()) {
        w.resize(1200, 700);
        tmci18n::setSetting(tmci18n::Lang::Ru);
        QCoreApplication::processEvents();
        w.grab().save(QString::fromLocal8Bit(shots) + "/labels.png");
        tmci18n::setSetting(tmci18n::Lang::En);
    }
    probe::action(w, "actionTaskLabelNever")->trigger();
    QCOMPARE(names()[1], QStringLiteral("S11"));
    probe::action(w, "actionTaskLabelDiffer")->trigger();
    // Подпись самого документа не меняется.
    QCOMPARE(QByteArray(g.psGraph[1].szGrapPodp).trimmed(), QByteArray("S11"));
    probe::action(w, "actionFileLabelSeveral")->trigger();
}

void TestTmcgrout::mainGraphVector()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CScrollView *view = probe::activeView(w);
    MfcViewWidget *widget = w.findChild<MfcViewWidget *>();
    const VectorPicture picture = viewPicture(view, widget->viewport(), QSize(900, 640));
    const QString keep = qEnvironmentVariable("TMC_SHOTS");
    const QDir out(keep.isEmpty() ? m_dir.path() : keep);
    for (const char *name : {"main.svg", "main.pdf"})
        QVERIFY(writeVector(out.filePath(QLatin1String(name)), picture, "known"));
    QSvgRenderer svg(out.filePath("main.svg"));
    QVERIFY(svg.isValid());
    QImage img(picture.size.toSize(), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    svg.render(&p);
    p.end();
    // Подписи — чёрным по белому: тёмных точек мало, у правого края, где кончается подпись, — ни одной.
    int dark = 0, edge = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const bool on = img.pixelColor(x, y).lightness() < 128;
            dark += on;
            edge += on && x >= img.width() - 2;
        }
    QCOMPARE(edge, 0);
    QVERIFY2(dark > 1000 && dark < img.width() * img.height() / 20, qPrintable(QString::number(dark)));
    if (!keep.isEmpty())
        img.save(out.filePath("main_svg.png"));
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

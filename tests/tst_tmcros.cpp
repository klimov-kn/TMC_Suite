// Окно TMCROS: прежние графики не изменились, знак фазы и разворот дают известный ответ.
/// @file tst_tmcros.cpp
/// @brief Проверки окна TMCROS на рассчитанном отрезке волновода и на сигналах с известной фазой.
///
/// Часть проверок (`tests`).
#include "viewerprobe.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>

#include "curvewindow.h"
#include "knowndevices.h"
#include "phasetools.h"
#include "spectrogramwindow.h"
#include "spectrumwindow.h"
#include "i18n/tmci18n.h"

/// @brief Проверки окна TMCROS.
class TestTmcros : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Копирует рассчитанный сигнал во временную папку и создаёт документ с тремя кривыми.
    void initTestCase();
    /// @brief Все величины оси Y совпадают с версией 5.1.0.
    void legacyGraphsUnchanged();
    /// @brief График вместе с подписями кривых подгоняется под окно и под лист.
    void fitsWindow();
    /// @brief Окно «Параметры окна»: графики, картинка и данные активного документа.
    void viewportPanel();
    /// @brief Фаза TMCROS равна минус фазе сигнала: у прошедшей волны +beta*L (обратный знак к TMCGROUT).
    void phaseSignIsOppositeToSmatrix();
    /// @brief Флажок разворота: у сигнала со сдвигом частоты фаза уходит по прямой, скачков нет, конец прежний.
    void unwrapFollowsDrift();
    /// @brief Флажок не меняет остальные величины оси Y и начало кривой до первого перехода через ноль.
    void unwrapTouchesOnlyPhase();
    /// @brief Окно разности: сигнал, запаздывающий на 50°, даёт +50°; разные частоты — отказ с замечанием.
    void phaseDifferenceWindow();
    /// @brief Ядро дописывает `.t`: сигнал, развёрнутая фаза и окно разности достраиваются сами.
    void followsCalculation();
    /// @brief Маркеры на графике: мышь, клавиши, таблица, прежнее поведение без маркеров.
    void markers();
    /// @brief Dt между гребнями синусоиды равно периоду, 1/Dt — частоте, в любых единицах оси X.
    void markersGivePeriod();
    /// @brief Спектр сигнала известной частоты; участок по маркерам; настройки запоминаются.
    void spectrumOfKnownSignal();
    /// @brief Отношение спектров в рассчитанной согласованной линии: выход ко входу 1, отражение 0.
    void spectrumRatioIsTransmission();
    /// @brief Окно спектра достраивается по мере записи `.t`.
    void spectrumFollowsCalculation();
    /// @brief Затухающее колебание после импульса: спектрограмма и резонанс с известными f и Q (ROADMAP 6.2).
    void ringingResonance();

private:
    /// @brief Записывает файл `.t`: вход 1 — сигнал Up, вход 2 — сигнал Uo.
    /// @param[in] name  имя файла во временной папке
    /// @param[in] freq  частота в заголовке, Гц
    /// @param[in] real  частота самих сигналов, Гц
    /// @param[in] psi1  фаза сигнала первого порта, градусы
    /// @param[in] psi2  фаза сигнала второго порта, градусы
    void writeSignals(const char *name, double freq, double real, double psi1, double psi2);
    /// Временная папка: данные, документ.
    QTemporaryDir m_dir;
    /// Документ с тремя кривыми.
    QString m_doc;
};

void TestTmcros::initTestCase()
{
    QVERIFY(m_dir.isValid());
    probe::copyData(m_dir, "line.t");
    m_doc = m_dir.filePath(QStringLiteral("line.tos"));
    probe::writeText(m_doc,
                     "#TMCGROTS\r\n"
                     "line.t In1 1 1 1 1 1\r\n"
                     "line.t Out1 1 1 1 2 1\r\n"
                     "line.t Out2 1 2 1 2 1\r\n");
}

void TestTmcros::viewportPanel()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    probe::setYType(probe::activeView(w), TMC_GROTS_TYPE_FULL);
    const QString wrong = probe::checkViewport(w, {{"actionSpectrum", "spectrumWindow"}, {"actionSpectrogram", "spectrogramWindow"},
                                                  {"actionResonances", "resonanceWindow"}, {"actionPhaseDifference", "phaseDifference"}},
                                               "IDC_GREDIT_SFILENAME2", m_dir.filePath(QStringLiteral("line.png")));
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcros::fitsWindow()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    const QString wrong = probe::checkAutoFit(w);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcros::legacyGraphsUnchanged()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    QCOMPARE(v->tmcgrwin.nGraph, 3);
    QVERIFY(v->tmcgrwin.psGraph[0].nPoint > 1000);
    QString all;
    for (int y : {TMC_GROTS_TYPE_FULL, TMC_GROTS_TYPE_AMPL, TMC_GROTS_TYPE_PHAS_R, TMC_GROTS_TYPE_PHAS_G,
                  TMC_GROTS_TYPE_WSVR, TMC_GROTS_TYPE_LDB}) {
        probe::setYType(v, y);
        all += probe::dump(v, 23);
    }
    const QString diff = probe::compareWithReference("tmcros_5.1.0.txt", all);
    QVERIFY2(diff.isEmpty(), qPrintable(diff));
}

void TestTmcros::phaseSignIsOppositeToSmatrix()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    const double k = 2 * known::kPi * 3.6e9 / known::kC, kx = known::kPi / 0.06;
    const double bl = std::sqrt(k * k - kx * kx) * 0.198 * 180 / known::kPi;
    QString seen;
    bool found = false;
    for (int i = 0; i < 3; ++i) {
        const TMC_GR_VIEW &g = v->tmcgrwin.psGraph[i];
        const double last = g.pPoint[g.nPoint - 1].y;
        seen += QString::number(last) + QLatin1Char(' ');
        found = found || std::fabs(std::remainder(last - bl, 360.0)) < 1.0;
    }
    QVERIFY2(found, qPrintable(QStringLiteral("ожидается %1 (по модулю 360), есть: %2").arg(bl).arg(seen)));
}

void TestTmcros::ringingResonance()
{
    // Импульс на 1 нс, затем «звон» 3 ГГц с Q = 40: амплитуда спадает как exp(-pi*f*t/Q).
    QByteArray t = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000 \r\n#TMC_GROTS_Freq 3e9\r\n#TMC_GROTS_InpNum -2\r\n";
    for (int j = 0; j < 3000; ++j) {
        const double time = j * 5e-12;
        const double pulse = std::exp(-std::pow((time - 1e-9) / 0.1e-9, 2));
        const double tr = time - 1.5e-9;
        const double ring = tr > 0 ? 0.8 * std::exp(-known::kPi * 3e9 * tr / 40) * std::sin(2 * known::kPi * 3e9 * tr) : 0.0;
        t += " " + QByteArray::number(j) + " " + QByteArray::number(time, 'g', 9) + " 7 " + QByteArray::number(pulse + ring, 'g', 9)
             + " 0 12 " + QByteArray::number(ring, 'g', 9) + " 0\r\n";
    }
    probe::writeText(m_dir.filePath(QStringLiteral("ring.t")), t);
    const QString doc = m_dir.filePath(QStringLiteral("ring.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nring.t A 1 1 0 1 0\r\nring.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);

    probe::action(w, "actionResonances")->trigger();
    ResonanceWindow *r = w.findChild<ResonanceWindow *>();
    QVERIFY(r);
    QTableWidget *table = r->findChild<QTableWidget *>();
    // Начало по умолчанию — максимум сигнала (импульс), участок начинается со «звона» не сразу: начало задаём.
    r->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(2.0);
    QVERIFY2(!r->found().empty(), qPrintable(r->note()));
    QVERIFY2(std::fabs(r->found()[0].freq - 3e9) < 5e6, qPrintable(tableAsText(table)));
    QVERIFY2(std::fabs(r->found()[0].q / 40 - 1) < 0.05, qPrintable(tableAsText(table)));
    QVERIFY(table->rowCount() >= 1);
    QVERIFY(std::fabs(table->item(0, 2)->text().toDouble() / 40 - 1) < 0.05);
    QCOMPARE(r->plot()->series().size(), 2);
    // Без начала: участок от максимума — от импульса; резонанс всё равно на 3 ГГц.
    r->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(0);
    QVERIFY(!r->found().empty());
    // Второй сигнал — чистый «звон» с 1,5 нс.
    r->findChild<QComboBox *>(QStringLiteral("curve"))->setCurrentIndex(1);
    QVERIFY2(std::fabs(r->found()[0].q / 40 - 1) < 0.05, qPrintable(tableAsText(table)));
    r->findChild<QDoubleSpinBox *>(QStringLiteral("floor"))->setValue(-30);
    delete r;
    probe::action(w, "actionResonances")->trigger();
    r = w.findChild<ResonanceWindow *>();
    QCOMPARE(r->findChild<QDoubleSpinBox *>(QStringLiteral("floor"))->value(), -30.0);
    r->findChild<QDoubleSpinBox *>(QStringLiteral("floor"))->setValue(-40);
    delete r;

    probe::action(w, "actionSpectrogram")->trigger();
    SpectrogramWindow *s = w.findChild<SpectrogramWindow *>();
    QVERIFY(s);
    const tmcspec::Spectrogram &g = s->picture()->data();
    QVERIFY(g.frames > 10);
    QCOMPARE(g.bins, 256);
    // В кадре после импульса наибольшая составляющая — на 3 ГГц, и она гаснет от кадра к кадру.
    const auto peakBin = [&g](int i) {
        int best = 1;
        for (int k = 1; k < g.bins; ++k)
            best = g.at(i, k) > g.at(i, best) ? k : best;
        return best;
    };
    const int late = g.frames * 3 / 4, mid = g.frames / 2;
    QVERIFY2(std::fabs(peakBin(mid) * g.df - 3e9) < 2 * g.df + 0.1e9, qPrintable(s->note()));
    QVERIFY(g.at(late, peakBin(late)) < g.at(mid, peakBin(mid)));
    QVERIFY(std::isfinite(s->picture()->top()));
    QVERIFY(!s->picture()->dataAsText().isEmpty());
    QVERIFY(!s->picture()->grab().isNull());
    s->findChild<QDoubleSpinBox *>(QStringLiteral("frame"))->setValue(1.0);
    QCOMPARE(s->picture()->data().window, 1e-9);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("overlap"))->setValue(50);
    QVERIFY(std::fabs(s->picture()->data().hop - 0.5e-9) < 1e-15);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(100);
    QCOMPARE(s->picture()->data().frames, 0);
    QVERIFY(!s->note().isEmpty());
    delete s;
    probe::action(w, "actionSpectrogram")->trigger();
    s = w.findChild<SpectrogramWindow *>();
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("overlap"))->value(), 50.0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("overlap"))->setValue(75);
}

void TestTmcros::writeSignals(const char *name, double freq, double real, double psi1, double psi2)
{
    QByteArray t = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000 \r\n#TMC_GROTS_Freq " + QByteArray::number(freq, 'g', 10)
                   + "\r\n#TMC_GROTS_InpNum -2\r\n";
    for (int j = 0; j < 3000; ++j) {
        const double time = j * 5e-12;
        const auto u = [&](double psi) {
            return QByteArray::number(std::sin(2 * known::kPi * real * time + psi * known::kPi / 180), 'g', 9);
        };
        t += " " + QByteArray::number(j) + " " + QByteArray::number(time, 'g', 9)
             + " 7 " + u(psi1) + " 0 12 " + u(psi2) + " 0\r\n";
    }
    probe::writeText(m_dir.filePath(QString::fromLatin1(name)), t);
}

void TestTmcros::unwrapFollowsDrift()
{
    // Сигнал на 200 МГц выше частоты заголовка: за 15 нс фаза уходит на три оборота.
    writeSignals("drift.t", 3e9, 3.2e9, 10, -100);
    const QString doc = m_dir.filePath(QStringLiteral("drift.tos"));
    probe::writeText(doc, "#TMCGROTS\r\ndrift.t A 1 1 0 1 0\r\ndrift.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    QVERIFY(v);
    for (const int y : {TMC_GROTS_TYPE_PHAS_G, TMC_GROTS_TYPE_PHAS_R}) {
        const double turn = y == TMC_GROTS_TYPE_PHAS_G ? 360.0 : 2 * known::kPi;
        probe::action(w, "actionPhaseUnwrap")->setChecked(false);
        probe::setYType(v, y);
        const double lastBefore = v->tmcgrwin.psGraph[0].pPoint[2999].y;
        QVERIFY(v->tmcgrwin.sGrWin.Ymax <= turn);
        probe::action(w, "actionPhaseUnwrap")->setChecked(true);
        for (int i = 0; i < 2; ++i) {
            const TMC_POINT *p = v->tmcgrwin.psGraph[i].pPoint;
            for (int j = 501; j < 3000; ++j)
                QVERIFY2(std::fabs(p[j].y - p[j - 1].y) < 0.1 * turn, qPrintable(QStringLiteral("скачок в точке %1").arg(j)));
            // Фаза держится между переходами через ноль, поэтому допуск — один такой шаг (0,07 оборота).
            const double drift = p[2999].y - p[500].y;
            QVERIFY2(std::fabs(drift + turn * 2e8 * 2499 * 5e-12) < 0.1 * turn, qPrintable(QString::number(drift / turn)));
        }
        QVERIFY(std::fabs(v->tmcgrwin.psGraph[0].pPoint[2999].y - lastBefore) < 1e-9 * turn);
        QVERIFY(v->tmcgrwin.sGrWin.Ymax > 2 * turn);
    }
    probe::action(w, "actionPhaseUnwrap")->setChecked(false);
}

void TestTmcros::unwrapTouchesOnlyPhase()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    CTMCGROUTView *v = probe::activeView(w);
    QString text[2];
    for (int on = 0; on < 2; ++on) {
        probe::action(w, "actionPhaseUnwrap")->setChecked(on == 1);
        for (int y : {TMC_GROTS_TYPE_FULL, TMC_GROTS_TYPE_AMPL, TMC_GROTS_TYPE_WSVR, TMC_GROTS_TYPE_LDB}) {
            probe::setYType(v, y);
            text[on] += probe::dump(v, 23);
        }
    }
    QCOMPARE(text[1], text[0]);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    for (int i = 0; i < 3; ++i)
        QCOMPARE(double(v->tmcgrwin.psGraph[i].pPoint[0].y), 0.0);
    probe::action(w, "actionPhaseUnwrap")->setChecked(false);
}

void TestTmcros::phaseDifferenceWindow()
{
    writeSignals("same.t", 3e9, 3e9, 30, -20);
    writeSignals("other.t", 4e9, 4e9, 30, 30);
    const QString doc = m_dir.filePath(QStringLiteral("diff.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nsame.t A 1 1 0 1 0\r\nsame.t B 1 2 0 1 0\r\nother.t C 1 1 0 1 0\r\n"
                          "{[same.t]} E 1 1 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionPhaseDifference")->trigger();
    PhaseDifferenceWindow *d = w.findChild<PhaseDifferenceWindow *>();
    QVERIFY(d);
    QComboBox *a = d->findChild<QComboBox *>(QStringLiteral("curveA"));
    QComboBox *b = d->findChild<QComboBox *>(QStringLiteral("curveB"));
    QVERIFY2(a->count() == 4, probe::activeView(w)->GetDocument()->grdoc.psGraph[3].szGrapPodp);
    // B (фаза -20°) запаздывает относительно A (30°) на 50°.
    a->setCurrentIndex(1);
    b->setCurrentIndex(0);
    const std::vector<double> y = d->plot()->series()[0].y;
    QVERIFY(std::isnan(y[0]));
    for (size_t j = 500; j < y.size(); ++j)
        QVERIFY2(std::fabs(y[j] - 50) < 0.5, qPrintable(QString::number(y[j])));
    // Кривая-выражение из одного сигнала имеет ту же фазу, что и сам сигнал.
    a->setCurrentIndex(3);
    for (size_t j = 500; j < y.size(); ++j)
        QVERIFY(std::fabs(d->plot()->series()[0].y[j]) < 1e-3);
    a->setCurrentIndex(2);
    QVERIFY(d->plot()->series().isEmpty());
    QVERIFY(!d->note().isEmpty());
    QVERIFY(!d->grab().isNull());
}

void TestTmcros::followsCalculation()
{
    writeSignals("full.t", 3e9, 3e9, 0, 0);
    QFile ready(m_dir.filePath(QStringLiteral("full.t")));
    QVERIFY(ready.open(QIODevice::ReadOnly));
    const QList<QByteArray> lines = ready.readAll().split('\n');
    const QString data = m_dir.filePath(QStringLiteral("live.t")), doc = m_dir.filePath(QStringLiteral("live.tos"));
    probe::writeText(data, lines.mid(0, 3 + 500).join('\n') + '\n');
    probe::writeText(doc, "#TMCGROTS\r\nlive.t A 1 1 0 1 0\r\nlive.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    probe::action(w, "actionPhaseUnwrap")->setChecked(true);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    probe::action(w, "actionPhaseDifference")->trigger();
    PhaseDifferenceWindow *d = w.findChild<PhaseDifferenceWindow *>();
    QCOMPARE(v->tmcgrwin.psGraph[0].nPoint, 500);

    // Файл остаётся открытым на запись, как у ядра: каждая порция сбрасывается на диск.
    QFile kernel(data);
    QVERIFY(kernel.open(QIODevice::Append));
    for (int part = 1; part <= 3; ++part) {
        // Последняя строка порции не дописана — она должна быть пропущена, а не испортить график.
        kernel.write(lines.mid(3 + 500 * part, 500).join('\n') + "\n 99999 1e-8 7 0.1");
        kernel.flush();
        QTRY_COMPARE_WITH_TIMEOUT(v->tmcgrwin.psGraph[0].nPoint, 500 * (part + 1), 4000);
        kernel.write("\n");
        kernel.flush();
        QTRY_COMPARE_WITH_TIMEOUT(d->plot()->series()[0].y.size(), size_t(500 * (part + 1)), 4000);
        for (int j = 400; j < v->tmcgrwin.psGraph[0].nPoint; ++j)
            QVERIFY(std::fabs(v->tmcgrwin.psGraph[0].pPoint[j].y - v->tmcgrwin.psGraph[0].pPoint[400].y) < 0.5);
    }
    probe::action(w, "actionPhaseUnwrap")->setChecked(false);
}

void TestTmcros::markers()
{
    MainWindow w;
    w.show();
    w.openDocument(m_doc);
    const QString wrong = probe::checkMarkers(w, 2);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
}

void TestTmcros::markersGivePeriod()
{
    writeSignals("period.t", 3e9, 3e9, 0, 0);
    const QString doc = m_dir.filePath(QStringLiteral("period.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nperiod.t A 1 1 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    CTMCGROUTView *v = probe::activeView(w);
    GraphMarkers *m = probe::activeHost(w)->findChild<GraphMarkers *>();
    QSignalSpy status(m, &GraphMarkers::reported);
    const double period = 1 / 3e9;
    m->add(0, 4.25 * period);
    m->add(0, 14.25 * period);
    for (const auto &[type, unit] : {std::pair(TMC_GROTS_TYPE_ns, 1e9), std::pair(TMC_GROTS_TYPE_ps, 1e12), std::pair(TMC_GROTS_TYPE_nT, 1 / 5e-12)}) {
        v->tmcgrwin.nXType = v->GetDocument()->grdoc.nXType = type;
        probe::setYType(v, TMC_GROTS_TYPE_FULL);
        const QList<MarkerReading> r = m->readings(m->graph());
        QVERIFY(r[0].valid && r[1].valid && r[0].y > 0.999 && r[1].y > 0.999);
        QVERIFY2(std::fabs((r[1].x - r[0].x) / unit - 10 * period) <= 5.1e-12, qPrintable(QString::number(r[1].x - r[0].x)));
        QVERIFY(std::fabs(r[1].param - r[0].param - 10 * period) <= 5.1e-12);
    }
    QVERIFY2(status.last()[0].toString().contains(QStringLiteral("1/Δt = 0.29985")), qPrintable(status.last()[0].toString()));
    // Маркер раньше первого: промежуток отрицателен, частота — нет.
    m->add(0, 2.25 * period);
    QVERIFY2(status.last()[0].toString().contains(QStringLiteral("1/Δt = 1.5")), qPrintable(status.last()[0].toString()));
    m->remove(2);
    // Другая величина оси Y: маркер остаётся в том же времени и показывает её значение.
    const double at = m->readings(m->graph())[1].param;
    QSignalSpy changed(m, &GraphMarkers::changed);
    probe::setYType(v, TMC_GROTS_TYPE_PHAS_G);
    QTRY_VERIFY(!changed.isEmpty());
    const MarkerReading r = m->readings(m->graph())[1];
    QCOMPARE(r.param, at);
    QCOMPARE(m->graph().yName, QString("Phase in gradus"));
    // Скрытая кривая: маркер ждёт её и возвращается.
    v->GetDocument()->grdoc.psGraph[0].OutFlag = FALSE;
    QVERIFY(!m->readings(m->graph())[0].valid);
    QVERIFY(!probe::activeHost(w)->grab().isNull());
    v->GetDocument()->grdoc.psGraph[0].OutFlag = TRUE;
    QVERIFY(m->readings(m->graph())[0].valid);
}

void TestTmcros::spectrumOfKnownSignal()
{
    writeSignals("tone.t", 3e9, 3.2e9, 10, -100);
    const QString doc = m_dir.filePath(QStringLiteral("tone.tos"));
    probe::writeText(doc, "#TMCGROTS\r\ntone.t A 1 1 0 1 0\r\ntone.t B 1 2 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionSpectrum")->trigger();
    SpectrumWindow *s = w.findChild<SpectrumWindow *>();
    QVERIFY(s);
    QTableWidget *table = s->findChild<QTableWidget *>();
    QCOMPARE(table->rowCount(), 2);
    for (int i = 0; i < 2; ++i) {
        QVERIFY2(std::fabs(table->item(i, 1)->text().toDouble() - 3.2) < 0.005, qPrintable(tableAsText(table)));
        QVERIFY2(std::fabs(table->item(i, 2)->text().toDouble() - 1) < 0.02, qPrintable(tableAsText(table)));
        // 3000 отсчётов по 5 пс: линия 0,8845/T на уровне -3 дБ.
        QVERIFY2(std::fabs(table->item(i, 6)->text().toDouble() - 0.8845e-6 / 15e-9) < 1, qPrintable(tableAsText(table)));
    }
    const PlotSeries &a = s->plot()->series()[0];
    QVERIFY(a.x.back() > 3.2 && a.x.back() < 6);
    QVERIFY(*std::min_element(a.y.begin(), a.y.end()) >= -101);

    // Участок по маркерам: без них — подсказка, с ними — поля времени.
    QPushButton *between = s->findChild<QPushButton *>(QStringLiteral("betweenMarkers"));
    between->click();
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->value(), 0.0);
    GraphMarkers *m = probe::activeHost(w)->findChild<GraphMarkers *>();
    m->add(0, 9e-9);
    m->add(0, 4e-9);
    between->click();
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->value(), 4.0);
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->value(), 9.0);
    QVERIFY2(std::fabs(table->item(0, 6)->text().toDouble() - 0.8845e-6 / 5e-9) < 2, qPrintable(tableAsText(table)));
    s->findChild<QDoubleSpinBox *>(QStringLiteral("limit"))->setValue(2);
    QCOMPARE(s->plot()->series()[0].x.back(), 2.0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("limit"))->setValue(500);
    QVERIFY(std::isnan(s->plot()->series()[0].y.back()));   // выше половины частоты отсчётов спектра нет
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(100);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("to"))->setValue(200);
    QVERIFY(s->plot()->series().isEmpty());
    QVERIFY(!s->note().isEmpty());

    // Уровень и вид возвращаются в следующем окне.
    s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-6);
    s->findChild<QComboBox *>(QStringLiteral("taper"))->setCurrentIndex(1);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_RATIO);
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->value(), -40.0);
    delete s;
    probe::action(w, "actionSpectrum")->trigger();
    s = w.findChild<SpectrumWindow *>();
    QCOMPARE(s->findChild<QComboBox *>(QStringLiteral("view"))->currentIndex(), int(SPECTRUM_VIEW_RATIO));
    QCOMPARE(s->findChild<QComboBox *>(QStringLiteral("taper"))->currentIndex(), 1);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_DB);
    QCOMPARE(s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->value(), -6.0);
    s->findChild<QComboBox *>(QStringLiteral("taper"))->setCurrentIndex(0);
    s->findChild<QDoubleSpinBox *>(QStringLiteral("level"))->setValue(-3);
}

void TestTmcros::spectrumRatioIsTransmission()
{
    const QString doc = m_dir.filePath(QStringLiteral("ports.tos"));
    probe::writeText(doc, "#TMCGROTS\r\nline.t In 1 1 0 1 0\r\nline.t Back 1 1 1 1 0\r\nline.t Through 1 2 1 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    probe::action(w, "actionSpectrum")->trigger();
    SpectrumWindow *s = w.findChild<SpectrumWindow *>();
    // Установившаяся часть: переходный процесс в начале расчёта в S не входит.
    const TMC_GR_DOC1 &g = probe::activeView(w)->GetDocument()->grdoc.psGraph[0];
    s->findChild<QDoubleSpinBox *>(QStringLiteral("from"))->setValue(g.pFreq[g.nPoint - 1] * 1e9 - 25 / 3.6);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_RATIO);
    QTableWidget *table = s->findChild<QTableWidget *>();
    QCOMPARE(table->rowCount(), 2);
    QVERIFY2(std::fabs(table->item(0, 1)->text().toDouble() - 3.6) < 0.01, qPrintable(tableAsText(table)));
    QVERIFY2(std::fabs(table->item(1, 2)->text().toDouble() - 1) < 0.01, qPrintable(tableAsText(table)));
    QVERIFY2(table->item(0, 2)->text().toDouble() < 0.02, qPrintable(tableAsText(table)));
    // Вне линии спектра входа отношение не показано.
    const PlotSeries &r = s->plot()->series()[1];
    QVERIFY(std::isnan(r.y.front()) || r.x.front() > 0);
    QVERIFY(std::any_of(r.y.begin(), r.y.end(), [](double v) { return std::fabs(v) < 0.1; }));
    s->findChild<QComboBox *>(QStringLiteral("reference"))->setCurrentIndex(1);
    QVERIFY(s->plot()->series()[0].name.startsWith(QStringLiteral("In / ")));
    // Данные обновились: делитель остаётся выбранным, масштаб — прежним.
    const QPointF at(s->plot()->rect().center());
    QWheelEvent wheel(at, at, QPoint(), QPoint(0, 240), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(s->plot(), &wheel);
    const QRectF zoomed = s->plot()->range();
    probe::activeView(w)->GetDocument()->grdoc.psGraph[2].OutFlag = FALSE;
    QTRY_COMPARE_WITH_TIMEOUT(s->plot()->series().size(), 1, 6000);
    QCOMPARE(s->plot()->series()[0].name, QStringLiteral("In / Back"));
    QCOMPARE(s->plot()->range(), zoomed);
    // Порог отношения и уровень полосы — разные числа в одном поле.
    auto *level = s->findChild<QDoubleSpinBox *>(QStringLiteral("level"));
    level->setValue(-30);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_DB);
    QCOMPARE(level->value(), -3.0);
    level->setValue(-6);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_RATIO);
    QCOMPARE(level->value(), -30.0);
    s->findChild<QComboBox *>(QStringLiteral("view"))->setCurrentIndex(SPECTRUM_VIEW_DB);
    QCOMPARE(level->value(), -6.0);
    level->setValue(-3);
    // Неровный шаг отсчётов назван в пояснении.
    const QString interpolated = tmci18n::tr("интерполяцией", "interpolated");
    QVERIFY(!s->note().contains(interpolated));
    delete s;
    const TMC_GR_DOC1 &a = probe::activeView(w)->GetDocument()->grdoc.psGraph[0];
    a.pFreq[a.nPoint - 2] = a.pFreq[a.nPoint - 2] * 0.6 + a.pFreq[a.nPoint - 1] * 0.4;
    probe::action(w, "actionSpectrum")->trigger();
    QVERIFY(w.findChild<SpectrumWindow *>()->note().contains(interpolated));
}

void TestTmcros::spectrumFollowsCalculation()
{
    writeSignals("grow_full.t", 3e9, 3e9, 0, 0);
    QFile ready(m_dir.filePath(QStringLiteral("grow_full.t")));
    QVERIFY(ready.open(QIODevice::ReadOnly));
    const QList<QByteArray> lines = ready.readAll().split('\n');
    const QString data = m_dir.filePath(QStringLiteral("grow.t")), doc = m_dir.filePath(QStringLiteral("grow.tos"));
    probe::writeText(data, lines.mid(0, 3 + 600).join('\n') + '\n');
    probe::writeText(doc, "#TMCGROTS\r\ngrow.t A 1 1 0 1 0\r\n");
    MainWindow w;
    w.show();
    w.openDocument(doc);
    GraphMarkers *m = probe::activeHost(w)->findChild<GraphMarkers *>();
    m->add(0, 2e-9);
    const double value = m->readings(m->graph())[0].y;
    probe::action(w, "actionSpectrum")->trigger();
    QTableWidget *table = w.findChild<SpectrumWindow *>()->findChild<QTableWidget *>();
    const double wide = table->item(0, 6)->text().toDouble();
    QFile kernel(data);
    QVERIFY(kernel.open(QIODevice::Append));
    kernel.write(lines.mid(3 + 600, 1800).join('\n') + '\n');
    kernel.flush();
    QTRY_VERIFY_WITH_TIMEOUT(std::fabs(table->item(0, 6)->text().toDouble() - wide / 4) < 0.05 * wide, 6000);
    QCOMPARE(m->readings(m->graph())[0].y, value);   // маркер остался на своём времени
}

/// @brief Точка входа: настройки — во временной папке, окна — вне экрана.
/// @param[in] argc  число аргументов
/// @param[in] argv  аргументы Qt Test
/// @return Число непройденных проверок.
int main(int argc, char *argv[])
{
    QTemporaryDir settings;
    probe::setup(settings.path(), "TMCROS");
    QApplication app(argc, argv);
    theme::apply();   // шрифты программы: без них текст рисуется квадратиками
    TestTmcros t;
    return QTest::qExec(&t, argc, argv);
}

#include "tst_tmcros.moc"

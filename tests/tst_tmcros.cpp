// Окно TMCROS: прежние графики не изменились, знак фазы и разворот дают известный ответ.
/// @file tst_tmcros.cpp
/// @brief Проверки окна TMCROS на рассчитанном отрезке волновода и на сигналах с известной фазой.
///
/// Часть проверок (`tests`).
#include "viewerprobe.h"

#include <QCheckBox>
#include <QComboBox>

#include "curvewindow.h"
#include "knowndevices.h"
#include "phasetools.h"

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

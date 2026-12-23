/// @file tst_slab.cpp
/// @brief Эталон «слоистый слой» (ROADMAP 5.2): простые случаи по формулам и сверка с ядрами H и X.
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include "slabtools.h"
#include "TmcPowerBalance.h"

#include "../src/tpl_designer/src/core/expr.h"
#include "../src/tpl_designer/src/core/physics.h"
#include "../src/tpl_designer/src/core/plasmaprofile.h"

using namespace tmcslab;

namespace {

/// Что сравнивается с ядром: тракт и блоки слоя.
struct Case {
    QString name;
    bool x = false;       ///< ядро X
    bool tem = false;     ///< волна ТЕМ между стенками MAGNETIC (только X)
    QStringList blocks;   ///< блоки слоя без геометрии: «RECT_STAT_N 1e18»
    Layer layer;          ///< тот же слой для эталона
    QVector<double> freqs;
    double tol = 0.004;   ///< допуск по |S|, без поля B — и по комплексной S
    QVector<Layer> layers; ///< неоднородный слой по частям; пусто — один \ref layer
};

constexpr double kLen = 160, kWidth = 40, kFrom = 70, kThick = 12, kStep = 0.5;

/// Задание: слой kThick поперёк тракта kWidth, по шагу задания на частоту.
QByteArray task(const Case &c)
{
    const QString wall = c.tem ? QStringLiteral("MAGNETIC") : QStringLiteral("METAL");
    const QString port = c.tem ? QStringLiteral("MAGNETIC") : QString();
    // У стенки MAGNETIC лист ложится между двумя рядами узлов — блок заходит в тракт на полшага.
    const double lo = 2, hi = lo + kWidth;
    QString t = QStringLiteral("#TMC_RT_H\r\n");
    for (double f : c.freqs) {
        t += QStringLiteral("#STEP\r\n#PARM\r\n ANGLE_UNIT radian;\r\n FREQ_UNIT GHz;\r\n LONG_UNIT mm;\r\n TIME_UNIT ns;\r\n"
                            " DELTA %1;\r\n TIME 0.; 24;\r\n X_MIN 0.0;\r\n X_MAX %2;\r\n Y_MIN 0.0;\r\n Y_MAX %3;\r\n FREQ %4;\r\n"
                            "#END_PARM\r\n#TOPOLOGY\r\n").arg(kStep).arg(kLen).arg(hi + 2).arg(f);
        QStringList b;
        b << QStringLiteral("RECT_STAT %1; 0; %2; %3; %4;").arg(wall).arg(kLen).arg(lo - kStep).arg(lo)
          << QStringLiteral("RECT_STAT %1; 0; %2; %3; %4;").arg(wall).arg(kLen).arg(hi).arg(hi + kStep);
        // Слой шире тракта на шаг: половинный вес узлов приходится на стенку, а не на волну.
        for (const QString &s : c.blocks)
            b << QStringLiteral("%1; %2; %3; %4; %5;").arg(s).arg(kFrom).arg(kFrom + kThick).arg(lo - 2 * kStep).arg(hi + 2 * kStep);
        b << QStringLiteral("INPUT_X %1; %2; %3; 0; 24; 1-exp(-(t/2)^2); 0;").arg(port).arg(lo).arg(hi)
          << QStringLiteral("INPUT_X %1; %2; %3; 900; 999; 0; 0;").arg(port).arg(lo).arg(hi);
        for (int i = 0; i < b.size(); ++i)
            t += QStringLiteral(" BLOCK %1;\r\n  %2\r\n END_B\r\n").arg(i + 1).arg(b[i]);
        t += QStringLiteral("#END_TOPOLOGY\r\n#LINK_LIST\r\n");
        for (int i = 0; i < b.size(); ++i)
            t += QStringLiteral(" T %1; %2; 0.0;\r\n").arg(i + 1).arg(i + 1 == b.size() ? kLen : 0.0);
        t += QStringLiteral("#END_LINK\r\n#OUTPUT\r\n FILE slab;\r\n SMATRIX slab; %1; 16; 23;\r\n#END_OUTPUT\r\n#END_STEP\r\n").arg(f);
    }
    return (t + QStringLiteral("#EOF\r\n")).toLatin1();
}

} // namespace

class TstSlab : public QObject
{
    Q_OBJECT

private slots:
    /// Прогоны ядер идут одновременно: каждый — один поток и своя папка.
    void initTestCase()
    {
        for (int i = 0; i < cases().size(); ++i) {
            const Case c = cases()[i];
            const QString kernel = QStandardPaths::findExecutable(c.x ? "planarrt_x" : "planarrt_h", {QStringLiteral(TMC_KERNEL_DIR)});
            if (kernel.isEmpty()) {
                m_runs.clear();
                return;
            }
            QVERIFY(QDir(m_dir.path()).mkdir(QString::number(i)));
            QFile f(m_dir.filePath(QStringLiteral("%1/slab.tpl").arg(i)));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(task(c));
            f.close();
            m_runs.push_back(std::make_unique<QProcess>());
            m_runs.back()->setWorkingDirectory(m_dir.filePath(QString::number(i)));
            m_runs.back()->start(kernel, {f.fileName(), "/Arb"});
        }
    }

    void emptyLine()
    {
        Slab s;
        s.width = 40;
        s.before = 30;
        s.after = 50;
        const Response r = slabResponse(s, 8);
        const double b = std::sqrt(std::pow(tpl::kTwoPi * 8 / kC, 2) - std::pow(tpl::kTwoPi / 80, 2));
        QVERIFY(std::abs(r.s11) < 1e-15);
        QVERIFY(std::abs(r.s21 - std::exp(Complex(0, -b * 80))) < 1e-12);
        QVERIFY(std::isnan(slabResponse(s, 3.7).s11.real())); // ниже отсечки 3.747 ГГц
        QVERIFY(std::isnan(slabResponse(s, 0).s11.real()));
    }

    void quarterAndHalfWave()
    {
        // ТЕМ, eps = 4: полуволновый слой прозрачен, четвертьволновый |S11| = (eps-1)/(eps+1) = 0.6.
        Slab s;
        s.layers = {{kC / 10 / 2 / 2, 4.0}};
        QVERIFY(std::abs(slabResponse(s, 10).s11) < 1e-12);
        s.layers[0].thickness /= 2;
        const Response r = slabResponse(s, 10);
        QVERIFY(std::fabs(std::abs(r.s11) - 0.6) < 1e-12);
        QVERIFY(r.s11.real() < 0); // отражение от плотной среды
        QVERIFY(std::fabs(r.absorbed()) < 1e-12);
    }

    void splitLayerIsSame()
    {
        Slab a, b;
        a.width = b.width = 40;
        a.layers = {{12, 1, 0.3, 1.2e18, 0, 5e9}};
        b.layers = {{5, 1, 0.3, 1.2e18, 0, 5e9}, {7, 1, 0.3, 1.2e18, 0, 5e9}};
        const Response x = slabResponse(a, 9), y = slabResponse(b, 9);
        QVERIFY(std::abs(x.s11 - y.s11) < 1e-12 && std::abs(x.s21 - y.s21) < 1e-12);
        QVERIFY(x.absorbed() > 0.01);
        // Толстый запредельный слой: зеркало без переполнения.
        a.layers = {{5000, 1, 0, 5e18}};
        QVERIFY(std::fabs(std::abs(slabResponse(a, 9).s11) - 1) < 1e-9);
        QCOMPARE(std::abs(slabResponse(a, 9).s21), 0.0);
    }

    void exactness()
    {
        Slab s;
        s.layers = {{10, 1, 0, 1e18, 0.1}};
        QVERIFY(slabExact(s));
        s.width = 40;
        QVERIFY(!slabExact(s));
        s.layers[0].b = 0;
        QVERIFY(slabExact(s));
    }

    void kernels_data()
    {
        QTest::addColumn<int>("index");
        for (int i = 0; i < cases().size(); ++i)
            QTest::newRow(qPrintable(cases()[i].name)) << i;
    }

    void kernels()
    {
        QFETCH(int, index);
        const Case c = cases()[index];
        if (m_runs.empty())
            QSKIP("the kernel is not built");
        QProcess &k = *m_runs[size_t(index)];
        QVERIFY(k.state() == QProcess::NotRunning || k.waitForFinished(100000));
        QVERIFY2(k.exitCode() == 0, k.readAll().constData());

        Slab s;
        s.width = c.tem ? 0 : kWidth;
        s.before = kFrom;
        s.after = kLen - kFrom - kThick;
        s.layers = {c.layer};
        s.layers[0].thickness = kThick;
        if (!c.layers.isEmpty())
            s.layers.assign(c.layers.begin(), c.layers.end());
        const TmcMatrixFile m = TmcReadMatrixFile(m_dir.filePath(QStringLiteral("%1/slab.s").arg(index)).toLocal8Bit().constData());
        QCOMPARE(int(m.freq.size()), int(c.freqs.size()));
        double worst = 0;
        for (size_t i = 0; i < m.freq.size(); ++i) {
            const Response r = slabResponse(s, m.freq[i] / 1e9);
            const Complex s11 = m.s[i][0], s21 = m.s[i][2];
            const double e = std::max(std::fabs(std::abs(s11) - std::abs(r.s11)), std::fabs(std::abs(s21) - std::abs(r.s21)));
            worst = std::max(worst, e);
            if (c.layer.b == 0) // без поля B сходится и фаза
                worst = std::max(worst, std::max(std::abs(s11 - r.s11), std::abs(s21 - r.s21)));
            qInfo("%s %.3g GHz: kernel |S11| %.4f %.1f deg, |S21| %.4f %.1f deg; exact %.4f %.1f, %.4f %.1f", qPrintable(c.name),
                  m.freq[i] / 1e9, std::abs(s11), std::arg(s11) * 57.29578, std::abs(s21), std::arg(s21) * 57.29578,
                  std::abs(r.s11), std::arg(r.s11) * 57.29578, std::abs(r.s21), std::arg(r.s21) * 57.29578);
        }
        QVERIFY2(worst < c.tol, qPrintable(QStringLiteral("|S| differs by %1").arg(worst)));
    }

private:
    QTemporaryDir m_dir;
    std::vector<std::unique_ptr<QProcess>> m_runs;

    static QVector<Case> cases()
    {
        const auto num = [](double v) { return QString::number(v, 'e', 10); };
        QVector<Case> out;
        out << Case{"H eps 3", false, false, {"RECT_STAT 2"}, {0, 3}, {5, 6, 7}};
        out << Case{"X sigma", true, false, {"RECT_STAT_S 0.1"}, {0, 1, 0.1}, {5, 6, 7}};
        out << Case{"X plasma", true, false, {"RECT_STAT_N 2.5e17"}, {0, 1, 0, 2.5e17}, {5, 6, 7}};
        // Столкновения: ядру — N' и sigma на частоте, эталону — сама nu.
        const double n = 4e17, nu = 1.2e10, f = 7;
        const tpl::CollisionLoss l = tpl::collisionLoss(n, nu, f);
        out << Case{"X collisions", true, false, {"RECT_STAT_N " + num(l.n), "RECT_STAT_S " + num(l.sigma)}, {0, 1, 0, n, 0, nu}, {f}};
        out << Case{"X TEM plasma B", true, true, {"RECT_STAT_N 2.5e17", "RECT_STAT_B 0.05"}, {0, 1, 0, 2.5e17, 0.05}, {6, 7}, 0.02};
        out << Case{"X TEM collisions B", true, true, {"RECT_STAT_N " + num(l.n), "RECT_STAT_S " + num(l.sigma), "RECT_STAT_B 0.05"},
                    {0, 1, 0, n, 0.05, nu}, {f}, 0.04};
        // Диэлектрик с tg δ: блок eps и блок sigma на одной области.
        out << Case{"X tan delta", true, false, {"RECT_STAT 2", "RECT_STAT_S " + num(tpl::sigmaForLossTangent(0.05, 3, f))},
                    {0, 3, tpl::sigmaForLossTangent(0.05, 3, f)}, {f}, 0.006};
        // Профили TPL Designer: ядру — формула, эталону — та же формула, нарезанная на тонкие слои.
        tpl::Shape s;
        s.kind = tpl::ShapeKind::Rectangle;
        s.xMin = kFrom;
        s.xMax = kFrom + kThick;
        s.yMin = 0;
        s.yMax = 44;
        s.plasma.hasN = true;
        using K = tpl::ProfileKind;
        for (K kind : {K::Linear, K::Parabolic, K::Exponential, K::Gaussian, K::EpsteinStep, K::EpsteinLayer}) {
            tpl::DensityProfile p;
            p.kind = kind;
            p.peak = 6e17;
            p.edge = kind == K::Linear ? 1e17 : 0;
            p.reversed = kind == K::EpsteinStep || kind == K::Exponential;
            const QString formula = tpl::profileFormula(p, s);
            const tpl::ExprProgram prog = tpl::ExprProgram::compile(formula);
            Case c{QStringLiteral("X profile %1").arg(int(kind)), true, false, {"RECT_STAT_N " + formula}, {}, {f}, 0.006};
            for (int i = 0; i < 240; ++i)
                c.layers << Layer{kThick / 240, 1, 0, prog.evalEps(kFrom + (i + 0.5) * kThick / 240, 20).value_or(NAN)};
            out << c;
        }
        return out;
    }
};

QTEST_GUILESS_MAIN(TstSlab)
#include "tst_slab.moc"

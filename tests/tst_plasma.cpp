/// @file tst_plasma.cpp
/// @brief Проверки плазмы в TPL Designer (ROADMAP 5.1, 5.2): eps X-волны со столкновениями, замена
///        столкновений на N и sigma, tg d, зоны полосы частот, окно калькулятора.
#include <QCheckBox>
#include <QComboBox>
#include <QtTest>

#include "calculatordialog.h"
#include "tplreader.h"
#include "project.h"
#include "profiledialog.h"
#include "plasmaprofile.h"
#include "expr.h"
#include "emitter.h"
#include "dtheme.h"
#include "gridaccuracy.h"
#include "lang.h"
#include "physics.h"
#include "plasmabandstrip.h"

#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>

using namespace tpl;

namespace {
bool near(double a, double b, double rel = 1e-9)
{
    return std::fabs(a - b) <= rel * std::max({std::fabs(a), std::fabs(b), 1e-300});
}
} // namespace

class TstPlasma : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { setEnglish(false); }

    void lossless()
    {
        // Без столкновений — та же формула, что у проверки точности сетки.
        for (double f : {2.0, 4.0, 5.5, 9.0})
            for (double fce : {0.0, 1.5}) {
                const auto e = xModeEpsilon(3.0, fce, 0.0, f);
                QVERIFY2(near(e.real(), xModeIndexSquared(3.0, fce, f), 1e-12), qPrintable(QString::number(f)));
                QCOMPARE(e.imag(), 0.0);
            }
        QCOMPARE(xModeEpsilon(0.0, 1.0, 1e9, 5.0), std::complex<double>(1.0, 0.0));
    }

    void drude()
    {
        // eps = 1 - wp^2 / (w (w - j nu)), посчитано независимо.
        const double f = 5.0, fp = 6.0, nu = 2e10, w = kTwoPi * f * 1e9, wp = kTwoPi * fp * 1e9;
        const auto want = 1.0 - wp * wp / (w * std::complex<double>(w, -nu));
        const auto got = xModeEpsilon(fp, 0.0, nu, f);
        QVERIFY(std::abs(got - want) < 1e-12);
        QVERIFY(got.imag() < 0.0); // поглощение при exp(+jwt)
    }

    void collisionsReplacedExactlyWithoutField()
    {
        const double n = 1.24e18, f = 9.0;
        for (double nu : {1e8, 5e9, 6e10, 4e11}) {
            const CollisionLoss c = collisionLoss(n, nu, f);
            const double w = kTwoPi * f * 1e9;
            const auto task = xModeEpsilon(plasmaFreqGHz(c.n), 0.0, 0.0, f)
                              - std::complex<double>(0.0, c.sigma / (w * kEps0));
            QVERIFY(std::abs(task - xModeEpsilon(plasmaFreqGHz(n), 0.0, nu, f)) < 1e-10);
            QVERIFY(near(collisionFreq(c.n, c.sigma, f), nu, 1e-9));
        }
        QCOMPARE(collisionLoss(n, 0.0, f).n, n);
        QCOMPARE(collisionLoss(n, 0.0, f).sigma, 0.0);
    }

    void tangent()
    {
        // tg d = 0.02, eps = 4 на 10 ГГц: sigma = 2 pi 1e10 * 8.854e-12 * 4 * 0.02 = 0.044506 См/м.
        const double s = sigmaForLossTangent(0.02, 4.0, 10.0);
        QVERIFY(near(s, 0.0445058, 1e-5));
        QVERIFY(near(lossTangent(s, 4.0, 10.0), 0.02));
        QVERIFY(near(lossTangent(s, 4.0, 20.0), 0.01)); // постоянная sigma: tg d ~ 1/f
        QCOMPARE(lossTangent(s, 0.0, 10.0), 0.0);
    }

    void bandZones()
    {
        const PlasmaBands pb = plasmaBands(concentrationForFreqGHz(3.0), fieldForFreqGHz(1.5));
        const auto z = PlasmaBandStrip::zones(pb, 1.0, 6.0);
        QCOMPARE(z.size(), 4);
        QVERIFY(z[0].opaque && !z[1].opaque && z[2].opaque && !z[3].opaque);
        QVERIFY(near(z[0].hi, pb.fL) && near(z[1].hi, pb.fUH) && near(z[2].hi, pb.fR));
        const auto iso = PlasmaBandStrip::zones(plasmaBands(concentrationForFreqGHz(3.0), 0.0), 1.0, 6.0);
        QCOMPARE(iso.size(), 2);
        QVERIFY(near(iso[0].hi, 3.0));
        QCOMPARE(PlasmaBandStrip::zones(PlasmaBands{}, 1.0, 6.0).size(), 1);
        QVERIFY(PlasmaBandStrip::zones(pb, 6.0, 6.0).isEmpty());
    }

    void calculatorWindow()
    {
        CalculatorDialog d;
        d.setTask(0.5, {8.0, 9.0, 12.0});
        auto *f = d.findChild<QDoubleSpinBox *>(QStringLiteral("calcPlasmaFreq"));
        auto *out = d.findChild<QLabel *>(QStringLiteral("calcPlasmaOut"));
        auto *nu = d.findChild<QLineEdit *>(QStringLiteral("calcNu"));
        QVERIFY(f && out && nu);
        QCOMPARE(f->value(), 10.0);
        QVERIFY(out->text().contains(QStringLiteral("eps X-волны")));
        QVERIFY(!out->text().contains(QStringLiteral("Столкновения")));
        nu->setText(QStringLiteral("5e9"));
        emit nu->editingFinished();
        QVERIFY(out->text().contains(QStringLiteral("Столкновения в задании")));
        QVERIFY(!out->text().contains(QLatin1Char('%')));

        auto *tan = d.findChild<QDoubleSpinBox *>(QStringLiteral("calcTanD"));
        auto *sigma = d.findChild<QDoubleSpinBox *>(QStringLiteral("calcSigma"));
        tan->setValue(0.02); // eps = 4, 10 ГГц
        QVERIFY(std::fabs(sigma->value() - 0.044506) < 1e-6);
        sigma->setValue(0.089012);
        QVERIFY(std::fabs(tan->value() - 0.04) < 1e-5);
        // Снимок окна для просмотра глазами: TMC_SHOTS=<папка>.
        if (const QString shots = qEnvironmentVariable("TMC_SHOTS"); !shots.isEmpty()) {
            qApp->setStyle(QStringLiteral("Fusion"));
            qApp->setStyleSheet(dtheme::styleSheet());
            d.resize(620, 1080);
            d.show();
            d.setTask(0.5, {4.0, 16.0});
            d.findChild<QDoubleSpinBox *>(QStringLiteral("calcPlasmaB"))->setValue(0.2);
            QCoreApplication::processEvents();
            QVERIFY(d.findChildren<QGroupBox *>().last()->grab().save(shots + QStringLiteral("/calculator.png")));
        }
    }

    /// Столкновения и tg δ: в файле — числа своей частоты, после чтения — исходные величины.
    void lossSurvivesFile_data()
    {
        QTest::addColumn<QVector<double>>("freqs");
        QTest::newRow("one") << QVector<double>{9};
        QTest::newRow("sweep") << QVector<double>{8, 9, 10};
    }

    void lossSurvivesFile()
    {
        QFETCH(QVector<double>, freqs);
        Project p;
        p.name = "loss";
        p.kernel = Kernel::X;
        p.box = {0, 100, 0, 30};
        p.delta = 0.5;
        p.timeMax = 5;
        p.freqs = freqs;
        const auto rect = [&p](double x0, double x1) -> Shape & {
            Shape s;
            s.id = int(p.shapes.size()) + 1;
            s.material = Material::Dielectric;
            s.xMin = x0;
            s.xMax = x1;
            s.yMin = 5;
            s.yMax = 20;
            p.shapes << s;
            return p.shapes.last();
        };
        Shape &a = rect(10, 20);
        a.plasma.hasN = a.plasma.hasNu = true;
        a.plasma.n = 3e17;
        a.plasma.nu = 1.2e10;
        Shape &b = rect(25, 35);
        b.plasma = a.plasma;
        b.plasma.nFormula = profileFormula({ProfileKind::Gaussian, ProfileAxis::X, false, 5e17, 0, 2}, b);
        b.plasma.n = 0;
        b.plasma.hasS = true;
        b.plasma.s = 0.25;
        Shape &c = rect(40, 50);
        c.eps = 2.5;
        c.tanD = 0.02;
        Shape &d = rect(60, 70);
        d.plasma = a.plasma;
        d.plasma.hasS = true;
        d.plasma.s = 0.1;
        Port in;
        in.id = 9;
        in.side = PortSide::Left;
        in.from = 5;
        in.to = 20;
        in.active = true;
        p.ports << in;

        QVERIFY(mediumDependsOnFreq(p));
        const QString text = emitMono(p);
        QCOMPARE(text.count("_STAT_S"), 4 * freqs.size());
        const ReadResult r = readTplText(text, QString());
        QVERIFY2(r.ok(), qPrintable(r.errors.join('\n')));
        QCOMPARE(int(r.project.shapes.size()), 4);
        QVERIFY(r.project.variants.isEmpty());
        for (int i = 0; i < 4; ++i) {
            const Shape &x = p.shapes[i], &y = r.project.shapes[i];
            QCOMPARE(y.plasma.hasNu, x.plasma.hasNu);
            QCOMPARE(y.plasma.nu, x.plasma.nu);
            QCOMPARE(y.plasma.n, x.plasma.n);
            QCOMPARE(y.plasma.nFormula, x.plasma.nFormula);
            QCOMPARE(y.plasma.hasS, x.plasma.hasS);
            QCOMPARE(y.plasma.s, x.plasma.s);
            QCOMPARE(y.tanD, x.tanD);
            QCOMPARE(y.eps, x.eps);
        }
        // Повторная запись — те же блоки (имена фигур в комментариях придумывает чтение).
        const auto body = [](const QString &t) {
            QStringList out;
            for (const QString &l : t.section("#STEP", 1).split('\n'))
                out << l.section('!', 0, 0).trimmed();
            return out;
        };
        QCOMPARE(body(emitMono(r.project)), body(text));

        // Блок правили руками: берутся числа из блока, и об этом сказано.
        QString edited = text;
        const int at = int(edited.indexOf("RECT_STAT_N ")) + 12;
        edited[at] = edited[at] == '9' ? '8' : '9';
        const ReadResult e = readTplText(edited, QString());
        QVERIFY(e.ok());
        QVERIFY(e.warnings.join(' ').contains("вручную") || e.warnings.join(' ').contains("by hand"));
    }

    void profileValues()
    {
        Shape s;
        s.xMin = 10;
        s.xMax = 30;
        s.yMin = -5;
        s.yMax = 5;
        const auto at = [&](const DensityProfile &p, double x, double y) {
            const QPointF o = plasmaOrigin(s);
            return ExprProgram::compile(profileFormula(p, s)).evalEps(x - o.x(), y - o.y()).value_or(NAN);
        };
        const auto near = [](double a, double b) { return std::fabs(a - b) <= 1e-6 * std::fabs(b); };
        DensityProfile p{ProfileKind::Linear, ProfileAxis::X, false, 1e18, 2e17, 0};
        QVERIFY(near(at(p, 10, 0), 2e17) && near(at(p, 30, 0), 1e18) && near(at(p, 20, 3), 6e17));
        p.reversed = true;
        QVERIFY(near(at(p, 10, 0), 1e18) && near(at(p, 30, 0), 2e17));
        p.kind = ProfileKind::Exponential;
        QVERIFY(near(at(p, 10, 0), 1e18) && near(at(p, 30, 0), 2e17));
        p.kind = ProfileKind::Parabolic;
        QVERIFY(near(at(p, 20, 0), 1e18) && near(at(p, 10, 0), 2e17) && near(at(p, 30, 1), 2e17));
        p.axis = ProfileAxis::Y;
        QVERIFY(near(at(p, 12, 0), 1e18) && near(at(p, 12, -5), 2e17));
        p.edge = 0; // ноль ядро не принимает
        QVERIFY(at(p, 12, 5) > 0);
        p = {ProfileKind::EpsteinLayer, ProfileAxis::X, false, 1e18, 2e17, 3};
        QVERIFY(near(at(p, 20, 0), 1e18) && near(at(p, 23, 0), 2e17 + 8e17 / std::pow(std::cosh(1.0), 2)));
        p.kind = ProfileKind::EpsteinStep;
        QVERIFY(near(at(p, 20, 0), 6e17) && at(p, 30, 0) > 9.5e17);

        // Сдвиг фигуры уносит профиль с собой.
        s.plasma.hasN = true;
        s.plasma.nFormula = profileFormula(p, s);
        const double before = ExprProgram::compile(s.plasma.nFormula).evalEps(23, 0).value_or(0);
        translateShape(&s, {7, 2});
        QCOMPARE(s.xMin, 17.0);
        const QPointF o = plasmaOrigin(s);
        QVERIFY(near(ExprProgram::compile(s.plasma.nFormula).evalEps(30 - o.x(), 2 - o.y()).value_or(0), before));

        s.kind = ShapeKind::Circle;
        s.center = {50, 40};
        s.rMin = 0;
        s.rMax = 10;
        p = {ProfileKind::Linear, ProfileAxis::Radius, false, 1e18, 1e17, 0};
        QVERIFY(near(at(p, 50, 40), 1e18) && near(at(p, 50, 50), 1e17));
        p.kind = ProfileKind::Parabolic;
        QVERIFY(near(at(p, 50, 40), 1e18) && near(at(p, 60, 40), 1e17));
        p.peak = 0;
        QVERIFY(profileFormula(p, s).isEmpty());
    }

    void profileWindow()
    {
        Shape s;
        s.xMin = 10;
        s.xMax = 30;
        s.yMin = 0;
        s.yMax = 10;
        s.plasma.n = 2e18;
        ProfileDialog d(s, {9, 12});
        QVERIFY(!d.formula().isEmpty());
        QVERIFY(!d.findChild<QCheckBox *>("profileReversed")->isVisibleTo(&d)); // параболический симметричен
        d.findChild<QLineEdit *>("profilePeak")->setText("abc");
        QVERIFY(d.formula().isEmpty());
        d.findChild<QLineEdit *>("profilePeak")->setText("2e18");
        d.findChild<QComboBox *>("profileKind")->setCurrentIndex(4);
        QVERIFY(d.findChild<QDoubleSpinBox *>("profileWidth")->isVisibleTo(&d));
        QVERIFY(d.formula().contains("exp("));
        const QByteArray shots = qgetenv("TMC_SHOTS");
        if (!shots.isEmpty()) {
            qApp->setStyle("Fusion");
            qApp->setStyleSheet(dtheme::styleSheet());
            d.resize(560, 560);
            d.show();
            QCoreApplication::processEvents();
            QVERIFY(d.grab().save(QString::fromLocal8Bit(shots) + "/profile.png"));
        }
    }
};

QTEST_MAIN(TstPlasma)
#include "tst_plasma.moc"

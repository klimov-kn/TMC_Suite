/// @file tst_tpldesigner.cpp
/// @brief Проверки TPL Designer (ROADMAP 5.3, «Проверка задания до запуска»): точность сетки,
///        стенка у входа, память видеокарты и отсутствие ложных тревог на встроенных шаблонах.
#include <QtTest>

#include "emitter.h"
#include "gridaccuracy.h"
#include "lang.h"
#include "physics.h"
#include "ramestimate.h"
#include "samples/kit.h"
#include "samples/sample.h"

#include <cmath>

using namespace tpl;

namespace {

/// «Точность» окна «Статистика» ядра (TmcDialogStatistics.cpp): вакуум, вдоль рёбер сетки.
double kernelTolerance(double deltaMm, double fGHz)
{
    const double dt = deltaMm / (299.792458 * std::sqrt(2.0)); // нс, шаг ядра по времени
    const double wt0 = 2.0 * 3.14159265358979323846 * fGHz * dt;
    return std::acos(2.0 * std::cos(wt0) - 1.0) / (std::sqrt(2.0) * wt0) - 1.0;
}

/// Отрезок волновода WR-90 из встроенного шаблона: основа для заданий с ошибками.
samples::Build waveguide()
{
    const samples::Sample *s = samples::find(QStringLiteral("wg_section"));
    return samples::make(*s, samples::defaults(*s));
}

/// Есть ли в списке замечание, содержащее подстроку.
bool has(const QStringList &list, const QString &part)
{
    for (const QString &t : list) {
        if (t.contains(part))
            return true;
    }
    return false;
}

} // namespace

class TstTplDesigner : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { setEnglish(false); }

    // --- формула точности ---

    void vacuumMatchesKernel()
    {
        for (double d : {0.25, 0.5, 1.0, 2.0, 5.0})
            for (double f : {0.5, 2.0, 4.0, 10.0})
                QVERIFY2(std::fabs(gridWavelengthError(d, f, 1.0) - kernelTolerance(d, f)) < 1e-12,
                         qPrintable(QStringLiteral("D=%1 f=%2").arg(d).arg(f)));
        // 1 мм на 4 ГГц — 75 шагов на волну: ядро пишет «Точность 0.0146 %».
        QCOMPARE(std::floor(gridWavelengthError(1.0, 4.0, 1.0) * 1e6) / 1e4, 0.0146);
    }

    void errorGrowsWithStepAndEps()
    {
        const double a = gridWavelengthError(1.0, 10.0, 1.0);
        const double b = gridWavelengthError(2.0, 10.0, 1.0);
        const double c = gridWavelengthError(1.0, 10.0, 4.0);
        QVERIFY(a > 0.0);
        QVERIFY(b > a);
        QVERIFY(c > a);
        // Десять шагов на длину волны в вакууме — около 0.86 %, в плотной среде — больше 1 %.
        const double lambda = 299.792458 / 10.0;
        QVERIFY(std::fabs(gridWavelengthError(lambda / 10.0, 10.0, 1.0) - 0.0086) < 2e-4);
        QVERIFY(gridWavelengthError(lambda / 2.0 / 10.0, 10.0, 4.0) > 0.01);
        // eps < 1 считается как вакуум.
        QCOMPARE(gridWavelengthError(1.0, 10.0, 0.25), gridWavelengthError(1.0, 10.0, 1.0));
    }

    void lowFrequencyLimit()
    {
        QVERIFY(std::fabs(gridWavelengthError(0.1, 0.01, 4.0)) < 1e-6);
        QCOMPARE(gridWavelengthError(1.0, 0.0, 1.0), 0.0);
    }

    void gridCutoff()
    {
        // Отсечка сетки в вакууме — 2*sqrt(2) шага на длину волны.
        const double lambda = 299.792458 / 10.0;
        QVERIFY(std::isnan(gridWavelengthError(lambda / 2.7, 10.0, 1.0)));
        QVERIFY(!std::isnan(gridWavelengthError(lambda / 2.9, 10.0, 1.0)));
        QVERIFY(std::isnan(gridWavelengthError(lambda / 10.0 * 4.0, 10.0, 100.0)));
    }

    void deltaForErrorInverts()
    {
        for (double eps : {1.0, 2.2, 10.0}) {
            const double d = deltaForWavelengthError(5.0, eps, 0.01);
            QVERIFY(d > 0.0);
            QVERIFY(std::fabs(gridWavelengthError(d, 5.0, eps) - 0.01) < 1e-6);
        }
        QCOMPARE(deltaForWavelengthError(0.0, 1.0, 0.01), 0.0);
    }

    void xModeIndex()
    {
        // Без поля — изотропная плазма: n^2 = 1 - (fp/f)^2.
        QCOMPARE(xModeIndexSquared(3.0, 0.0, 6.0), 0.75);
        // У верхнегибридного резонанса показатель уходит в бесконечность.
        const double fuh = std::hypot(3.0, 1.5);
        QVERIFY(xModeIndexSquared(3.0, 1.5, fuh * 0.99999) > 100.0);
        // Между fUH и fR волна не идёт.
        const PlasmaBands pb = plasmaBands(concentrationForFreqGHz(3.0), fieldForFreqGHz(1.5));
        QVERIFY(xModeIndexSquared(3.0, 1.5, (pb.fUH + pb.fR) / 2.0) < 0.0);
        // Высоко над fR — почти вакуум.
        QVERIFY(std::fabs(xModeIndexSquared(3.0, 1.5, 300.0) - 1.0) < 1e-3);
    }

    // --- правила на заданиях ---

    void defaultWaveguideIsClean()
    {
        const Diagnostics d = validate(waveguide().project);
        QVERIFY2(d.ok(), qPrintable(d.errors.join(QLatin1Char('\n'))));
        QVERIFY(!has(d.warnings, QStringLiteral("сетка грубая")));
        QVERIFY(!has(d.warnings, QStringLiteral("вход перекрыт")));
        // Сводка называет вакуум и даёт число шагов на волну.
        const QString sum = gridAccuracySummary(waveguide().project);
        QVERIFY2(sum.contains(QStringLiteral("вакуум")), qPrintable(sum));
    }

    void coarseDielectricWarns()
    {
        samples::Build b = waveguide();
        Project &p = b.project;
        // Плотная вставка eps = 40: на верхней частоте шагов на волну меньше десяти.
        Shape s;
        s.id = 900;
        s.name = QStringLiteral("керамика");
        s.kind = ShapeKind::Rectangle;
        s.material = Material::Dielectric;
        s.eps = 40.0;
        s.xMin = p.box.xMin + 10 * p.delta;
        s.xMax = s.xMin + 10 * p.delta;
        s.yMin = p.box.yMin + 4 * p.delta;
        s.yMax = s.yMin + 6 * p.delta;
        p.shapes << s;
        const Diagnostics d = validate(p);
        QVERIFY2(has(d.warnings, QStringLiteral("сетка грубая: «керамика»")),
                 qPrintable(d.warnings.join(QLatin1Char('\n'))));
        QVERIFY(has(d.warnings, QStringLiteral("шаг сетки нужен не больше")));
        // Худшая среда в сводке — вставка.
        const QVector<MediumAccuracy> list = gridAccuracy(p);
        QVERIFY(!list.isEmpty());
        QCOMPARE(list.first().who, QStringLiteral("«керамика»"));
        QCOMPARE(list.first().eps, 40.0);
        QVERIFY(list.first().deltaOk < p.delta);
        QVERIFY(gridWavelengthError(list.first().deltaOk, list.first().fGHz, 40.0) <= 0.01);
    }

    void cutoffIsError()
    {
        samples::Build b = waveguide();
        Project &p = b.project;
        Shape s;
        s.id = 901;
        s.name = QStringLiteral("вода");
        s.kind = ShapeKind::Rectangle;
        s.material = Material::Dielectric;
        s.eps = 3000.0; // на шаге 0.57 мм и 12 ГГц — меньше трёх шагов на волну
        s.xMin = p.box.xMin + 10 * p.delta;
        s.xMax = s.xMin + 10 * p.delta;
        s.yMin = p.box.yMin + 4 * p.delta;
        s.yMax = s.yMin + 6 * p.delta;
        p.shapes << s;
        const Diagnostics d = validate(p);
        QVERIFY2(has(d.errors, QStringLiteral("волна по сетке не распространяется")),
                 qPrintable(d.errors.join(QLatin1Char('\n'))));
        QVERIFY(!d.ok());
    }

    void plasmaNearResonanceWarns()
    {
        const samples::Sample *s = samples::find(QStringLiteral("pl_magnetized"));
        QVERIFY(s);
        samples::Build b = samples::make(*s, samples::defaults(*s));
        Project &p = b.project;
        // Частота шага — у самого верхнегибридного резонанса плазмы шаблона.
        const Shape *pl = nullptr;
        for (const Shape &sh : p.shapes) {
            if (sh.plasma.hasN && sh.plasma.n > 0.0)
                pl = &sh;
        }
        QVERIFY(pl);
        const PlasmaBands pb = plasmaBands(pl->plasma.n, pl->plasma.hasB ? pl->plasma.b : 0.0);
        QVERIFY(pb.fce > 0.0);
        p.freqs = {pb.fUH * 0.9995};
        const QVector<MediumAccuracy> list = gridAccuracy(p);
        bool found = false;
        for (const MediumAccuracy &m : list)
            found |= m.plasma && m.eps > 100.0;
        QVERIFY(found);
        const Diagnostics d = validate(p);
        QVERIFY2(has(d.warnings, QStringLiteral("верхнегибридный резонанс")),
                 qPrintable(d.warnings.join(QLatin1Char('\n'))));
        // У резонанса — только предупреждение: это физика.
        QVERIFY(!has(d.errors, QStringLiteral("плазма")));
    }

    void identicalMediaMerged()
    {
        // Градиентный слой шаблона: несколько слоёв и вход с одной eps — одно замечание.
        const samples::Sample *s = samples::find(QStringLiteral("med_grad"));
        QVERIFY(s);
        const Diagnostics d = validate(samples::make(*s, samples::defaults(*s)).project);
        int n = 0;
        for (const QString &w : d.warnings)
            n += w.contains(QStringLiteral("сетка грубая")) ? 1 : 0;
        QVERIFY2(n <= 1, qPrintable(d.warnings.join(QLatin1Char('\n'))));
    }

    void blockedPortWarns()
    {
        samples::Build b = waveguide();
        Project &p = b.project;
        const Port &in = p.ports.first();
        // Металлическая пластина в шаге от входа поперёк половины апертуры («Фрегат»).
        Shape s;
        s.id = 902;
        s.name = QStringLiteral("пластина");
        s.kind = ShapeKind::Rectangle;
        s.material = Material::Metal;
        s.xMin = p.box.xMin + p.delta;
        s.xMax = p.box.xMin + 2 * p.delta;
        s.yMin = in.from;
        s.yMax = (in.from + in.to) / 2.0;
        p.shapes << s;
        const Diagnostics d = validate(p);
        QVERIFY2(has(d.warnings, QStringLiteral("вход перекрыт")),
                 qPrintable(d.warnings.join(QLatin1Char('\n'))));
        QVERIFY(has(d.warnings, QStringLiteral("«пластина»")));

        // Та же пластина в пяти шагах — вход свободен.
        p.shapes.last().xMin = p.box.xMin + 5 * p.delta;
        p.shapes.last().xMax = p.box.xMin + 6 * p.delta;
        QVERIFY(!has(validate(p).warnings, QStringLiteral("вход перекрыт")));
    }

    void gpuEstimate()
    {
        const Project p = waveguide().project;
        const RamEstimate r = ramEstimate(p);
        QVERIFY(r.nodes > 0.0);
        QCOMPARE(r.gpuBufferBytes, 8.0 * r.nodes);
        QVERIFY(r.gpuBytes >= 32.0 * r.nodes);
        QCOMPARE(r.gpuMinNodes, 150000.0);
        // Правило ядра: буфер не больше наибольшего у карты, всё — не больше 92 % памяти.
        QVERIFY(gpuFits(r, r.gpuBytes / 0.92 + 1.0, r.gpuBufferBytes));
        QVERIFY(!gpuFits(r, r.gpuBytes / 0.92 - 1.0, r.gpuBufferBytes));
        QVERIFY(!gpuFits(r, 1e15, r.gpuBufferBytes - 1.0));

        Project x = p;
        x.kernel = Kernel::X;
        const RamEstimate rx = ramEstimate(x);
        QVERIFY(rx.gpuBytes >= 96.0 * rx.nodes);
        QCOMPARE(rx.gpuMinNodes, 60000.0);
    }

    void builtInSamplesNoFalseAlarms()
    {
        int coarse = 0, total = 0;
        QStringList report;
        for (const samples::Sample &s : samples::all()) {
            const samples::Build b = samples::make(s, samples::defaults(s));
            const Diagnostics d = validate(b.project);
            ++total;
            QVERIFY2(!has(d.errors, QStringLiteral("волна по сетке не распространяется")),
                     qPrintable(s.id + QStringLiteral(": ") + d.errors.join(QLatin1Char('\n'))));
            QVERIFY2(!has(d.warnings, QStringLiteral("вход перекрыт")),
                     qPrintable(s.id + QStringLiteral(": ") + d.warnings.join(QLatin1Char('\n'))));
            for (const QString &w : d.warnings) {
                if (w.contains(QStringLiteral("сетка грубая")) || w.contains(QStringLiteral("показатель преломления"))) {
                    ++coarse;
                    report << s.id + QStringLiteral(": ") + w;
                }
            }
        }
        qInfo().noquote() << QStringLiteral("шаблонов %1, замечаний о сетке %2").arg(total).arg(coarse);
        for (const QString &r : report)
            qInfo().noquote() << r;
        QVERIFY(total > 40);
    }
};

QTEST_GUILESS_MAIN(TstTplDesigner)
#include "tst_tpldesigner.moc"

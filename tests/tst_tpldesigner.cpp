/// @file tst_tpldesigner.cpp
/// @brief Проверки TPL Designer (ROADMAP 5.3, «Проверка задания до запуска»): точность сетки,
///        стенка у входа, память видеокарты и отсутствие ложных тревог на встроенных шаблонах.
#include <QtTest>

#include "cp1251.h"
#include "emitter.h"
#include "gridaccuracy.h"
#include "lang.h"
#include "physics.h"
#include "placement.h"
#include "ramestimate.h"
#include "samples/kit.h"
#include "samples/sample.h"
#include "samples/search.h"
#include "sigfile.h"
#include "signalspectrum.h"
#include "taskfiles.h"
#include "tplreader.h"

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

    // --- кодировка и имена файлов (docs/standart-kodirovok-i-chisel.md) ---

    void taskIsUtf8()
    {
        QTemporaryDir dir;
        Project p = waveguide().project;
        p.description = QStringLiteral("Волновод, ε = 2.5 → 波导");
        const QString folder = dir.filePath(QStringLiteral("Größe 天线"));
        QVERIFY(writeTask(folder, p).ok);
        QFile f(QDir(folder).filePath(p.name + ".tpl"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        QVERIFY(!bytes.startsWith("\xEF\xBB\xBF"));
        QVERIFY(bytes.contains(p.description.toUtf8()));
        QCOMPARE(bytes.count('\n'), bytes.count("\r\n"));
        QString text;
        QVERIFY(readTplFileText(f.fileName(), &text));
        QVERIFY(text.contains(p.description));
        QCOMPARE(decodeTplBytes("! \xC2\xEE\xEB\xED\xE0"), QStringLiteral("! Волна"));    // прежняя CP1251
    }

    void latinNames()
    {
        const QString note = QStringLiteral("только латинские буквы");
        Project p = waveguide().project;
        QVERIFY(!has(validate(p).warnings, note));
        p.output.signalFile = QStringLiteral("сигнал 1");
        QVERIFY(has(validate(p).warnings, note));
        QVERIFY(has(validate(p).warnings, p.output.signalFile));
        p.output.signalFile = QStringLiteral("signal_1-a");
        QVERIFY(!has(validate(p).warnings, note));
    }

    // --- «Сохранить изменения?» ---

    void fingerprintSeesEveryEdit()
    {
        const Project p = waveguide().project;
        const QByteArray was = taskFingerprint(p);
        QCOMPARE(taskFingerprint(p), was);
        Project q = p;
        q.name += QLatin1Char('1');
        QVERIFY(taskFingerprint(q) != was);
        q = p;
        q.delta *= 1.5;
        QVERIFY(taskFingerprint(q) != was);
        q.delta = p.delta;                       // вернули как было — правок нет
        QCOMPARE(taskFingerprint(q), was);
        q.shapes.removeLast();
        QVERIFY(taskFingerprint(q) != was);
        q = p;
        q.freqs.first() += 0.5;
        QVERIFY(taskFingerprint(q) != was);
        q = p;
        q.kernel = p.kernel == Kernel::X ? Kernel::H : Kernel::X;
        QVERIFY(taskFingerprint(q) != was);
    }

    /// Незаконченное задание сохраняется и открывается снова: без входов, без фигур, пустое.
    void unfinishedTasksSurviveSaving()
    {
        int whole = 0;
        for (const samples::Sample &s : samples::all()) {
            const samples::Build b = samples::make(s, samples::defaults(s));
            QString lost;
            if (taskReadsBack(b.project, b.companions, &lost))
                ++whole;
            else
                qInfo("%s: %s", qPrintable(s.id), qPrintable(lost));
            Project cut = b.project;
            cut.ports.clear();
            QVERIFY2(taskReadsBack(cut, b.companions, &lost) || lost.contains(QStringLiteral("→")),
                     qPrintable(s.id + QStringLiteral(" без входов: ") + lost));
        }
        qInfo("целиком: %d из %d", whole, int(samples::all().size()));
        // Пустой холст сохранить нельзя — поэтому и вопроса о нём нет (MainWindow::hasUnsavedChanges).
        QString lost;
        Project empty;
        empty.name = QStringLiteral("task");
        QVERIFY(!taskReadsBack(empty, {}, &lost));
    }

    // --- поиск в библиотеке ---

    void searchForgivesEndings()
    {
        using samples::searchScore;
        const samples::SearchText horn{QStringLiteral("Рупор H-плоскости"), QStringLiteral("ГОСТ WR-90 horn_h"), QStringLiteral("длина раскрыва"),
                                       QStringLiteral("Антенна"), QStringLiteral("зелёная")};
        QVERIFY(searchScore(QStringLiteral("рупор"), horn) > searchScore(QStringLiteral("рупорная"), horn));
        QVERIFY(searchScore(QStringLiteral("рупорная антенны"), horn) > 0);
        QVERIFY(searchScore(QStringLiteral("wr-90"), horn) > 0);
        QCOMPARE(searchScore(QStringLiteral("wr-75"), horn), 0);
        QCOMPARE(searchScore(QStringLiteral("рупор плазма"), horn), 0);
        QVERIFY(searchScore(QStringLiteral("зеленая"), horn) > 0);
    }

    void searchFindsBuiltInTemplates()
    {
        for (const QString &q : {QStringLiteral("рупорная"), QStringLiteral("волноводы"), QStringLiteral("плазмой"), QStringLiteral("WR-90")}) {
            int n = 0;
            for (const samples::Sample &s : samples::all()) {
                QString params;
                for (const samples::Param &p : s.params)
                    params += p.label + QLatin1Char(' ') + p.choices.join(QLatin1Char(' ')) + QLatin1Char(' ');
                n += samples::searchScore(q, {s.title, s.standard + QLatin1Char(' ') + s.id, params, s.summary, s.help}) > 0;
            }
            QVERIFY2(n > 0, qPrintable(q));
        }
    }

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

    // Заполненный волновод: диэлектрик задан обоим входам, и задание то же, что при входах «по среде».
    void filledSectionPorts()
    {
        const samples::Sample *s = samples::find(QStringLiteral("wg_section"));
        QVERIFY(s);
        QHash<QString, double> v = samples::defaults(*s);
        QVERIFY(v.contains(QStringLiteral("eps")));
        v[QStringLiteral("eps")] = 2.25;
        Project p = samples::make(*s, v).project;
        QCOMPARE(p.ports.size(), 2);
        for (const Port &q : std::as_const(p.ports))
            QVERIFY(q.eps == 2.25 && !q.epsAuto);
        const QString text = emitMono(projectAtFreq(p, p.freqs.first()));
        for (Port &q : p.ports) {
            q.eps = 1.0;
            q.epsAuto = true;
        }
        QCOMPARE(emitMono(projectAtFreq(p, p.freqs.first())), text);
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

    // --- заполнение канала по высоте в ядре X (AN-5) ---

    void partialFillWarns()
    {
        // Канал 3...23 мм между магнитными стенками, вставка x = 30...45 мм.
        const auto task = [](Kernel k, const Shape &body) {
            Project p;
            p.name = QStringLiteral("fill");
            p.kernel = k;
            p.delta = 0.5;
            p.box = {0, 80, 0, 26};
            p.freqs = {10.0};
            for (double y : {2.0, 23.0}) {
                Shape w;
                w.id = int(p.shapes.size()) + 1;
                w.material = Material::Magnetic;
                w.xMin = 0, w.xMax = 80, w.yMin = y, w.yMax = y + 1;
                p.shapes << w;
            }
            Shape s = body;
            s.id = 10;
            s.name = QStringLiteral("вставка");
            p.shapes << s;
            for (PortSide side : {PortSide::Left, PortSide::Right}) {
                Port q;
                q.id = side == PortSide::Left ? 20 : 21;
                q.side = side;
                q.from = 3, q.to = 23;
                q.mode = PortMode::Plane;
                q.active = side == PortSide::Left;
                p.ports << q;
            }
            return p;
        };
        const auto rect = [](double y0, double y1, double x0 = 30, double x1 = 45) {
            Shape s;
            s.material = Material::Dielectric;
            s.eps = 2.5;
            s.xMin = x0, s.xMax = x1, s.yMin = y0, s.yMax = y1;
            return s;
        };
        const QString text = QStringLiteral("среда «вставка» занимает не всё сечение");
        const auto warns = [&](const Project &p, const QString &t) {
            Diagnostics d;
            checkPlacement(p, &d);
            return has(d.warnings, t);
        };
        QVERIFY(!warns(task(Kernel::X, rect(3, 23)), text));      // ровно от стенки до стенки
        QVERIFY(!warns(task(Kernel::X, rect(2, 24)), text));      // с заходом в стенки
        QVERIFY(!warns(task(Kernel::X, rect(3, 23, 0, 80)), text)); // весь канал
        QVERIFY(warns(task(Kernel::X, rect(3, 13)), text));       // половина высоты
        QVERIFY(warns(task(Kernel::X, rect(3, 22.5)), text));     // не достаёт одного шага
        QVERIFY(warns(task(Kernel::X, rect(3.5, 23)), text));
        QVERIFY(warns(task(Kernel::X, rect(3, 13, 0, 80)), text)); // пластина вдоль всего канала
        QVERIFY(!warns(task(Kernel::H, rect(3, 13)), text));      // ядро H считает верно

        // Поле E поперёк чертежа (METAL и H10): уравнение ядра X то же, что у ядра H.
        Project metal = task(Kernel::X, rect(3, 13));
        for (Shape &w : metal.shapes)
            if (w.material == Material::Magnetic)
                w.material = Material::Metal;
        QVERIFY(warns(metal, text)); // входы ещё плоской волны
        for (Port &q : metal.ports)
            q.mode = PortMode::H10;
        QVERIFY(!warns(metal, text));

        // Две половины с одной eps — та же полная вставка; с разной — нет.
        Project two = task(Kernel::X, rect(3, 13));
        Shape top = rect(13, 23);
        top.id = 11;
        two.shapes << top;
        QVERIFY(!warns(two, text));
        two.shapes.last().eps = 3.0;
        QVERIFY(warns(two, text));

        Shape rod;
        rod.kind = ShapeKind::Circle;
        rod.material = Material::Dielectric;
        rod.eps = 2.5;
        rod.center = QPointF(37, 13);
        rod.rMax = 5;
        rod.fiMax = kTwoPi;
        QVERIFY(warns(task(Kernel::X, rod), text));

        // Плазма: поле B шире плазмы — не вторая среда; формула вдоль волны верна, поперёк — нет.
        Shape pl = rect(2, 24);
        pl.eps = 1.0;
        pl.plasma.hasN = true;
        pl.plasma.n = 1e18;
        pl.plasma.hasB = true;
        pl.plasma.b = 0.1;
        QVERIFY(!warns(task(Kernel::X, pl), text));
        const QString across = QStringLiteral("формула среды меняется поперёк волны");
        pl.plasma.nFormula = QStringLiteral("1e18*x/45");
        QVERIFY(!warns(task(Kernel::X, pl), across));
        pl.plasma.nFormula = QStringLiteral("1e18*y/26");
        QVERIFY(warns(task(Kernel::X, pl), across));
    }

    // Больше 99 тонов: все попадают в #FREQ, о частях .s сказано; замечания о «замороженной» плазме нет.
    void manyTones()
    {
        Project p = waveguide().project;
        Port &q = p.ports[0];
        q.active = true;
        q.signal = Signal();
        q.signal.source = SignalSource::File;
        q.signal.file = QStringLiteral("comb");
        q.signal.wave.kind = Waveform::MultiTone;
        q.signal.wave.f1 = 3.0;
        q.signal.wave.f2 = 5.0;
        q.signal.wave.tones = 250;
        const QString text = sigFileText(p, q);
        QCOMPARE(parseSigTones(text).size(), 250);
        p.output.sMatrix = true;
        p.output.sMatrixFile = QStringLiteral("wg");
        const Diagnostics d = validate(p);
        QVERIFY2(has(d.warnings, QStringLiteral("от «wg_1.s» до «wg_3.s»")), qPrintable(d.warnings.join(QLatin1Char('\n'))));
        p.kernel = Kernel::X;
        Shape s;
        s.id = 77;
        s.plasma.hasN = true;
        s.plasma.n = 1e17;
        s.xMin = 1, s.xMax = 2, s.yMin = 1, s.yMax = 2;
        p.shapes << s;
        QVERIFY(!has(validate(p).warnings, QStringLiteral("заморожена")));
    }

    // Плавный импульс возвращается из файла задания тем же: и формулой, и файлом .sig.
    void smoothPulseSurvivesFile()
    {
        Project p = waveguide().project;
        Port &q = p.ports[0];
        q.active = true;
        q.signal = Signal();
        q.signal.shape = SignalShape::Smooth;
        q.signal.amplitude = 2.5;
        q.signal.phase = 0.7;
        q.signal.center = 0.55;
        q.signal.duration = 0.3;
        const ReadResult r = readTplText(emitMono(p));
        QVERIFY(!r.project.ports.isEmpty());
        const Signal &s = r.project.ports[0].signal;
        QCOMPARE(int(s.shape), int(SignalShape::Smooth));
        QCOMPARE(s.amplitude, 2.5);
        QVERIFY(std::fabs(s.phase - 0.7) < 1e-9 && std::fabs(s.center - 0.55) < 1e-9 && std::fabs(s.duration - 0.3) < 1e-9);
        // Середина импульса — ровно амплитуда, начало и конец — ноль.
        Signal z = s;
        z.phase = 0;
        QVERIFY(std::fabs(signalValue(z, 7.3, 0.55) - 2.5) < 1e-9);
        QVERIFY(std::fabs(signalValue(z, 7.3, 0.4)) < 1e-9 && std::fabs(signalValue(z, 7.3, 0.7)) < 1e-9);

        Waveshape w;
        w.kind = Waveform::Smooth;
        w.amplitude = 3;
        w.start = 0.2;
        w.duration = 1;
        QCOMPARE(waveValue(w, 0.2), 0.0);
        QVERIFY(std::fabs(waveValue(w, 0.7) - 3) < 1e-12 && std::fabs(waveValue(w, 1.2)) < 1e-12);
        QCOMPARE(waveValue(w, 1.21), 0.0);
        QCOMPARE(wavePeak(w), 3.0);
    }

    // Плоская волна согласована на любой частоте: FREQ вдали от середины сигнала — не ошибка. У H10 — предупреждение.
    void signalFileMatchFrequency()
    {
        Project p;
        p.box = {0.0, 100.0, 0.0, 60.0};
        p.freqs = {3.0};
        Port in;
        in.active = true;
        in.signal.source = SignalSource::File;
        in.signal.wave.kind = Waveform::SineBurst;
        in.signal.wave.f1 = 4.0;
        p.ports = {in};
        const QString note = QStringLiteral("далеко от частоты согласования");
        p.ports[0].mode = PortMode::H10;
        QVERIFY(has(validate(p).warnings, note));
        p.ports[0].mode = PortMode::Plane;
        QVERIFY(!has(validate(p).warnings, note));
    }

    // Полоса импульса, заданного формулой: по ней проверяются сетка и отсечки, а не по одной FREQ.
    void formulaPulseBand()
    {
        Signal s;
        QCOMPARE(signalBand(s, 10.0, 20.0).width(), 0.0);
        const auto expr = [&](const QString &amp) {
            Signal q;
            q.shape = SignalShape::Expression;
            q.ampExpr = amp;
            return signalBand(q, 10.0, 20.0);
        };
        // Формулы полос — против спектра той же огибающей, записанной выражением.
        s.center = 3;
        s.duration = 1;
        s.shape = SignalShape::Gaussian;
        const Band g = signalBand(s, 10.0, 20.0), ge = expr(QStringLiteral("exp(-(t-3)*(t-3))"));
        QVERIFY(g.known && ge.known);
        QVERIFY2(std::fabs(g.hi - ge.hi) < 0.06 && std::fabs(g.lo - ge.lo) < 0.06, qPrintable(QString::number(ge.hi)));
        s.shape = SignalShape::Smooth;
        const Band h = signalBand(s, 10.0, 20.0);
        QVector<double> a(4096), re, im;
        for (int i = 0; i < a.size(); ++i)
            a[i] = signalValue(s, 10.0, i * 20.0 / a.size());
        signalSpectrum(a, &re, &im);
        double top = 0, hi = 0;
        for (int k = 0; k < a.size(); ++k)
            top = std::max(top, std::hypot(re[k], im[k]));
        for (int k = 0; k < a.size(); ++k)
            if (std::hypot(re[k], im[k]) > 0.1 * top)
                hi = k / 40.0;
        QVERIFY2(std::fabs(h.hi - hi) < 0.06, qPrintable(QString::number(hi)));
        // Плавное включение непрерывного сигнала — почти одна частота.
        QVERIFY(expr(QStringLiteral("(1-exp(-(t/0.8)*(t/0.8)))")).width() < 0.3);
        QVERIFY(!expr(QStringLiteral("(1-")).known);
    }

    void formulaPulseChecks()
    {
        const auto has = [](const QStringList &list, const QString &what) {
            return std::any_of(list.begin(), list.end(), [&](const QString &x) { return x.contains(what); });
        };
        Project p = waveguide().project;
        for (Port &q : p.ports)
            q.active = false;
        Port &q = p.ports[0];
        q.active = true;
        q.signal = Signal();
        q.mode = PortMode::H10;
        const double fc = cutoffH10(q.to - q.from, portEps(p, q));
        p.freqs = {1.5 * fc};
        p.timeMax = 200.0 / fc;
        p.delta = kLightSpeed / (1.5 * fc) / 11.0;      // на FREQ сетка годна, на верхней частоте полосы — нет
        QVERIFY(!has(validate(p).warnings, QStringLiteral("отсечк")));
        QVERIFY(!has(validate(p).warnings, QStringLiteral("краю полосы")));
        q.signal.shape = SignalShape::Smooth;
        q.signal.duration = 2.0 / fc;
        q.signal.center = 3.0 / fc;
        const QStringList w = validate(p).warnings;
        QVERIFY2(has(w, QStringLiteral("отсечки H20")) && has(w, QStringLiteral("ниже отсечки")), qPrintable(w.join(QLatin1Char('\n'))));
        QVERIFY2(has(w, QStringLiteral("краю полосы")), qPrintable(w.join(QLatin1Char('\n'))));
        q.mode = PortMode::Plane;                       // у плоской волны отсечки нет
        QVERIFY(!has(validate(p).warnings, QStringLiteral("отсечк")));
        q.mode = PortMode::H10;
        q.signal.duration = 60.0 / fc;                  // длинный импульс — узкая полоса
        q.signal.center = 60.0 / fc;
        QVERIFY(!has(validate(p).warnings, QStringLiteral("отсечк")));
    }

    // Идеальный поглотитель: рамка по краям, запись, чтение и проверки.
    void idealAbsorber()
    {
        const auto has = [](const QStringList &list, const QString &what) {
            return std::any_of(list.begin(), list.end(), [&](const QString &x) { return x.contains(what); });
        };
        Project p = waveguide().project;
        p.shapes.clear();
        p.freqs = {p.freqs[0]};
        p.box = Box{0, 100, 0, 80};
        p.delta = 1;
        while (p.ports.size() > 1)
            p.ports.removeLast();
        p.ports[0].side = PortSide::Left;
        p.ports[0].from = 30;
        p.ports[0].to = 50;
        p.ports[0].plane.reset();
        QVector<Shape> f = idealFrame(p);
        QCOMPARE(int(f.size()), 5);             // слева — по обе стороны входа
        for (Shape s : f) {
            s.id = int(p.shapes.size()) + 10;
            QVERIFY(idealDirection(p.box, s, p.delta) != 0);
            p.shapes << s;
        }
        QVERIFY(idealFrame(p).isEmpty());
        const Diagnostics d = validate(p);
        QVERIFY2(!has(d.errors, QStringLiteral("поглотител")) && !has(d.warnings, QStringLiteral("идеальный")), qPrintable((d.errors + d.warnings).join(QLatin1Char('\n'))));
        const QString text = emitMono(p);
        QCOMPARE(int(text.count(QStringLiteral("RECT_STAT ABSORBER_IDEAL;"))), 5);
        const ReadResult r = readTplText(text);
        QCOMPARE(int(std::count_if(r.project.shapes.begin(), r.project.shapes.end(), [](const Shape &s) { return s.material == Material::AbsorberIdeal; })), 5);

        const auto errors = [&](double x0, double x1, double y0, double y1) {
            Project q = p;
            q.shapes = {p.shapes[0]};
            q.shapes[0].xMin = x0;
            q.shapes[0].xMax = x1;
            q.shapes[0].yMin = y0;
            q.shapes[0].yMax = y1;
            const Diagnostics z = validate(q);
            return z.errors + z.warnings;
        };
        QVERIFY(has(errors(40, 60, 20, 40), QStringLiteral("вдоль одного края")));
        QVERIFY(has(errors(0, 100, 0, 3), QStringLiteral("тоньше 4")));
        QVERIFY(has(errors(0, 100, 0, 5), QStringLiteral("толщиной 5")));
        QVERIFY(has(errors(0, 8, 0, 80), QStringLiteral("внутри идеального поглотителя")));
        QVERIFY(!has(errors(92, 100, 0, 80), QStringLiteral("идеальн")));
    }

    // Поле внутри волновода: одна частота проходит с единичной амплитудой, ниже отсечки затухает.
    void guideWaveTransfer()
    {
        const int n = 8192;
        const double dt = 0.01, fc = 5.0;
        const auto tone = [&](double f, double match, bool tones = false) {
            QVector<double> a(n);
            for (int i = 0; i < n; ++i) {
                const double x = (i * dt - 40) / 12;
                a[i] = std::exp(-x * x) * std::sin(2 * M_PI * f * i * dt);
            }
            return guideWave(a, dt, match, fc, 30.0, 1.0, tones);
        };
        QVERIFY(std::fabs(tone(8, 8).peak - 1) < 2e-3);
        const double y8 = std::sqrt(1 - 25.0 / 64), y12 = std::sqrt(1 - 25.0 / 144);
        QVERIFY(std::fabs(tone(12, 8).peak - 2 * y8 / (y8 + y12)) < 2e-3);
        QVERIFY(std::fabs(tone(12, 8, true).peak - 1) < 2e-3);
        const double al = 2 * M_PI * 4 / kLightSpeed * std::sqrt(25.0 / 16 - 1), yi = std::sqrt(25.0 / 16 - 1);
        const GuideWave low = tone(4, 8);
        QVERIFY2(std::fabs(low.peak - 2 * y8 / std::hypot(y8, yi) * std::exp(-al * 30)) < 5e-3, qPrintable(QString::number(low.peak)));
        QVERIFY(low.below > 0.999);
        QVERIFY(tone(12, 8).above > 0.999);
        QVERIFY(!tone(4, 4).valid());                   // порт ниже отсечки согласовать не с чем
    }

    // --- датчики ---

    void sensorsSurviveFile()
    {
        Project p = waveguide().project;
        const QPointF c = p.box.width() > 0 ? QPointF((p.box.xMin + p.box.xMax) / 2, (p.box.yMin + p.box.yMax) / 2) : QPointF();
        Sensor a, b, l;
        a.name = QStringLiteral("z1");
        a.a = c;
        a.showH = false;
        b.kind = Sensor::Kind::Arc;
        b.name = QStringLiteral("arc_1");
        b.a = c;
        b.r = 3.5;
        b.fiMin = -45;
        b.fiMax = 90.5;
        b.fiStep = 0.5;
        l.kind = Sensor::Kind::Line;
        l.name = QStringLiteral("cut-1");
        l.a = c + QPointF(0, -2);
        l.b = c + QPointF(1.25, 2);
        for (Sensor *s : {&a, &b, &l}) {
            s->id = p.nextSensorId();
            p.sensors << *s;
        }
        const QString text = emitMono(p);
        QVERIFY2(text.contains(QStringLiteral(" SENSOR z1;")) && text.contains(QStringLiteral(" E,S;"))
                     && text.contains(QStringLiteral(" SENSOR_ARC arc_1;")) && text.contains(QStringLiteral(" SENSOR_LINE cut-1;")),
                 qPrintable(text));
        const ReadResult r = readTplText(text);
        QVERIFY(r.ok());
        QCOMPARE(r.project.sensors.size(), 3);
        for (int i = 0; i < 3; ++i) {
            const Sensor &x = p.sensors.at(i), &y = r.project.sensors.at(i);
            QCOMPARE(y.name, x.name);
            QVERIFY(y.kind == x.kind && y.id == x.id);
            QVERIFY(std::hypot(y.a.x() - x.a.x(), y.a.y() - x.a.y()) < 1e-6 && std::hypot(y.b.x() - x.b.x(), y.b.y() - x.b.y()) < 1e-6);
            QVERIFY(std::fabs(y.r - x.r) < 1e-9 && std::fabs(y.fiMin - x.fiMin) < 1e-9 && std::fabs(y.fiMax - x.fiMax) < 1e-9
                    && std::fabs(y.fiStep - x.fiStep) < 1e-9);
            QVERIFY(y.showE == x.showE && y.showH == x.showH && y.showS == x.showS);
        }
        QCOMPARE(emitMono(r.project).count(QStringLiteral("SENSOR")), text.count(QStringLiteral("SENSOR")));
        // Чужие единицы: сантиметры и выражения.
        QString cm = text;
        cm.replace(QStringLiteral(" SENSOR z1;"), QStringLiteral(" SENSOR z2; (1+0.5)*2; 4;\n SENSOR z1;"));
        const ReadResult q = readTplText(cm);
        QCOMPARE(q.project.sensors.size(), 4);
        QCOMPARE(q.project.sensors.first().a, QPointF(3, 4));
    }

    void sensorRules()
    {
        Project p;
        p.delta = 1.0;
        p.timeMax = 10.0;
        p.box.xMin = p.box.yMin = 0;
        p.box.xMax = 200;
        p.box.yMax = 100;
        Shape wall;
        wall.id = 1;
        wall.name = QStringLiteral("стенка");
        wall.xMin = 50;
        wall.xMax = 150;
        wall.yMin = 20;
        wall.yMax = 21;
        p.shapes << wall;
        const auto errors = [&p](Sensor s) {
            int n = 0;
            for (const SensorIssue &i : sensorIssues(p, s))
                n += i.error;
            return n;
        };
        const auto at = [](double x, double y) {
            Sensor s;
            s.name = QStringLiteral("a");
            s.a = QPointF(x, y);
            return s;
        };
        QCOMPARE(errors(at(100, 60)), 0);
        QCOMPARE(errors(at(-5, 60)), 1);      // вне области
        QCOMPARE(errors(at(100, 200)), 1);
        QCOMPARE(errors(at(2, 60)), 1);       // ближе трёх шагов к краю
        QCOMPARE(errors(at(3, 60)), 0);
        QCOMPARE(errors(at(100, 21)), 1);     // на стенке
        QCOMPARE(errors(at(100, 23)), 1);     // в двух шагах
        QCOMPARE(errors(at(100, 24)), 0);     // в трёх
        QCOMPARE(errors(at(153, 20)), 0);
        QCOMPARE(errors(at(152, 20)), 1);
        QCOMPARE(insideForSensor(p, QPointF(-40, 60)), QPointF(3, 60));

        // Магнитная стенка — так же; поглотитель и вход рядом — только предупреждение.
        p.shapes[0].material = Material::Magnetic;
        QCOMPARE(errors(at(100, 23)), 1);
        p.shapes[0].material = Material::Absorber;
        QCOMPARE(errors(at(100, 23)), 0);
        QCOMPARE(sensorIssues(p, at(100, 23)).size(), 1);
        QCOMPARE(errors(at(100, 21)), 1);
        p.shapes[0].material = Material::Metal;
        Port port;
        port.id = 2;
        port.active = true;
        port.from = 30;
        port.to = 90;
        port.plane = 0.0;
        p.ports << port;
        p.ports[0].plane = 20.0;
        QCOMPARE(errors(at(22, 60)), 0);
        QCOMPARE(sensorIssues(p, at(22, 60)).size(), 1);
        p.timeMax = 0.3;                      // 90 мм/нс за 0,3 нс
        QCOMPARE(sensorIssues(p, at(180, 60)).size(), 1);
        p.timeMax = 10;

        // Дуга: вся внутри, частью снаружи, частью у стенки.
        Sensor arc = at(100, 60);
        arc.kind = Sensor::Kind::Arc;
        arc.r = 30;
        arc.fiMin = 0;
        arc.fiMax = 180;
        arc.fiStep = 1;
        QCOMPARE(sensorPoints(arc).size(), 181);
        QCOMPARE(errors(arc), 0);
        arc.r = 45;
        QCOMPARE(errors(arc), 2);             // и за краем, и у края
        arc.r = 30;
        arc.fiMax = 360;
        QCOMPARE(sensorPoints(arc).size(), 360);
        arc.r = 38;
        QVERIFY(errors(arc) >= 1);
        arc.fiStep = 0.01;
        QCOMPARE(errors(arc), 1);             // точек больше предела ядра

        // Линия идёт от стенки до стенки, но не за область.
        Sensor line = at(100, 21);
        line.kind = Sensor::Kind::Line;
        line.b = QPointF(100, 100);
        QCOMPARE(errors(line), 0);
        line.b = QPointF(100, 101);
        QCOMPARE(errors(line), 1);
        line.b = line.a;
        QCOMPARE(errors(line), 1);

        // Имя: латиница и без повторов; ошибка доходит до проверки задания.
        Sensor name = at(100, 60);
        name.id = p.nextSensorId();
        p.sensors << name;
        Sensor same = at(100, 70);
        same.id = p.nextSensorId();
        same.name = QStringLiteral("A");
        QCOMPARE(errors(same), 1);
        same.name = QStringLiteral("датчик");
        QCOMPARE(errors(same), 1);
        QCOMPARE(p.freshSensorName(Sensor::Kind::Point), QStringLiteral("s1"));
        p.sensors << same;
        QVERIFY(has(validate(p).errors, QStringLiteral("датчик «датчик»")));

        // X-ядро в среде — предупреждение.
        p.sensors.clear();
        p.kernel = Kernel::X;
        Shape slab = wall;
        slab.id = 3;
        slab.material = Material::Dielectric;
        slab.eps = 4;
        slab.yMin = 40;
        slab.yMax = 80;
        p.shapes << slab;
        QCOMPARE(sensorIssues(p, at(100, 60)).size(), 1);
        QVERIFY(!sensorIssues(p, at(100, 60)).first().error);
    }
};

QTEST_GUILESS_MAIN(TstTplDesigner)
#include "tst_tpldesigner.moc"

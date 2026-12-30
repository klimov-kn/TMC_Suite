/// @file tst_modeswitch.cpp
/// @brief Перевод задания между H- и X-модой: замены на чертеже, отказы и настоящие ядра — S-матрица обязана остаться прежней.
#include <QDir>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QtTest>

#include <complex>
#include <memory>

#include "TmcPowerBalance.h"

#include "tpl_designer/src/core/emitter.h"
#include "tpl_designer/src/core/lang.h"
#include "tpl_designer/src/core/modeswitch.h"
#include "tpl_designer/src/core/physics.h"
#include "tpl_designer/src/core/samples/sample.h"
#include "tpl_designer/src/core/taskfiles.h"
#include "tpl_designer/src/core/tplreader.h"

using namespace tpl;
using Complex = std::complex<double>;

namespace {

bool has(const QStringList &list, const QString &part)
{
    return std::any_of(list.begin(), list.end(), [&](const QString &t) { return t.contains(part); });
}

Shape rect(int id, Material m, double x0, double x1, double y0, double y1, double eps = 1.0)
{
    Shape s;
    s.id = id;
    s.name = QStringLiteral("b%1").arg(id);
    s.material = m;
    s.xMin = x0, s.xMax = x1, s.yMin = y0, s.yMax = y1;
    s.eps = eps;
    return s;
}

/// Волновод 23 мм по правилам H-моды; vertical — входы снизу и сверху.
Project guide(bool vertical = false)
{
    Project p;
    p.name = QStringLiteral("a");
    p.delta = 0.5;
    p.timeMax = 24;
    p.freqs = {8, 10};
    p.box = Box{0, 70, 0, 29};
    p.shapes = {rect(1, Material::Metal, 0, 70, 1, 3), rect(2, Material::Metal, 0, 70, 26, 28)};
    for (int i = 0; i < 2; ++i) {
        Port q;
        q.id = 7 + i;
        q.name = QStringLiteral("p%1").arg(i + 1);
        q.side = i ? PortSide::Right : PortSide::Left;
        q.from = 3;
        q.to = 26;
        q.active = i == 0;
        q.signal.shape = SignalShape::Expression;
        q.signal.ampExpr = QStringLiteral("1-exp(-(t/0.8)*(t/0.8))");
        p.ports << q;
    }
    p.output.sMatrixFile = p.output.signalFile = QStringLiteral("a");
    p.output.sMatrixTMin = 20;
    p.output.sMatrixTMax = 24;
    p.output.topology = false;
    if (vertical) {
        p.box = Box{0, 29, 0, 70};
        for (Shape &s : p.shapes)
            std::swap(s.xMin, s.yMin), std::swap(s.xMax, s.yMax);
        p.ports[0].side = PortSide::Bottom;
        p.ports[1].side = PortSide::Top;
    }
    return p;
}

/// Строки .s: частота -> S11, S21.
QMap<double, QPair<Complex, Complex>> readS(const QString &path)
{
    QMap<double, QPair<Complex, Complex>> out;
    const TmcMatrixFile m = TmcReadMatrixFile(path.toLocal8Bit().constData());
    for (size_t i = 0; i < m.freq.size(); ++i) // порядок в файле: S11, S12, S21, S22; у одного входа — только S11
        out[std::round(m.freq[i] / 1e6) / 1e3] = {m.s[i][0], m.s[i].size() > 2 ? Complex(m.s[i][2]) : Complex()};
    return out;
}

} // namespace

class TstModeSwitch : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { setEnglish(false); }

    void drawing()
    {
        Project p = guide();
        p.shapes << rect(25, Material::Dielectric, 30, 40, 3, 26, 2.5);
        Sensor s;
        s.id = kSensorIdBase + 1;
        s.name = QStringLiteral("s1");
        s.a = QPointF(20, 14);
        p.sensors << s;
        const ModeSwitch x = switchMode(p, 10);
        QVERIFY2(x.ok, qPrintable(x.refusal));
        QCOMPARE(int(x.scene), int(ModeScene::Waveguide));
        QCOMPARE(int(x.project.kernel), int(Kernel::X));
        QVERIFY(std::fabs(x.cutoff - 6.5172) < 1e-3);
        QCOMPARE(x.project.ports[0].to - x.project.ports[0].from, 10.0);
        QCOMPARE(int(x.project.ports[0].mode), int(PortMode::Plane));
        QVERIFY(std::fabs(x.project.ports[0].eps - (1 - std::pow(6.5172 / 8, 2))) < 1e-4);
        QCOMPARE(int(x.project.ports[0].epsTable.size()), 2);
        QCOMPARE(int(std::count_if(x.project.shapes.begin(), x.project.shapes.end(), [](const Shape &q) { return q.material == Material::Magnetic; })), 2);
        QVERIFY(x.project.sensors[0].a.y() > x.project.ports[0].from && x.project.sensors[0].a.y() < x.project.ports[0].to);
        QVERIFY(x.project.description.contains(QStringLiteral("Переведено из H-моды")));
        const Diagnostics d = validate(x.project);
        QVERIFY2(d.ok(), qPrintable(d.errors.join(QLatin1Char('\n'))));
        QVERIFY2(!has(d.warnings, QStringLiteral("AN-5")) && !has(d.warnings, QStringLiteral("не доходит")), qPrintable(d.warnings.join(QLatin1Char('\n'))));

        const ModeSwitch h = switchMode(x.project);
        QVERIFY2(h.ok, qPrintable(h.refusal));
        QCOMPARE(int(h.project.kernel), int(Kernel::H));
        QCOMPARE(h.wide, 23.0);
        QCOMPARE(int(h.project.shapes.size()), 3);
        const auto it = std::find_if(h.project.shapes.begin(), h.project.shapes.end(), [](const Shape &q) { return q.material == Material::Dielectric; });
        QVERIFY(it != h.project.shapes.end());
        QCOMPARE(it->eps, 2.5);
        QCOMPARE(it->xMin, 30.0);
        QCOMPARE(it->xMax, 40.0);
        QVERIFY(validate(h.project).ok());

        p.ports[0].signal.source = SignalSource::File; // все частоты сразу и диэлектрик: среда у каждой частоты своя
        QVERIFY(!switchMode(p).ok);
    }

    // Записанный .tpl читается и переводится обратно.
    void throughFile()
    {
        Project p = guide();
        p.shapes << rect(25, Material::Dielectric, 30, 40, 3, 26, 2.5);
        p.freqs = {8};
        const Project x = switchMode(p).project;
        const ReadResult r = readTplText(emitMono(x));
        QCOMPARE(int(r.project.kernel), int(Kernel::X));
        const ModeSwitch h = switchMode(r.project);
        QVERIFY2(h.ok, qPrintable(h.refusal));
        QCOMPARE(h.wide, 23.0);
    }

    void refusals()
    {
        Project p = guide();
        p.shapes << rect(25, Material::Metal, 30, 32, 3, 9);                       // диафрагма
        QCOMPARE(int(switchMode(p).scene), int(ModeScene::Complex));
        QVERIFY(switchMode(p).refusal.contains(QStringLiteral("не всё сечение")));
        p.shapes.last() = rect(25, Material::Dielectric, 30, 40, 3, 14, 2.5);      // вставка на половину
        QVERIFY(!switchMode(p).ok);
        p.shapes.removeLast();
        p.freqs = {6};                                                             // ниже отсечки
        QVERIFY(switchMode(p).refusal.contains(QStringLiteral("ниже критической")));
        p = guide();
        p.shapes[0].xMax = 40;                                                     // стенка кончается: открытый конец
        QCOMPARE(int(switchMode(p).scene), int(ModeScene::Antenna));
        const samples::Sample *horn = samples::find(QStringLiteral("horn_h"));
        for (const samples::Sample &s : samples::all()) {
            if (s.title.contains(QStringLiteral("рупор")))
                horn = &s;
        }
        QVERIFY(horn);
        QCOMPARE(int(switchMode(samples::make(*horn, samples::defaults(*horn)).project).scene), int(ModeScene::Antenna));
    }

    // Плоская волна на теле: металл тела меняет слово, стенки у входа — нет.
    void planeWaveBody()
    {
        Project p = guide();
        for (Shape &s : p.shapes)
            s.material = Material::Magnetic;
        for (Port &q : p.ports)
            q.mode = PortMode::Plane;
        p.shapes << rect(25, Material::Metal, 30, 40, 10, 16);
        const ModeSwitch x = switchMode(p);
        QVERIFY(x.ok);
        QCOMPARE(int(x.scene), int(ModeScene::PlaneWave));
        QCOMPARE(int(x.project.shapes[0].material), int(Material::Magnetic));
        QCOMPARE(int(x.project.shapes[2].material), int(Material::Magnetic));
        QVERIFY(has(x.notes, QStringLiteral("другая задача")));
        const ModeSwitch h = switchMode(x.project);
        QCOMPARE(int(h.project.shapes[2].material), int(Material::Metal));
        QCOMPARE(int(h.project.shapes[0].material), int(Material::Magnetic));
    }

    // Все готовые шаблоны: перевод не падает, а переведённое проходит проверку.
    void allSamples()
    {
        int done = 0;
        for (const samples::Sample &s : samples::all()) {
            const Project p = samples::make(s, samples::defaults(s)).project;
            if (qEnvironmentVariableIsSet("TMC_SAMPLES")) writeTask(qEnvironmentVariable("TMC_SAMPLES") + QLatin1Char('/') + s.id, p); // выгрузка шаблонов для сверки снаружи
            const ModeSwitch r = switchMode(p);
            QVERIFY2(r.ok != r.refusal.size() > 0, qPrintable(s.title));
            if (!r.ok)
                continue;
            ++done;
            const Diagnostics was = validate(p), now = validate(r.project);
            QVERIFY2(!was.ok() || now.ok(), qPrintable(s.title + QStringLiteral(": ") + now.errors.join(QLatin1Char('\n'))));
        }
        QVERIFY(done > 3);
    }

    // Настоящие ядра: H, X и снова H дают одну S-матрицу; вертикальный волновод и закоротка — тоже.
    void kernelsAgree()
    {
        struct Case { QString name; Project p; double exact8; };
        QVector<Case> cases;
        Project a = guide();
        a.shapes << rect(25, Material::Dielectric, 30, 40, 3, 26, 2.5);
        cases << Case{QStringLiteral("вставка"), a, 0.5891};
        cases << Case{QStringLiteral("пустой"), guide(), 0.0};
        Project v = guide(true);
        v.shapes << rect(25, Material::Dielectric, 3, 26, 30, 40, 2.5);
        cases << Case{QStringLiteral("вертикальный"), v, 0.5891};
        Project s = guide();
        s.shapes << rect(25, Material::Dielectric, 30, 40, 3, 26, 2.5) << rect(26, Material::Metal, 50, 52, 3, 26);
        s.ports.removeLast();
        cases << Case{QStringLiteral("закоротка"), s, 1.0};

        QTemporaryDir dir;
        if (qEnvironmentVariableIsSet("TMC_KEEP")) dir.setAutoRemove(false), qInfo("%s", qPrintable(dir.path()));
        std::vector<std::unique_ptr<QProcess>> runs;
        QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
        e.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        for (int i = 0; i < cases.size(); ++i) {
            const ModeSwitch x = switchMode(cases[i].p, 10);
            QVERIFY2(x.ok, qPrintable(cases[i].name + x.refusal));
            const ModeSwitch h = switchMode(x.project);
            QVERIFY2(h.ok, qPrintable(cases[i].name + h.refusal));
            const Project all[3] = {cases[i].p, x.project, h.project};
            for (int k = 0; k < 3; ++k) {
                const QString d = dir.filePath(QStringLiteral("%1_%2").arg(i).arg(k));
                QVERIFY(writeTask(d, all[k]).ok);
                runs.push_back(std::make_unique<QProcess>());
                runs.back()->setProcessEnvironment(e);
                runs.back()->setWorkingDirectory(d);
                runs.back()->start(QStringLiteral(TMC_KERNEL_DIR "/planarrt_%1" TMC_EXE).arg(k == 1 ? 'x' : 'h'), {QStringLiteral("a.tpl"), QStringLiteral("/Arb"), QStringLiteral("/CPU")});
                if (runs.size() % 6 == 0) {
                    for (auto &r : runs)
                        QVERIFY(r->state() == QProcess::NotRunning || r->waitForFinished(60000));
                }
            }
        }
        for (auto &r : runs)
            QVERIFY(r->state() == QProcess::NotRunning || r->waitForFinished(60000));
        for (int i = 0; i < cases.size(); ++i) {
            const auto h = readS(dir.filePath(QStringLiteral("%1_0/a.s").arg(i))), x = readS(dir.filePath(QStringLiteral("%1_1/a.s").arg(i))),
                       b = readS(dir.filePath(QStringLiteral("%1_2/a.s").arg(i)));
            QCOMPARE(int(h.size()), 2);
            QCOMPARE(int(x.size()), 2);
            QCOMPARE(int(b.size()), 2);
            for (double f : {8.0, 10.0}) {
                const double dx = std::max(std::abs(h[f].first - x[f].first), std::abs(h[f].second - x[f].second));
                const double db = std::max(std::abs(h[f].first - b[f].first), std::abs(h[f].second - b[f].second));
                qInfo("%s, %g ГГц: |S11| H %.4f, X %.4f; разница S H-X %.4f, H-обратно %.1e", qPrintable(cases[i].name), f, std::abs(h[f].first), std::abs(x[f].first), dx, db);
                QVERIFY2(dx < 0.01 && db < 1e-5, qPrintable(cases[i].name));
            }
            QVERIFY2(std::fabs(std::abs(h[8.0].first) - cases[i].exact8) < 2e-3 && std::fabs(std::abs(x[8.0].first) - cases[i].exact8) < 2e-3, qPrintable(cases[i].name));
        }
    }

    // Плоская волна в канале: стенки и среды шаблонов стоят так, что энергия сходится (seatWalls).
    void templateEnergy()
    {
        struct Case { const char *id; double s11; };
        const Case cases[] = {{"ms_line", 0.0}, {"ms_openend", 1.0}, {"ms_bend", -1}, {"med_slab", -1}};
        QTemporaryDir dir;
        std::vector<std::unique_ptr<QProcess>> runs;
        QProcessEnvironment e = QProcessEnvironment::systemEnvironment();
        e.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"));
        for (const Case &c : cases) {
            const samples::Sample *s = samples::find(QLatin1String(c.id));
            Project p = samples::make(*s, samples::defaults(*s)).project;
            p.freqs = {p.freqs.first(), p.freqs.last()};
            p.name = p.output.sMatrixFile = QStringLiteral("a");
            p.output.topology = false;
            const Diagnostics check = validate(p);
            QVERIFY2(!has(check.warnings, QStringLiteral("ломаная")), c.id);      // верхний вход с ломаными верен: замечание только о нижнем крае
            QVERIFY2(!has(check.warnings, QStringLiteral("а нужно на")), c.id);
            const QString d = dir.filePath(QLatin1String(c.id));
            QVERIFY(writeTask(d, p).ok);
            runs.push_back(std::make_unique<QProcess>());
            runs.back()->setProcessEnvironment(e);
            runs.back()->setWorkingDirectory(d);
            runs.back()->start(QStringLiteral(TMC_KERNEL_DIR "/planarrt_h" TMC_EXE), {QStringLiteral("a.tpl"), QStringLiteral("/Arb"), QStringLiteral("/CPU")});
        }
        for (auto &r : runs)
            QVERIFY(r->state() == QProcess::NotRunning || r->waitForFinished(60000));
        for (const Case &c : cases) {
            const auto s = readS(dir.filePath(QLatin1String(c.id) + QStringLiteral("/a.s")));
            QCOMPARE(int(s.size()), 2);
            for (const auto &v : s) {
                const double sum = std::norm(v.first) + std::norm(v.second);
                QVERIFY2(std::fabs(sum - 1) < 5e-4, qPrintable(QStringLiteral("%1: %2").arg(QLatin1String(c.id)).arg(sum)));
                QVERIFY2(c.s11 < 0 || std::fabs(std::abs(v.first) - c.s11) < 1e-3, c.id);
            }
        }
    }

    // Стенка у входа не на своём месте — замечание с верной координатой.
    void wallWarning()
    {
        Project p = guide();
        for (Shape &s : p.shapes)
            s.material = Material::Magnetic;
        for (Port &q : p.ports)
            q.mode = PortMode::Plane;
        QVERIFY(has(validate(p).warnings, QStringLiteral("стоит на 3 мм, а нужно на 2.5 мм")));
        p.shapes[0].yMax = 2.5;
        QVERIFY(!has(validate(p).warnings, QStringLiteral("а нужно на")));
        p.ports[1].to = 12;                                                         // входы разной ширины: |S21| с ошибкой ядра
        QVERIFY(has(validate(p).warnings, QStringLiteral("разной ширины")));
    }
};

QTEST_GUILESS_MAIN(TstModeSwitch)
#include "tst_modeswitch.moc"

/// @file tst_focus.cpp
/// @brief Сложение импульсов: задержки по геометрии и по записям, сдвиг сигнала, окно TPL Designer.
#include "cp1251.h"
#include "emitter.h"
#include "focus.h"
#include "focuswindow.h"
#include "lang.h"
#include "taskfiles.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>

using namespace tpl;

namespace {

constexpr double kLight = 299.792458;
constexpr double kPi = 3.14159265358979323846;

/// Задание с входами на левой границе: середины `y`, гауссов импульс 6 ГГц.
Project array(const QVector<double> &y)
{
    Project p;
    p.name = "horns";
    p.box = {0, 1200, 0, 1200};
    p.delta = 2;
    p.timeMax = 7;
    p.freqs = {6.0};
    for (int i = 0; i < y.size(); ++i) {
        Port q;
        q.id = i + 1;
        q.name = QString("in%1").arg(i + 1);
        q.from = y[i] - 20;
        q.to = y[i] + 20;
        q.active = true;
        q.signal.shape = SignalShape::Gaussian;
        q.signal.center = 0.6;
        q.signal.duration = 0.25;
        p.ports << q;
    }
    Sensor s;
    s.id = kSensorIdBase;
    s.name = "corner";
    s.a = {1050, 1050};
    p.sensors << s;
    return p;
}

/// Сигнал входа так, как его считает ядро: Amp(t)·sin(2πft − Faza).
double radiated(const Signal &s, double t, double f)
{
    const double x = (t - s.center) / s.duration;
    return s.amplitude * std::exp(-x * x) * std::sin(2 * kPi * f * t - s.phase);
}

FocusWave wave(const Signal &s, double way, double level = 1)
{
    FocusWave w;
    w.dt = 0.0047;
    for (int i = 0; i < 1500; ++i)
        w.a.push_back(level * radiated(s, i * w.dt - way, 6));
    return w;
}

} // namespace

class TestFocus : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        static QTemporaryDir dir;
        qputenv("APPDATA", dir.path().toLocal8Bit());
        setEnglish(true);
    }

    /// Любое число входов, промежутки неравные: пути с задержками равны.
    void geometryForAnyArray()
    {
        for (const QVector<double> &y : {QVector<double>{300, 700}, {200, 320, 480, 600, 790}, {60, 130, 200, 290, 370, 460, 540, 700, 850, 1100}}) {
            const Project p = array(y);
            const QVector<int> ports = focusPorts(p);
            QCOMPARE(ports.size(), y.size());
            const QVector<double> d = pointDelays(p, ports, {1050, 1050});
            const double total = std::hypot(1050, 1050 - y[0]) / kLight + d[0];
            for (int i = 0; i < y.size(); ++i) {
                QVERIFY(d[i] >= 0);
                QVERIFY(std::fabs(std::hypot(1050, 1050 - y[i]) / kLight + d[i] - total) < 1e-12);
            }
            QCOMPARE(*std::min_element(d.begin(), d.end()), 0.0);
            // Луч: задержка линейна по положению, а не по номеру.
            const QVector<double> b = beamDelays(p, ports, 30);
            for (int i = 1; i < y.size(); ++i)
                QVERIFY(std::fabs(b[i] - b[0] - (y[i] - y[0]) * 0.5 / kLight) < 1e-12);
        }
    }

    /// Сдвигается весь сигнал, а не только центр огибающей.
    void delayMovesCarrierToo()
    {
        Signal s;
        s.shape = SignalShape::Gaussian;
        s.center = 0.6;
        s.duration = 0.25;
        s.phase = 0.4;
        Signal d = s;
        QVERIFY(delaySignal(&d, 0.777, 6));
        for (double t = 0; t < 3; t += 0.013)
            QVERIFY(std::fabs(radiated(d, t + 0.777, 6) - radiated(s, t, 6)) < 1e-9);
        s.shape = SignalShape::Expression;
        QVERIFY(!delaySignal(&s, 0.1, 6));
        Signal f;
        f.source = SignalSource::File;
        f.wave.start = 0.2;
        QVERIFY(delaySignal(&f, 0.3, 6));
        QCOMPARE(f.wave.start, 0.5);
    }

    void delaysDoNotAccumulate()
    {
        Project p = array({200, 320, 480, 600, 790});
        const QVector<int> ports = focusPorts(p);
        const QVector<double> d = pointDelays(p, ports, {1050, 1050});
        QCOMPARE(applyDelays(&p, ports, d, {1, 0.5, 1, 1, 1}), QString());
        const Project once = p;
        QCOMPARE(once.ports[1].signal.amplitude, 0.5);
        QCOMPARE(applyDelays(&p, ports, d, {1, 0.5, 1, 1, 1}), QString());
        QCOMPARE(emitMono(p), emitMono(once));
        // Предварительный расчёт — без задержек, входы по одному, файл у каждого свой.
        QString error;
        const Project pre = preliminaryProject(p, ports, &error);
        QVERIFY(error.isEmpty() && pre.exciters == ports && pre.stepCount() == 5);
        for (const Port &q : pre.ports)
            QCOMPARE(q.signal.center, 0.6);
        QCOMPARE(preliminaryFile(p, 2, "corner"), QString("horns_pre_p2_corner.sns"));
        QVERIFY(emitMono(pre).contains("FILE horns_pre_p2;"));
        QCOMPARE(emitMono(pre), emitMono(preliminaryProject(array({200, 320, 480, 600, 790}), ports, &error)));
        p.freqs = {5, 6};
        preliminaryProject(p, ports, &error);
        QVERIFY(!error.isEmpty());
    }

    /// Задержки по записям: сумма в пике равна сумме пиков.
    void measuredDelaysSumInPhase()
    {
        Signal s = array({100}).ports[0].signal;
        const QVector<double> way{2.013, 1.771, 1.507, 2.4401, 0.9333, 1.6};
        const QVector<double> level{1, 0.8, 0.5, 0.9, 0.7, 0.3};
        QVector<FocusWave> w;
        double limit = 0;
        for (int i = 0; i < way.size(); ++i) {
            w << wave(s, way[i], level[i]);
            limit += focusPeak(w.last());
        }
        const FocusTimes t = measuredDelays(w);
        for (int i = 0; i < way.size(); ++i)
            QVERIFY2(std::fabs(t.delay[i] - (2.4401 - way[i])) < 5e-4, qPrintable(QString("%1 %2").arg(i).arg(t.delay[i])));
        QVERIFY(focusPeak(superpose(w, t.delay)) > 0.995 * limit);
        QVERIFY(focusPeak(superpose(w, QVector<double>(6, 0.0))) < 0.7 * limit);
        // Сдвиг в сумме — то же, что задержанный сигнал входа.
        Signal d = s;
        delaySignal(&d, 0.3131, 6);
        const FocusWave a = superpose({w[0]}, {0.3131}), b = wave(d, way[0]);
        for (size_t i = 0; i < a.a.size(); ++i)
            QVERIFY(std::fabs(a.a[i] - b.a[i]) < 2e-3);
    }

    /// Настоящее ядро: предсказанная сумма совпадает с расчётом всех входов вместе, импульсы складываются в точке.
    void kernelConfirmsSum_data()
    {
        QTest::addColumn<bool>("x");
        QTest::addColumn<QVector<double>>("y");
        const QVector<double> five{60, 150, 270, 340, 500};     // промежутки 90, 120, 70, 160 мм
        QTest::newRow("H, 5 ports") << false << five;
        QTest::newRow("X, 5 ports") << true << five;
        QTest::newRow("H, 2 ports") << false << QVector<double>{100, 430};
        QTest::newRow("H, 10 ports") << false << QVector<double>{40, 90, 150, 200, 250, 310, 360, 415, 470, 540};
    }
    void kernelConfirmsSum()
    {
        QFETCH(bool, x);
        QFETCH(QVector<double>, y);
        const QString kernel = QStandardPaths::findExecutable(x ? "planarrt_x" : "planarrt_h", {QStringLiteral(TMC_KERNEL_DIR)});
        if (kernel.isEmpty())
            QSKIP("the kernel is not built");
        const Material wall = x ? Material::Magnetic : Material::Metal;
        QTemporaryDir dir;
        Project p = array(y);
        const int count = int(y.size());
        p.box = {0, 700, 0, 600};
        p.kernel = x ? Kernel::X : Kernel::H;
        p.timeMax = 5;
        p.sensors[0].a = {600, 480};
        for (const auto &[name, place] : {std::pair<QString, QPointF>{"front", {640, 300}}, {"low", {560, 60}}}) {
            Sensor s = p.sensors[0];
            s.id = p.sensors.last().id + 1;
            s.name = name;
            s.a = place;
            p.sensors << s;
        }
        // Стенки-волноводы у входов и поглотитель вокруг: рупора здесь не нужны.
        const auto rect = [&](Material m, double x0, double x1, double y0, double y1) {
            Shape s;
            s.id = p.nextFreeId();
            s.material = m;
            s.xMin = x0;
            s.xMax = x1;
            s.yMin = y0;
            s.yMax = y1;
            p.shapes << s;
        };
        double edge = 0;
        for (const Port &q : array(y).ports) {
            rect(wall, 0, 60, q.from - 2, q.from);
            rect(wall, 0, 60, q.to, q.to + 2);
            rect(Material::Absorber, 0, 8, edge, q.from - 2);
            edge = q.to + 2;
        }
        rect(Material::Absorber, 0, 8, edge, 600);
        rect(Material::Absorber, 0, 700, 0, 8);
        rect(Material::Absorber, 0, 700, 592, 600);
        rect(Material::Absorber, 692, 700, 0, 600);
        const auto run = [&](const Project &t) {
            const Diagnostics d = validate(t);
            const WriteResult w = d.ok() ? writeTask(dir.path(), t) : WriteResult{};
            if (!w.ok)
                return d.errors.join("; ") + w.error;
            QProcess k;
            k.setWorkingDirectory(dir.path());
            k.start(kernel, {dir.filePath(t.name + ".tpl"), "/Arb"});
            return k.waitForFinished(100000) && k.exitCode() == 0 ? QString() : QString::fromLocal8Bit(k.readAll()) + " exit " + QString::number(k.exitCode());
        };
        const QVector<int> ports = focusPorts(p);
        QString error;
        const Project pre = preliminaryProject(p, ports, &error);
        QCOMPARE(error, QString());
        QCOMPARE(run(pre), QString());
        QVector<FocusWave> waves;
        double limit = 0;
        for (int id : ports) {
            FocusWave w;
            QVERIFY(readFocusWave(dir.filePath(preliminaryFile(p, id, "corner")), &w));
            limit += focusPeak(w);
            waves << w;
        }
        const FocusTimes t = measuredDelays(waves);
        const QVector<double> geometry = pointDelays(p, ports, p.sensors[0].a, 60);
        for (int i = 0; i < count; ++i)
            qInfo("port %d: arrival %.4f, delay by run %.4f, by geometry %.4f ns", i + 1, t.arrival[i], t.delay[i], geometry[i]);
        double peak[2];
        for (int k = 0; k < 2; ++k) {
            Project q = p;
            q.name = q.output.signalFile = k ? "focused" : "together";
            q.output.sMatrix = q.output.topology = false;
            QCOMPARE(applyDelays(&q, ports, k ? t.delay : QVector<double>(count, 0.0)), QString());
            QCOMPARE(run(q), QString());
            FocusWave actual;
            QVERIFY(readFocusWave(dir.filePath(q.name + "_corner.sns"), &actual));
            const FocusWave sum = superpose(waves, k ? t.delay : QVector<double>(count, 0.0));
            peak[k] = focusPeak(actual);
            double worst = 0;
            for (size_t i = 0; i < actual.a.size(); ++i) {
                const long j = std::lround((actual.t0 + double(i) * actual.dt - sum.t0) / sum.dt);
                if (j >= 0 && j < long(sum.a.size()))
                    worst = std::max(worst, std::fabs(actual.a[i] - sum.a[size_t(j)]));
            }
            qInfo("%s: peak %.5f V/m, predicted %.5f, limit %.5f, largest difference %.2g", qPrintable(q.name), peak[k], focusPeak(sum), limit, worst);
            QVERIFY(worst < 0.01 * peak[k]);
        }
        // X-ядро: E лежит в плоскости, и направления E у волн с разных сторон различаются — предел немного недостижим.
        QVERIFY(peak[1] > (x ? 0.95 : 0.97) * limit && peak[1] > 1.3 * peak[0]);
        if (count != 5)
            return;
        // Одно задание, у каждого датчика свой шаг: в каждом импульсы складываются у своего датчика.
        QVector<FocusStep> steps;
        QVector<QVector<FocusWave>> all;
        for (const Sensor &s : p.sensors) {
            QVector<FocusWave> w(count);
            for (int i = 0; i < count; ++i)
                QVERIFY(readFocusWave(dir.filePath(preliminaryFile(p, ports[i], s.name)), &w[i]));
            steps << FocusStep{s.id, measuredDelays(w).delay};
            all << w;
        }
        QMap<QString, QByteArray> files;
        // Поля здесь не нужны, а расчёт с ними дольше.
        const QString text = stepsTask(p, ports, steps, {}, &files, &error).remove(QRegularExpression(" *FIELDS;[^\n]*\n"));
        QCOMPARE(error, QString());
        QCOMPARE(text.count("#STEP"), 3);
        QCOMPARE(text.count("#EOF"), 1);
        QCOMPARE(text.count(QRegularExpression("SENSOR [a-z]+;")), 3);
        QVERIFY(writeCp1251File(dir.filePath("steps.tpl"), text));
        QProcess k;
        k.setWorkingDirectory(dir.path());
        k.start(kernel, {dir.filePath("steps.tpl"), "/Arb"});
        QVERIFY(k.waitForFinished(100000));
        QCOMPARE(k.exitCode(), 0);
        for (int i = 0; i < steps.size(); ++i) {
            FocusWave actual;
            QVERIFY(readFocusWave(dir.filePath(stepName(p, p.sensors[i].name) + "_" + p.sensors[i].name + ".sns"), &actual));
            const double got = focusPeak(actual), want = focusPeak(superpose(all[i], steps[i].delays));
            qInfo("step %d (%s): peak %.4f V/m, predicted %.4f", i + 1, qPrintable(p.sensors[i].name), got, want);
            QVERIFY(std::fabs(got - want) < 0.005 * want);
        }
    }

    void windowAppliesDelays()
    {
        QTemporaryDir dir;
        const Project p = array({200, 320, 480});
        QString error;
        const Project pre = preliminaryProject(p, focusPorts(p), &error);
        const auto put = [&](const QString &name, const QByteArray &text) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(text) > 0);
        };
        {
            FocusWindow w(p, dir.path(), nullptr);
            QVERIFY(!w.findChild<QPushButton *>("focusApply")->isEnabled());
            QVERIFY(w.note().contains("button 1"));
            w.findChild<QComboBox *>("focusMethod")->setCurrentIndex(1);
            QVERIFY(w.findChild<QPushButton *>("focusApply")->isEnabled());
            QCOMPARE(w.delays().size(), 3);
        }
        put("horns_pre.tpl", emitMono(pre).toLatin1());
        for (int i = 0; i < 3; ++i) {
            QByteArray t = "TMC sensor data file, format 1\n!NAME corner\n!KIND POINT\n!KERNEL H\n!SHOW \n!FREQ 6e9\n!DELTA 0.002\n!DT 4.7e-12\n!SCALE 1\n!LONGUNIT mm 0.001\n!TIMEUNIT ns 1e-9\n"
                           "!P 1.05 1.05 0 1 0 0\n!DATA nT t[s] U SX SY\n";
            const FocusWave w = wave(p.ports[0].signal, 1.5 + 0.21 * i);
            for (int k = 0; k < 1500; ++k)
                t += QByteArray::number(k) + ' ' + QByteArray::number(k * 4.7e-12, 'g', 12) + ' ' + QByteArray::number(w.a[size_t(k)], 'g', 10) + " 0 0\n";
            put(preliminaryFile(p, i + 1, "corner"), t);
        }
        FocusWindow w(p, dir.path(), nullptr);
        w.show();
        QVERIFY2(std::isfinite(w.delays()[0]), qPrintable(w.note()));
        QVERIFY(std::fabs(w.delays()[0] - 0.42) < 1e-3 && std::fabs(w.delays()[2]) < 1e-3);
        QCOMPARE(w.plot()->series().size(), 2);         // сумма с задержками и без них
        QCOMPARE(w.inputs()->series().size(), 3);       // импульс каждого входа — на своей дорожке
        QVERIFY(w.inputs()->lanes());
        // С задержками импульсы приходят вместе, без задержек — в разное время.
        const auto top = [&](int i) {
            const PlotSeries s = w.inputs()->series()[i];
            return s.x[size_t(std::max_element(s.y.begin(), s.y.end()) - s.y.begin())];
        };
        QVERIFY(std::fabs(top(0) - top(2)) < 0.01);
        w.findChild<QComboBox *>("focusMethod")->setCurrentIndex(0);
        QVERIFY(std::fabs(top(2) - top(0) - 0.42) < 0.01);
        w.findChild<QComboBox *>("focusMethod")->setCurrentIndex(2);
        QTableWidget *t = w.findChild<QTableWidget *>("focusTable");
        QCOMPARE(t->rowCount(), 3);
        t->item(1, 2)->setText("0.5");
        QTRY_VERIFY2(w.findChild<QLabel *>("focusResult")->text().contains(QRegularExpression(QString::fromUtf8("×2\\.(49|50) of the strongest port"))), qPrintable(w.findChild<QLabel *>("focusResult")->text()));
        QSignalSpy applied(&w, &FocusWindow::applied);
        w.findChild<QPushButton *>("focusApply")->click();
        QCOMPARE(applied.count(), 1);
        const Project out = applied[0][0].value<Project>();
        // Главное окно возвращает задание; сообщение остаётся до следующего действия.
        w.setProject(out, dir.path());
        QTest::qWait(600);
        QVERIFY2(w.note().contains("The delays for sensor corner are written"), qPrintable(w.note()));
        QVERIFY(std::fabs(w.delays()[0] - 0.42) < 1e-3);
        QCOMPARE(out.ports[1].signal.amplitude, 0.5);
        QVERIFY(std::fabs(out.ports[0].signal.center - 1.02) < 1e-3);
        // Задержка, введённая в таблице, — способ «Вручную».
        t->item(0, 7)->setText("0.3");
        QTRY_COMPARE(w.findChild<QComboBox *>("focusMethod")->currentIndex(), 3);
        QCOMPARE(w.delays()[0], 0.3);
        QVERIFY(std::fabs(w.delays()[1] - 0.21) < 1e-3);
        w.findChild<QComboBox *>("focusMethod")->setCurrentIndex(2);
        // Датчик передвинули полем X: главное окно получает задание, прежние записи не годятся.
        QCOMPARE(w.findChild<QDoubleSpinBox *>("focusX")->value(), 1050.0);
        applied.clear();
        w.findChild<QDoubleSpinBox *>("focusX")->setValue(1000);
        QCOMPARE(applied.count(), 1);
        QCOMPARE(applied[0][0].value<Project>().sensors[0].a.x(), 1000.0);
        QTRY_VERIFY(std::isnan(w.delays()[0]));
        // Другой датчик — поля X и Y показывают его место.
        Project two = p;
        two.sensors << p.sensors[0];
        two.sensors[1].id++;
        two.sensors[1].name = "front";
        two.sensors[1].a = {900, 500};
        FocusWindow s(two, dir.path(), nullptr);
        QSignalSpy silent(&s, &FocusWindow::applied);
        s.findChild<QComboBox *>("focusTarget")->setCurrentIndex(1);
        QCOMPARE(s.findChild<QDoubleSpinBox *>("focusX")->value(), 900.0);
        QCOMPARE(s.findChild<QDoubleSpinBox *>("focusY")->value(), 500.0);
        QCOMPARE(silent.count(), 0);
        // Язык сменили: в задании другие комментарии, записи прежние.
        setEnglish(false);
        FocusWindow ru(p, dir.path(), nullptr);
        setEnglish(true);
        QVERIFY(std::isfinite(ru.delays()[0]));
        // Геометрия изменилась — прежние записи не годятся.
        Project moved = p;
        moved.ports[0].from += 2;
        FocusWindow m(moved, dir.path(), nullptr);
        QVERIFY(m.note().contains("has changed") && std::isnan(m.delays()[0]));
    }
};

Q_DECLARE_METATYPE(tpl::Project)
QTEST_MAIN(TestFocus)
#include "tst_focus.moc"

// Проверки обработки датчиков поля (sensortools): чтение .sns и показатели на сигналах с известным ответом.
#include <QtTest>

#include "sensortools.h"

using namespace tmcsens;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDt = 2e-12;

/// Радиоимпульс: гауссова огибающая с полувысотой `width` и максимумом в `t0`.
Values burst(int n, double t0, double width, double f, double amp = 1, double phase = 0)
{
    Values u(n);
    for (int i = 0; i < n; ++i) {
        const double x = (i * kDt - t0) / width;
        u[i] = amp * std::exp(-4 * std::log(2.0) * x * x) * std::cos(2 * kPi * f * (i * kDt - t0) + phase);
    }
    return u;
}

Values times(int n, double t0 = 0)
{
    Values t(n);
    for (int i = 0; i < n; ++i)
        t[i] = t0 + i * kDt;
    return t;
}

/// Файл датчика-точки с плоской волной вдоль +X или -X на сетке ядра (точное решение схемы — разности соседей).
Sensor planeWave(bool xKernel, int direction, int pieces)
{
    const double delta = 1e-3, c = 299792458, dt = delta / c / std::sqrt(2.0), w = 2 * kPi * 6e9;
    // Дисперсия схемы: cos(w dt) = 1 - (1 - cos(k delta))/2.
    const double k = std::acos(1 - 2 * (1 - std::cos(w * dt))) / delta;
    QByteArray text = "TMC sensor data file, format 1\n!NAME z\n!KIND POINT\n!KERNEL " + QByteArray(xKernel ? "X" : "H")
                      + "\n!SHOW E,H\n!FREQ 6e9\n!DELTA 0.001\n!DT " + QByteArray::number(dt, 'g', 17) + "\n!SCALE 2\n!LONGUNIT mm 0.001\n"
                        "!TIMEUNIT ns 1e-9\n!P 0.1 0.03 0 1 0 0\n!DATA nT t[s] U SX SY\n";
    double sx = 0;
    const auto u = [&](double x, int n) {
        const double t = n * dt - direction * x * k / w;   // фаза волны
        return t <= 0 ? 0.0 : std::sin(w * t) * (1 - std::exp(-std::pow(t * 6e9 / 2, 2)));
    };
    for (int n = 0; n < 3000; ++n) {
        sx += u(delta, n) - u(-delta, n);
        text += QByteArray::number(n) + " " + QByteArray::number(n * dt, 'g', 12) + " " + QByteArray::number(u(0, n), 'g', 10) + " "
                + QByteArray::number(sx, 'g', 12) + " 0\n";
    }
    Sensor s;
    for (int i = 0; i < pieces; ++i) {
        const qsizetype a = text.size() * i / pieces, b = text.size() * (i + 1) / pieces;
        s.feed(text.constData() + a, size_t(b - a));
    }
    return s;
}

double rms(const Values &v, size_t from)
{
    double w = 0;
    for (size_t i = from; i < v.size(); ++i)
        w += v[i] * v[i];
    return std::sqrt(w / double(v.size() - from));
}

} // namespace

class TestSensorTools : public QObject
{
    Q_OBJECT
private slots:
    void readsInPieces();
    void rejectsForeignFile();
    void planeWaveImpedance();
    void splitsForwardAndBackward();
    void pulseNumbers();
    void arrivalsOfEchoes();
    void matchFindsDelayAndSign();
    void bandOfPulse();
    void transferOfDelayLine();
    void instantFrequencyOfChirp();
    void instantPhaseOfBurst();
    void principalAxis();
    void arcProfileOrder();
    void phaseCentreOfArc();
    void tablesKeepPeaks();
    void readsPorts();
};

void TestSensorTools::readsInPieces()
{
    const Sensor one = planeWave(false, 1, 1), many = planeWave(false, 1, 1237);
    QVERIFY(one.valid() && many.valid());
    QCOMPARE(one.t.size(), size_t(3000));
    QCOMPARE(many.t, one.t);
    QCOMPARE(many.column[1], one.column[1]);
    QCOMPARE(one.name, std::string("z"));
    QCOMPARE(one.show, std::string("E,H"));
    QCOMPARE(one.places.size(), size_t(1));
}

void TestSensorTools::rejectsForeignFile()
{
    Sensor s;
    const char text[] = "something else\n!NAME z\n!DATA\n1 2 3\n";
    s.feed(text, sizeof text - 1);
    QVERIFY(!s.valid());
    QVERIFY(s.t.empty());
    // недописанная и испорченная строки пропускаются
    Sensor q = planeWave(false, 1, 1);
    const char bad[] = "3000 9.9e-9 0.5\n3001 1.0e-8 0.5 0.1 0.2\n3002 1.1e-8 0.";
    q.feed(bad, sizeof bad - 1);
    QCOMPARE(q.t.size(), size_t(3001));
}

void TestSensorTools::planeWaveImpedance()
{
    for (const bool x : {false, true}) {
        for (const int direction : {1, -1}) {
            const Field f = field(planeWave(x, direction, 1), 3);
            const Values &e = x ? f.ey : f.ez, &h = x ? f.hz : f.hy;
            const double er = rms(e, 1500), hr = rms(h, 1500);
            QVERIFY2(std::fabs(er / hr / TMC_SENSOR_Z0 - 1) < 0.01, qPrintable(QString::number(er / hr)));
            const double amp = (x ? hr * TMC_SENSOR_Z0 : er) * std::sqrt(2.0);
            QVERIFY(std::fabs(amp / 6 - 1) < 0.01);   // SCALE 2, амплитуда входа 3
            double density = 0;
            const double angle = flowAngle(f, &density);
            QVERIFY2(std::fabs(std::fabs(angle) - (direction > 0 ? 0 : 180)) < 1e-6, qPrintable(QString::number(angle)));
            QVERIFY(density > 0);
            // S = E x H в каждой точке
            for (size_t i = 0; i < f.t.size(); i += 97)
                QVERIFY(std::fabs(f.sx[i] - (f.ey[i] * f.hz[i] - f.ez[i] * f.hy[i])) <= 1e-12 * (1 + std::fabs(f.sx[i])));
        }
    }
}

void TestSensorTools::splitsForwardAndBackward()
{
    for (const bool x : {false, true}) {
        Values a, b;
        split(field(planeWave(x, 1, 1)), 0, a, b);
        QVERIFY2(rms(b, 1500) < 0.01 * rms(a, 1500), qPrintable(QString::number(rms(b, 1500) / rms(a, 1500))));
        split(field(planeWave(x, -1, 1)), 0, a, b);
        QVERIFY(rms(a, 1500) < 0.01 * rms(b, 1500));
        split(field(planeWave(x, -1, 1)), 180, a, b);
        QVERIFY(rms(b, 1500) < 0.01 * rms(a, 1500));
    }
}

void TestSensorTools::pulseNumbers()
{
    const int n = 4000;
    const Pulse p = pulse(times(n, 1e-9), burst(n, 3e-9, 0.5e-9, 10e9, 7), kDt);
    QVERIFY(std::fabs(p.peak - 7) < 1e-3);
    QVERIFY(std::fabs(p.top - 7) < 1e-3);
    QVERIFY(std::fabs(p.topTime - 4e-9) < 2 * kDt);
    QVERIFY(std::fabs(p.centroid - 4e-9) < 1e-12);
    QVERIFY2(std::fabs(p.width / 0.5e-9 - 1) < 0.005, qPrintable(QString::number(p.width)));
    // exp(-4 ln2 x^2) = 0,1 и 0,9
    const double x10 = std::sqrt(std::log(10.0) / 4 / std::log(2.0)), x90 = std::sqrt(std::log(1 / 0.9) / 4 / std::log(2.0));
    QVERIFY(std::fabs(p.arrival - (4e-9 - x10 * 0.5e-9)) < 2e-12);
    QVERIFY(std::fabs(p.rise / ((x10 - x90) * 0.5e-9) - 1) < 0.01);
    const double energy = 49 * 0.5 * 0.5e-9 * std::sqrt(kPi / 8 / std::log(2.0));
    QVERIFY(std::fabs(p.energy / energy - 1) < 1e-3);
    QVERIFY(std::fabs(p.centre / 10e9 - 1) < 1e-3);
    // спектр импульса: exp(-(pi f T)^2/(4 ln2)); -10 дБ по амплитуде
    const double half = std::sqrt(0.5 * std::log(10.0) * 4 * std::log(2.0)) / kPi / 0.5e-9;
    QVERIFY2(std::fabs((p.high - p.low) / (2 * half) - 1) < 0.01, qPrintable(QString::number(p.high - p.low)));
    QVERIFY(p.tail < 1e-6);
    const Pulse zero = pulse(times(100), Values(100, 0.0), kDt);
    QVERIFY(std::isnan(zero.peak) && std::isnan(zero.width));
}

void TestSensorTools::arrivalsOfEchoes()
{
    const int n = 6000;
    Values u = burst(n, 2e-9, 0.4e-9, 10e9, 1);
    const Values b = burst(n, 5e-9, 0.4e-9, 10e9, 0.3, 1), c = burst(n, 8e-9, 0.4e-9, 10e9, 0.001);
    for (int i = 0; i < n; ++i)
        u[i] += b[i] + c[i];
    const std::vector<Arrival> a = arrivals(times(n), envelope(u), -40, 0.4e-9);
    QCOMPARE(a.size(), size_t(2));
    QVERIFY(std::fabs(a[0].time - 2e-9) < 3 * kDt && std::fabs(a[1].time - 5e-9) < 3 * kDt);
    QVERIFY(std::fabs(a[1].level - 0.3) < 1e-3);
    QCOMPARE(arrivals(times(n), envelope(u), -70, 0.4e-9).size(), size_t(3));
}

void TestSensorTools::matchFindsDelayAndSign()
{
    const Values a = burst(3000, 2.5e-9, 0.5e-9, 6e9, -4), b = burst(2500, 1e-9, 0.5e-9, 6e9);
    const Match m = match(1e-9, a, 0, b, kDt);
    QVERIFY2(m.fidelity > 0.999, qPrintable(QString::number(m.fidelity)));
    QVERIFY(m.inverted);
    QVERIFY2(std::fabs(m.delay - 2.5e-9) < 0.1 * kDt, qPrintable(QString::number(m.delay)));
    QVERIFY(match(0, burst(3000, 2e-9, 0.5e-9, 12e9), 0, b, kDt).fidelity < 0.05);
    QVERIFY(std::isnan(match(0, Values(10, 0.0), 0, b, kDt).fidelity));
}

/// Радиоимпульс с гауссовой огибающей exp(-(t/T)^2): амплитуда спектра exp(-(pi*T*df)^2), полосы известны точно.
void TestSensorTools::bandOfPulse()
{
    const double pi = 3.14159265358979323846, dt = 0.005e-9, T = 0.25e-9;
    const auto of = [&](double f0) {
        Values u(1200);
        for (size_t i = 0; i < u.size(); ++i) {
            const double t = dt * double(i) - 3e-9;
            u[i] = std::exp(-t * t / (T * T)) * std::cos(2 * pi * f0 * t);
        }
        return band(spectrum(0, u, dt, 12e9, 2048));
    };
    const auto near = [](double a, double b) { return std::fabs(a - b) < 0.003e9; };
    const double half3 = std::sqrt(0.15 * std::log(10.0)) / (pi * T), half10 = std::sqrt(0.5 * std::log(10.0)) / (pi * T);
    const double half90 = 1.644854 / (2 * pi * T);
    const Band b = of(6e9);
    QVERIFY(near(b.peak, 6e9) && near(b.centre, 6e9));
    QVERIFY(near(b.low3, 6e9 - half3) && near(b.high3, 6e9 + half3));
    QVERIFY(near(b.low10, 6e9 - half10) && near(b.high10, 6e9 + half10));
    QVERIFY2(near(b.low90, 6e9 - half90) && near(b.high90, 6e9 + half90), qPrintable(QString::number(b.high90)));
    // Без несущей спектр начинается с нуля: полоса — от 0.
    const Band v = of(0);
    QVERIFY(near(v.peak, 0) && v.low3 == 0 && near(v.high3, half3) && near(v.high10, half10));
    QVERIFY(std::isnan(band(Spectrum()).peak));
}

void TestSensorTools::transferOfDelayLine()
{
    // Датчик записан не с нуля, ослабление 6,02 дБ, задержка 2 нс.
    const Values in = burst(3000, 1e-9, 0.3e-9, 10e9), out = burst(3000, 1.5e-9, 0.3e-9, 10e9, 0.5);
    const Spectrum a = spectrum(1.5e-9, out, kDt, 20e9, 1024), b = spectrum(0, in, kDt, 20e9, 1024);
    const Transfer h = transfer(a, b);
    const int k = int(std::lround(10e9 / a.df));
    QVERIFY2(std::fabs(h.gain[k] + 6.0206) < 1e-3, qPrintable(QString::number(h.gain[k])));
    QVERIFY2(std::fabs(h.delay[k] - 2e-9) < 1e-14, qPrintable(QString::number(h.delay[k])));
    QVERIFY(std::isnan(h.gain.back()));   // вне полосы импульса
}

void TestSensorTools::instantFrequencyOfChirp()
{
    const int n = 5000;
    Values u(n);
    for (int i = 0; i < n; ++i) {
        const double t = i * kDt;
        u[i] = std::sin(2 * kPi * (5e9 * t + 0.5 * 0.5e18 * t * t));
    }
    const Values f = instantFrequency(u, kDt);
    QVERIFY2(std::fabs(f[2500] / 7.5e9 - 1) < 0.01, qPrintable(QString::number(f[2500])));
    QVERIFY(std::fabs(f[4000] / 9e9 - 1) < 0.01);
}

void TestSensorTools::instantPhaseOfBurst()
{
    // Радиоимпульс 5 ГГц с фазой 40° в своём максимуме: фаза идёт за несущей, вне импульса её нет.
    const int n = 4000;
    const double t0 = 2000 * kDt;
    Values u(n);
    for (int i = 0; i < n; ++i) {
        const double t = i * kDt - t0;
        u[i] = std::exp(-std::pow(t / 0.4e-9, 2)) * std::cos(2 * kPi * 5e9 * t + 40 * kPi / 180);
    }
    const Values p = instantPhase(u);
    QVERIFY(std::isnan(p.front()) && std::isnan(p.back()));
    for (int i = 1900; i <= 2100; ++i)
        QVERIFY2(std::fabs(std::remainder(p[i] - 40 - 360 * 5e9 * (i * kDt - t0), 360)) < 0.5, qPrintable(QString::number(p[i])));
}

void TestSensorTools::principalAxis()
{
    const Values u = burst(1000, 1e-9, 0.3e-9, 8e9);
    Values a(u), b(u);
    for (size_t i = 0; i < u.size(); ++i) {
        a[i] *= std::cos(0.5);
        b[i] *= std::sin(0.5);
    }
    double angle = 0;
    const Values p = principal(a, b, &angle);
    QVERIFY(std::fabs(angle - 0.5 * 180 / kPi) < 1e-9);
    QVERIFY(std::fabs(p[500] - u[500]) < 1e-12);
    // Из двух направлений оси берётся то, где знак тот же, что у второго поля.
    Values h(u);
    for (double &v : h)
        v *= -0.01;
    QVERIFY(std::fabs(principal(a, b, &angle, &h)[500] + u[500]) < 1e-12);
}

void TestSensorTools::arcProfileOrder()
{
    Sensor s;
    s.kind = Kind::Arc;
    s.dt = kDt;
    s.delta = 1e-3;
    s.scale = 2;
    s.t = times(3000);
    for (const double angle : {90.0, 0.0, 45.0}) {
        Place p;
        p.angle = angle;
        s.places.push_back(p);
        s.column.push_back(burst(3000, 2e-9 + angle * 1e-11, 0.4e-9, 8e9, 1 + angle));
    }
    const ArcProfile a = arcProfile(s, 10);
    QCOMPARE(a.angle, (Values{0, 45, 90}));
    QVERIFY(std::fabs(a.peak[1] / (46 * 20) - 1) < 1e-3);
    QVERIFY(a.arrival[0] < a.arrival[1] && a.arrival[1] < a.arrival[2]);
}

void TestSensorTools::phaseCentreOfArc()
{
    // Источник сдвинут от центра дуги: фронт — окружность вокруг (0,03; -0,02).
    Sensor s;
    s.kind = Kind::Arc;
    s.dt = kDt;
    s.delta = 1e-3;
    s.arc[2] = 0.5;
    s.t = times(2500, 1e-9);
    for (int angle = -60; angle <= 60; angle += 2) {
        Place p;
        p.angle = angle;
        p.x = 0.5 * std::cos(angle * kPi / 180);
        p.y = 0.5 * std::sin(angle * kPi / 180);
        s.places.push_back(p);
        const double r = std::hypot(p.x - 0.03, p.y + 0.02);
        s.column.push_back(burst(2500, 2e-9 + r / 299792458.0 - 1e-9, 0.4e-9, 10e9, std::exp(-std::pow(angle / 60.0, 2))));
    }
    const ArcProfile a = arcProfile(s);
    const Centre c = phaseCentre(s, a, patternAt(s, a, 10e9), 10e9);
    QVERIFY(c.found);
    QVERIFY2(std::hypot(c.x - 0.03, c.y + 0.02) < 1e-4, qPrintable(QStringLiteral("%1 %2").arg(c.x).arg(c.y)));
    QVERIFY(c.error < 1e-6);
}

void TestSensorTools::tablesKeepPeaks()
{
    Sensor s;
    s.kind = Kind::Arc;
    s.dt = kDt;
    s.delta = 1e-3;
    s.t = times(4000);
    for (int i = 0; i < 40; ++i) {
        Place p;
        p.angle = i;
        s.places.push_back(p);
        s.column.push_back(burst(4000, 4e-9, 0.4e-9, 8e9, i == 17 ? -5 : 1));
    }
    const ArcProfile a = arcProfile(s);
    const Grid g = timeAngle(s, a, 2, Show::Signed, 2e-9, 6e-9, 100);
    QVERIFY(g.nx == 40 && g.ny > 40 && g.ny <= 100);
    QVERIFY(g.y0 >= 2e-9 && g.y0 + (g.ny - 1) * g.dy <= 6e-9);
    QCOMPARE(*std::min_element(g.v.begin(), g.v.end()), -10.0f);
    const Grid small = shrink(g, 10, 20, false);
    QVERIFY(small.nx <= 10 && small.ny <= 20);
    QCOMPARE(*std::min_element(small.v.begin(), small.v.end()), -10.0f);
    const Grid db = timeAngle(s, a, 2, Show::Decibels, 2e-9, 6e-9, 100), smallDb = shrink(db, 10, 20, true);
    QCOMPARE(*std::max_element(db.v.begin(), db.v.end()), 0.0f);
    QCOMPARE(*std::max_element(smallDb.v.begin(), smallDb.v.end()), 0.0f);
    QCOMPARE(timeAngle(s, a, 2, Show::Signed, 1, 2, 100).nx, 0);
    const Grid f = frequencyAngle(s, a, 16e9, 161);
    int best = 0;
    for (int j = 0; j < f.ny; ++j)
        best = f.at(17, j) > f.at(17, best) ? j : best;
    QVERIFY(std::fabs(best * f.dy - 8e9) < 1.1 * f.dy);
}

void TestSensorTools::readsPorts()
{
    const QByteArray t = "#TMC_GraphicsOutputSignalFile\r\n#TMC_GROTS_Freq 6e9\r\n!nT\r\n"
                         "        0   0   7   0   0  12   0   0\r\n        1   1e-12   7   0.5   -0.1  12   0   0.2\r\n        2   2e-12   7   0.";
    const Ports p = readPorts(t.constData(), size_t(t.size()));
    QCOMPARE(p.t.size(), size_t(2));
    QCOMPARE(p.port.size(), size_t(2));
    QCOMPARE(p.port[1].block, 12);
    QCOMPARE(p.port[1].uo[1], 0.2);
    QCOMPARE(p.source(), 0);
}

QTEST_APPLESS_MAIN(TestSensorTools)
#include "tst_sensortools.moc"

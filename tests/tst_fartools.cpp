/// @file tst_fartools.cpp
/// @brief Дальний датчик: цилиндрическая волна нитевого источника, записанная на контуре так, как её пишет ядро, должна
///        дать за контуром поле источника — по амплитуде, фазе и форме импульса.
#include <QtTest>

#include "fartools.h"

#include <cmath>
#include <cstdio>

using namespace tmcfar;

namespace {

constexpr double kPi = 3.14159265358979323846, kC = 299792458.0;
constexpr double kX = 0.10, kY = 0.05;  ///< источник, м

/// Поле нитевого источника: H0(2)(k*r).
Complex wave(double k, double r) { return {std::cyl_bessel_j(0.0, k * r), -std::cyl_neumann(0.0, k * r)}; }
/// j/k * d/dr: для уходящей волны вдали равно самому полю.
Complex slope(double k, double r) { return Complex(0, 1) * Complex(-std::cyl_bessel_j(1.0, k * r), std::cyl_neumann(1.0, k * r)); }

/// Файл .DAT: квадратный контур со стороной 2*half вокруг источника, поле источника умножено на gain.
std::string contour(double freq, double half, double delta, Complex gain)
{
    const double k = 2 * kPi * freq / kC, g = std::sqrt(std::sqrt(2.0) * TMC_SENSOR_Z0 * delta);
    const double koef = std::sqrt(delta / 3 * 0.999996 / 0.9361811) * delta / std::sqrt(kC / freq);
    char b[400];
    std::snprintf(b, sizeof b, "Frequence = %g Ghz;\nN = 0;\n1.\n", freq / 1e9);
    std::string out = b;
    int no = 0;
    for (int side = 0; side < 4; ++side)
        for (double s = -half + delta / 2; s < half; s += delta) {
            const double dx = side == 0 ? -half : side == 1 ? half : s, dy = side == 2 ? -half : side == 3 ? half : s, r = std::hypot(dx, dy);
            const double lo[] = {90, -90, 180, 0};
            const Complex u = wave(k, r) * gain / g, h = slope(k, r) * gain / g;
            const Complex part[] = {u, side < 2 ? h * (dx / r) : Complex(0), side < 2 ? Complex(0) : h * (dy / r)};
            const char *form[] = {"1.", "cos(f)", "sin(f)"};
            for (int i = 0; i < 3; ++i) {
                std::snprintf(b, sizeof b, "%d   X = %.9g mm; Y = %.9g mm; Amplitude = %.9g; Faza = %.9g degree; FiMin = %g degree; FiMax = %g degree; %s\n",
                              ++no, (kX + dx) * 1000, (kY + dy) * 1000, std::abs(part[i]) * koef, std::arg(part[i]) * 180 / kPi, lo[side] + 0.001,
                              lo[side] + 179.999, form[i]);
                out += b;
            }
        }
    return out;
}

} // namespace

class TestFarTools : public QObject
{
    Q_OBJECT

private slots:
    void fieldOfLineSource()
    {
        for (const double freq : {4e9, 8e9}) {
            const std::string text = contour(freq, 0.15, 0.002, {0.3, -1});
            const Array a = readArray(text.data(), text.size());
            QVERIFY(a.valid);
            QCOMPARE(a.freq, freq);
            QCOMPARE(a.emitters.size(), size_t(600));
            QVERIFY(std::fabs(a.box[0] + 0.05) < 1e-9 && std::fabs(a.box[1] - 0.25) < 1e-9 && std::fabs(a.box[3] - 0.2) < 1e-9);
            for (const double r : {0.5, 3.0, 200.0})
                for (const double deg : {0.0, 20.0, 45.0, 90.0, 170.0, -100.0}) {
                    const double fi = deg * kPi / 180;
                    const Complex e = fieldAt(a, kX + r * std::cos(fi), kY + r * std::sin(fi)), truth = wave(2 * kPi * freq / kC, r) * Complex(0.3, -1);
                    QVERIFY2(std::abs(e / truth - 1.0) < 0.01,
                             qPrintable(QStringLiteral("f %1 R %2 угол %3: отношение %4, фаза %5").arg(freq).arg(r).arg(deg).arg(std::abs(e / truth)).arg(std::arg(e / truth) * 180 / kPi)));
                }
        }
    }

    /// Мощность нитевого источника: 2*|g|^2/(k*Z0) — по контуру и по дальнему полю.
    void powerOfLineSource()
    {
        for (const double freq : {4e9, 8e9}) {
            const std::string text = contour(freq, 0.15, 0.002, {0.3, -1});
            const Array a = readArray(text.data(), text.size());
            const double truth = 2 * 1.09 / (2 * kPi * freq / kC) / TMC_SENSOR_Z0;
            QVERIFY2(std::fabs(contourPower(a) / truth - 1) < 0.002, qPrintable(QString::number(contourPower(a) / truth)));
            QVERIFY2(std::fabs(farPower(a, 180) / truth - 1) < 0.01, qPrintable(QString::number(farPower(a, 180) / truth)));
        }
    }

    void badFiles()
    {
        QVERIFY(!readArray("", 0).valid);
        const std::string foreign = "Frequence = 3 Ghz;\nN = 1;\n1.\n1   X = 0 mm; Y = 0 mm; Amplitude = 1; Faza = 0 degree; FiMin = -90 degree; FiMax = 90 degree; cos(f)^2\n";
        QVERIFY(!readArray(foreign.data(), foreign.size()).valid);
    }

    void toneAndWindow()
    {
        Values t, u;
        for (int i = 0; i < 4000; ++i) {
            t.push_back(i * 2e-12);
            u.push_back(0.7 * std::cos(2 * kPi * 5e9 * t.back() + 0.4));
        }
        const Complex c = tone(t, u, 5e9, 1e-9, 3e-9);
        QVERIFY(std::abs(c - std::polar(0.7, 0.4)) < 2e-3);
        QVERIFY(std::abs(tone(t, u, 6e9, 1e-9, 3e-9)) < 5e-3);
        // Ядро округляет окно вверх до целого числа периодов.
        QVERIFY(std::fabs(windowEnd(0, 5.8e-9, 6e9) - 35 / 6e9) < 1e-15);
        QVERIFY(std::fabs(windowEnd(30e-9, 35e-9, 4e9) - 35e-9) < 1e-15);
        // Многочастотный расчёт: окно, кратное 1/df, остаётся как в задании.
        QCOMPARE(windowEnd(30e-9, 35e-9, 3.9e9, {3e9, 3.2e9, 3.4e9}), 35e-9);
        QVERIFY(std::fabs(windowEnd(0, 5.8e-9, 6e9, {3.6e9, 3.7e9, 3.8e9}) - 35 / 6e9) < 1e-15);
        QCOMPARE(step({1, 2, 3}), 0.0);
        QCOMPARE(step({1, 2, 3, 4, 5, 6, 7, 8}), 1.0);
        QCOMPARE(step({1, 2, 3, 4, 5, 6, 7.5, 8}), 0.0);
    }

    void pulseAtDistance()
    {
        // Вход — «импульс расчёта» с фазой, соответствующей задержке 0,5 нс; источник возбуждён им же.
        Job job;
        std::vector<Array> arrays;
        for (int k = 0; k <= 40; ++k) {
            const double f = 4e9 + 1e8 * k;
            const Complex up = std::polar(std::exp(-std::pow((f - 6e9) / 0.9e9, 2)), -2 * kPi * f * 0.5e-9);
            job.freq.push_back(f);
            job.incident.push_back(up);
            job.reflected.push_back(0.2 * up);
            const std::string text = contour(f, 0.15, 0.002, up);
            arrays.push_back(readArray(text.data(), text.size()));
        }
        job.df = step(job.freq);
        job.window = 10e-9;
        QCOMPARE(job.period(), 10e-9);
        for (const bool x : {false, true})
            for (const Pulse p : {Pulse::AsCalculated, Pulse::Gaussian}) {
                job.xKernel = x;
                job.pulse = p;
                Far place;
                place.name = "deg40";
                place.xc = kX;
                place.yc = kY;
                place.r = 5;
                place.angle = {40};
                std::vector<std::vector<Complex>> field;
                std::vector<Complex> truth;
                for (size_t k = 0; k < arrays.size(); ++k) {
                    const double fi = 40 * kPi / 180;
                    field.push_back({fieldAt(arrays[k], kX + 5 * std::cos(fi), kY + 5 * std::sin(fi))});
                    truth.push_back(wave(2 * kPi * job.freq[k] / kC, 5) * job.spectrum()[k]);
                }
                const double start = 4.8 / kC;
                const std::string text = sensorFile(job, place, field, start);
                tmcsens::Sensor s;
                s.feed(text.data(), text.size());
                QVERIFY(s.valid());
                QCOMPARE(s.xKernel, x);
                const tmcsens::Field f = tmcsens::field(s);
                const Values e = x ? tmcsens::principal(f.ex, f.ey) : f.ez, exact = synthesize(truth, 4e9, 1e8, start, s.dt, s.t.size());
                const tmcsens::Match m = tmcsens::match(start, e, start, exact, s.dt);
                QVERIFY2(m.fidelity > 0.9999, qPrintable(QString::number(m.fidelity)));
                QVERIFY(std::fabs(m.delay) < 3e-12);
                const tmcsens::Pulse q = tmcsens::pulse(f.t, e, s.dt), w = tmcsens::pulse(f.t, exact, s.dt);
                QVERIFY(std::fabs(q.peak / w.peak - 1) < 0.005);
                // Плоская волна: E = Z0*H, поток вдоль луча.
                const Values h = x ? f.hz : tmcsens::magnitude(f.hx, f.hy);
                const double hp = tmcsens::pulse(f.t, x ? h : tmcsens::principal(f.hx, f.hy), s.dt).peak;
                QVERIFY2(std::fabs(q.peak / hp / TMC_SENSOR_Z0 - 1) < 2e-3, qPrintable(QString::number(q.peak / hp)));
                QVERIFY(std::fabs(tmcsens::flowAngle(f) - 40) < 0.05);

                const std::string t = signalFile(job, 7);
                const tmcsens::Ports ports = tmcsens::readPorts(t.data(), t.size());
                QCOMPARE(ports.source(), 0);
                QCOMPARE(ports.port[0].block, 7);
                double most = 0, back = 0;
                for (size_t i = 0; i < ports.t.size(); ++i) {
                    most = std::max(most, std::fabs(ports.port[0].up[i]));
                    back = std::max(back, std::fabs(ports.port[0].uo[i]));
                }
                QVERIFY(std::fabs(back / most - 0.2) < 1e-3);
                if (p == Pulse::Gaussian)
                    QVERIFY(std::fabs(most - 1) < 0.02);
            }
    }
};

QTEST_GUILESS_MAIN(TestFarTools)
#include "tst_fartools.moc"

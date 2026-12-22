// Рефлектограмма: отражения на известных расстояниях в волноводе и в линии ТЕМ.
/// @file tst_tdrtools.cpp
/// @brief Проверки отклика по расстоянию, окна по времени и карты «частота – угол» без окон.
///
/// Часть проверок (`tests`).
#include "sensortools.h"
#include "tdrtools.h"

#include <QtTest>

#include <cmath>

using namespace tmctdr;

namespace {

constexpr double kPi = 3.14159265358979323846;

/// Падающий импульс и сумма его копий, прошедших пути `path` по линии с дисперсией.
struct Signals
{
    Values t, up, uo;
};
Signals make(const Line &line, double centre, double width, const std::vector<std::pair<double, double>> &path)
{
    Signals s;
    const double dt = 5e-12, start = 1.2e-9, fMax = centre + 1.6 / width, df = 2e7;
    for (int i = 0; i < 4000; ++i)
        s.t.push_back(i * dt);
    s.up.assign(s.t.size(), 0);
    s.uo.assign(s.t.size(), 0);
    for (double f = df; f < fMax; f += df) {
        if (f <= line.cutoff() * 1.001)
            continue;
        // Спектр гауссова импульса exp(-((t-start)/width)^2) на несущей.
        const double a = std::exp(-std::pow(kPi * (f - centre) * width, 2)) * width * std::sqrt(kPi) * df;
        Complex h = 0;
        for (const auto &[z, r] : path)
            h += r * std::polar(1.0, -line.beta(f) * z);
        for (size_t i = 0; i < s.t.size(); ++i) {
            const Complex e = std::polar(a, 2 * kPi * f * (s.t[i] - start));
            s.up[i] += e.real();
            s.uo[i] += (e * h).real();
        }
    }
    return s;
}

Values grid(double to, int n)
{
    Values z;
    for (int i = 0; i < n; ++i)
        z.push_back(to * i / (n - 1));
    return z;
}

} // namespace

/// @brief Проверки рефлектометрии.
class TestTdrTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Линия: отсечка, скорость, ТЕМ.
    void lineConstants();
    /// @brief Два отражения в волноводе стоят на своих местах со своими уровнями; ширина пика — как обещано.
    void echoesInWaveguide();
    /// @brief То же в линии ТЕМ с диэлектриком; прошедшая волна — один путь.
    void echoesInTemLine();
    /// @brief Окно оставляет только первое отражение: |S11| в нём постоянен, без него — волнистый.
    void gateKeepsFirst();
    /// @brief Плохие данные: нет импульса, волна не идёт, мало точек.
    void degenerate();
    /// @brief Ширина порта читается из заголовка `.t`.
    void portWidth();
};

void TestTdrTools::lineConstants()
{
    const Line guide{0.06, 1, 1}, tem{0.06, 0, 4};
    QVERIFY(std::fabs(guide.cutoff() - 2.498270e9) < 1e4);
    QVERIFY(std::isnan(guide.beta(2e9)) && std::isnan(guide.velocity(2e9)));
    const double h = 1e5, f = 4e9;
    QVERIFY(std::fabs(2 * kPi * 2 * h / (guide.beta(f + h) - guide.beta(f - h)) / guide.velocity(f) - 1) < 1e-6);
    QCOMPARE(tem.cutoff(), 0.0);
    QVERIFY(std::fabs(tem.velocity(f) - 299792458.0 / 2) < 1e-3);
}

void TestTdrTools::echoesInWaveguide()
{
    const Line line{0.06, 1, 1};
    const Signals s = make(line, 4.2e9, 0.35e-9, {{2 * 0.15, 0.4}, {2 * 0.40, -0.2}});
    for (const bool smooth : {true, false}) {
        const Response r = response(s.t, s.up, s.uo, line, {}, -20);
        QVERIFY(r.value.size() > 50 && r.f0 >= line.cutoff());
        const double step = resolution(r, line, 2, smooth);
        const Values z = grid(0.8, 1601), p = profile(r, line, z, 2, smooth);
        const std::vector<Echo> e = echoes(z, p, smooth ? -30 : -12, step);
        QVERIFY2(e.size() >= 2, qPrintable(QString::number(e.size())));
        QVERIFY2(std::fabs(e[0].z - 0.15) < 0.003 && std::fabs(e[0].level - 0.4) < (smooth ? 0.01 : 0.04), qPrintable(QStringLiteral("%1 %2").arg(e[0].z).arg(e[0].level)));
        if (smooth) {
            QCOMPARE(e.size(), size_t(2));
            QVERIFY2(std::fabs(e[1].z - 0.40) < 0.003 && std::fabs(e[1].level - 0.2) < 0.01, qPrintable(QStringLiteral("%1 %2").arg(e[1].z).arg(e[1].level)));
        }
        // Ширина первого пика по половине.
        double lo = 0.15, hi = 0.15;
        const auto at = [&](double x) { return p[size_t(std::lround(x / 0.0005))]; };
        while (at(lo) > 0.2)
            lo -= 0.0005;
        while (at(hi) > 0.2)
            hi += 0.0005;
        QVERIFY2(std::fabs((hi - lo) / step - 1) < 0.1, qPrintable(QStringLiteral("%1 %2").arg(hi - lo).arg(step)));
    }
}

void TestTdrTools::echoesInTemLine()
{
    const Line line{0, 0, 2.25};
    const Signals s = make(line, 0, 0.1e-9, {{2 * 0.05, 0.3}, {2 * 0.20, 0.1}});
    const Response r = response(s.t, s.up, s.uo, line, {}, -20);
    const Values z = grid(0.4, 1601);
    const std::vector<Echo> e = echoes(z, profile(r, line, z, 2, true), -30, resolution(r, line, 2, true));
    QCOMPARE(e.size(), size_t(2));
    QVERIFY(std::fabs(e[0].z - 0.05) < 0.002 && std::fabs(e[1].z - 0.20) < 0.002 && std::fabs(e[1].level - 0.1) < 0.005);
    const Signals d = make(line, 0, 0.1e-9, {{0.12, 0.9}});
    const std::vector<Echo> through = echoes(z, profile(response(d.t, d.up, d.uo, line, {}, -20), line, z, 1, true), -30, 0.05);
    QCOMPARE(through.size(), size_t(1));
    QVERIFY(std::fabs(through[0].z - 0.12) < 0.002 && std::fabs(through[0].level - 0.9) < 0.01);
}

void TestTdrTools::gateKeepsFirst()
{
    const Line line{0.06, 1, 1};
    const Signals s = make(line, 4.2e9, 0.35e-9, {{2 * 0.15, 0.4}, {2 * 0.60, -0.3}});
    const double width = tmcsens::pulse(s.t, s.up, s.t[1]).width;
    const Gate g = firstEcho(s.t, tmcsens::envelope(s.uo), -30, width);
    QVERIFY(g.on());
    // Первый отклик приходит на 1,2 нс + 0,3 м / v, второй — на 1,2 нс + 1,2 м / v.
    const double v = line.velocity(4.2e9);
    QVERIFY2(g.from < 1.2e-9 + 0.3 / v && g.to > 1.2e-9 + 0.3 / v && g.to < 1.2e-9 + 1.2 / v, qPrintable(QStringLiteral("%1 %2").arg(g.from).arg(g.to)));
    const auto spread = [&](const Gate &gate) {
        const Response r = response(s.t, s.up, s.uo, line, gate, -10);
        double lo = 1e9, hi = 0;
        for (const Complex &c : r.value) {
            lo = std::min(lo, std::abs(c));
            hi = std::max(hi, std::abs(c));
        }
        return std::pair(lo, hi);
    };
    QVERIFY(spread({}).second > 0.65 && spread({}).first < 0.15);
    QVERIFY2(spread(g).first > 0.37 && spread(g).second < 0.43, qPrintable(QStringLiteral("%1 %2").arg(spread(g).first).arg(spread(g).second)));
    // Отклик порта вместе с импульсом и его спад с рябью первым отражением не считаются.
    Values tail = tmcsens::envelope(s.uo);
    for (size_t i = 0; i < tail.size(); ++i)
        if (s.t[i] > 1.2e-9)
            tail[i] += 0.05 * std::exp(-(s.t[i] - 1.2e-9) / 1e-9) * (1 + 0.1 * std::sin(s.t[i] * 4e10));
    const Gate h = firstEcho(s.t, tail, -30, width, 1.2e-9 + width);
    QVERIFY2(h.from < 1.2e-9 + 0.3 / v && h.to > 1.2e-9 + 0.3 / v && h.to < 1.2e-9 + 1.2 / v, qPrintable(QStringLiteral("%1 %2").arg(h.from).arg(h.to)));
    // Края окна плавные.
    QCOMPARE(g.at(g.from), 1.0);
    QVERIFY(std::fabs(g.at(g.to + 0.5 * g.edge) - 0.5) < 1e-9 && g.at(g.to + 2 * g.edge) == 0);
    QCOMPARE(Gate().at(5), 1.0);
}

void TestTdrTools::degenerate()
{
    const Line line{0.06, 1, 1};
    const Values t = grid(1e-8, 1000), zero(1000, 0.0);
    QVERIFY(response(t, zero, zero, line, {}, -20).value.empty());
    QVERIFY(response({0, 1e-9}, {1, 1}, {1, 1}, line, {}, -20).value.empty());
    // Импульс целиком ниже отсечки.
    Values low;
    for (const double x : t)
        low.push_back(std::exp(-std::pow((x - 5e-9) / 2e-9, 2)));
    const Response r = response(t, low, low, {0.01, 1, 1}, {}, -20);
    QVERIFY(r.value.empty() || r.f0 >= Line({0.01, 1, 1}).cutoff());
    QCOMPARE(resolution({}, line, 2, true), 0.0);
    QCOMPARE(profile({}, line, {0, 1}, 2, true), Values({0, 0}));
    QVERIFY(!firstEcho(t, zero, -30, 0).on());
}

void TestTdrTools::portWidth()
{
    const QByteArray text = "#TMC_GROTS_Port 7 0.0015 0.06 3800000000 0\n#TMC_GROTS_Port 12 0.0015 0.03 3800000000 0\n"
                            " 0 0 7 0 0 12 0 0\n 1 1e-12 7 1 0.5 12 0 0.1\n";
    const tmcsens::Ports p = tmcsens::readPorts(text.constData(), size_t(text.size()));
    QCOMPARE(p.port.size(), size_t(2));
    QCOMPARE(p.port[0].width, 0.06);
    QCOMPARE(p.port[1].width, 0.03);
    QCOMPARE(p.source(), 0);
}

QTEST_APPLESS_MAIN(TestTdrTools)
#include "tst_tdrtools.moc"

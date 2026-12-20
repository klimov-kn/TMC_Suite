// Анализ согласования: ответы из теории контуров и длинных линий.
/// @file tst_matchtools.cpp
/// @brief Проверки поиска резонансов, полосы, добротности и согласующих цепей.
///
/// Часть проверок (`tests`).
#include "matchtools.h"

#include <QtTest>

#include <cfloat>
#include <cmath>

using namespace tmcmatch;

namespace {

/// Число пи.
constexpr double kPi = 3.14159265358979323846;

/// @brief Отражение последовательного контура: z = r + j*q0*r*(f/f0 - f0/f).
/// @param[in] f   частота
/// @param[in] f0  резонансная частота
/// @param[in] r   нормированное сопротивление потерь
/// @param[in] q0  собственная добротность
/// @return Отражение; нагруженная добротность равна q0*r/(1 + r).
Complex circuit(double f, double f0, double r, double q0)
{
    return tmcsmith::reflection(Complex(r, q0 * r * (f / f0 - f0 / f)));
}

/// @brief Равномерная сетка частот.
/// @param[in] a  первая частота
/// @param[in] b  последняя частота
/// @param[in] n  число точек
/// @return Частоты.
std::vector<double> grid(double a, double b, int n)
{
    std::vector<double> f;
    for (int i = 0; i < n; ++i)
        f.push_back(a + (b - a) * i / (n - 1));
    return f;
}

/// @brief Сопротивление линии с нагрузкой — по формуле с тангенсом, без коэффициента отражения.
/// @param[in] z      нагрузка
/// @param[in] z0     сопротивление линии
/// @param[in] turns  длина в длинах волн
/// @return Входное сопротивление.
Complex throughLine(Complex z, double z0, double turns)
{
    const Complex t(0, std::tan(2 * kPi * turns));
    return z0 * (z + z0 * t) / (z0 + z * t);
}

} // namespace

/// @brief Проверки анализа согласования.
class TestMatchTools : public QObject
{
    Q_OBJECT

private slots:
    /// @brief Частота, добротность и полоса контура равны заданным — на частой, редкой и неравномерной сетке.
    void knownCircuit();
    /// @brief Резонанс передачи: f0 и добротность; полоса -3 дБ идеального контура равна f0/Q.
    void transmission();
    /// @brief Полоса за краем графика отмечается открытой, край равен крайней частоте.
    void bandBeyondEdge();
    /// @brief Монотонная кривая: резонанса нет, полоса у края есть.
    void noResonanceInside();
    /// @brief Два близких резонанса находятся порознь; добротность даётся, только если они разделены.
    void twoResonances();
    /// @brief Мелкая рябь не считается резонансом, слабый провал 0,5 дБ — считается.
    void ripple();
    /// @brief Нерассчитанные точки, перемешанный порядок, одна точка и пустые данные.
    void degenerateData();
    /// @brief Каждая предложенная цепь при пересчёте сопротивлений по формулам линии даёт отражение 0.
    void solutionsMatch();
    /// @brief Отклик цепи на другой частоте равен пересчёту по формулам линии.
    void responseAgainstLineFormulas();
    /// @brief Согласованная, полностью отражающая и активная нагрузки: предлагать нечего.
    void nothingToMatch();
    /// @brief Постоянная распространения: ТЕМ, волновод, заполнение, критическая частота.
    void lineConstant();
};

void TestMatchTools::knownCircuit()
{
    const double f0 = 10.013, r = 0.8, q0 = 45, q = q0 * r / (1 + r);   // Q = 20, полоса половинной мощности 0,5
    std::vector<double> uneven;
    for (int i = 0; i <= 60; ++i)
        uneven.push_back(9 + 2 * std::pow(i / 60.0, 1.3));
    for (const std::vector<double> &f : {grid(9, 11, 2001), grid(9, 11, 21), uneven}) {
        std::vector<Complex> s;
        for (const double x : f)
            s.push_back(circuit(x, f0, r, q0));
        const auto found = resonances(f, s, true, -10);
        QCOMPARE(found.size(), size_t(1));
        // Полоса: |G|^2 = ((r-1)^2 + x^2) / ((r+1)^2 + x^2) = 0,1.
        const double x = std::sqrt((0.1 * (r + 1) * (r + 1) - (r - 1) * (r - 1)) / 0.9), u = x / (q0 * r);
        const double low = f0 * (std::sqrt(1 + u * u / 4) - u / 2), high = f0 * (std::sqrt(1 + u * u / 4) + u / 2);
        const QByteArray at = "точек " + QByteArray::number(int(f.size())) + ": f0 " + QByteArray::number(found[0].f0, 'g', 8) + " Q "
                              + QByteArray::number(found[0].q) + " полоса " + QByteArray::number(found[0].low, 'g', 8) + " "
                              + QByteArray::number(found[0].high, 'g', 8);
        QVERIFY2(std::fabs(found[0].f0 - f0) < 0.002, at.constData());
        QVERIFY2(std::fabs(found[0].q - q) < 0.02 * q, at.constData());
        QVERIFY2(std::fabs(found[0].low - low) < 0.004 && std::fabs(found[0].high - high) < 0.004, at.constData());
        QVERIFY(!found[0].openLow && !found[0].openHigh);
        QVERIFY(found[0].magnitude >= (1 - r) / (1 + r) - 1e-12);
    }
}

void TestMatchTools::transmission()
{
    const double f0 = 5, q = 50;
    const std::vector<double> f = grid(4.5, 5.5, 101);
    std::vector<Complex> s;
    for (const double x : f)
        s.push_back(0.9 / Complex(1, q * (x / f0 - f0 / x)));
    const auto found = resonances(f, s, false, 20 * std::log10(0.9 * std::sqrt(0.5)));
    QCOMPARE(found.size(), size_t(1));
    QVERIFY(std::fabs(found[0].f0 - f0) < 1e-3);
    QVERIFY(std::fabs(found[0].q - q) < 0.5);
    QVERIFY(std::fabs(found[0].high - found[0].low - f0 / q) < 1e-3);
    QVERIFY(std::fabs(found[0].magnitude - 0.9) < 1e-9);
}

void TestMatchTools::bandBeyondEdge()
{
    const std::vector<double> f = grid(9.95, 12, 206);
    std::vector<Complex> s;
    for (const double x : f)
        s.push_back(circuit(x, 10, 0.9, 10));
    const auto found = resonances(f, s, true, -10);
    QCOMPARE(found.size(), size_t(1));
    QVERIFY(std::fabs(found[0].f0 - 10) < 0.005);
    QVERIFY(found[0].openLow && !found[0].openHigh);
    QCOMPARE(found[0].low, 9.95);
    QVERIFY(found[0].high > 10.1 && found[0].high < 12);
    QVERIFY(std::isnan(found[0].q));   // нижняя половина мощности за краем графика
}

void TestMatchTools::noResonanceInside()
{
    const std::vector<double> f = grid(10.02, 12, 100);
    std::vector<Complex> s;
    for (const double x : f)
        s.push_back(circuit(x, 10, 0.9, 10));
    const auto found = resonances(f, s, true, -10);
    QCOMPARE(found.size(), size_t(1));
    QVERIFY(std::isnan(found[0].f0) && std::isnan(found[0].q));
    QVERIFY(found[0].openLow && !found[0].openHigh);
    QCOMPARE(found[0].magnitude, std::abs(s[0]));
    QVERIFY(resonances(f, s, true, -60).empty());
}

void TestMatchTools::twoResonances()
{
    // Два поглощающих контура на проходе отражённой волны: отражения перемножаются.
    const auto pair = [](double split) {
        std::pair<std::vector<double>, std::vector<Complex>> d;
        d.first = grid(9, 11, 801);
        for (const double x : d.first)
            d.second.push_back(circuit(x, 10 - split, 1, 200) * circuit(x, 10 + split, 1, 200));   // нагруженная Q = 100
        return d;
    };
    const auto apart = pair(0.4);
    auto found = resonances(apart.first, apart.second, true, -10);
    QCOMPARE(found.size(), size_t(2));
    QVERIFY(std::fabs(found[0].f0 - 9.6) < 0.003 && std::fabs(found[1].f0 - 10.4) < 0.003);
    for (const Resonance &r : found)
        QVERIFY2(std::fabs(r.q - 100) < 5, qPrintable(QString::number(r.q)));
    QVERIFY(found[0].high < found[1].low);

    const auto close = pair(0.03);
    found = resonances(close.first, close.second, true, -10);
    QCOMPARE(found.size(), size_t(2));
    QVERIFY(std::fabs(found[0].f0 - 9.97) < 0.01 && std::fabs(found[1].f0 - 10.03) < 0.01);
    for (const Resonance &r : found)
        QVERIFY2(std::isnan(r.q), qPrintable(QString::number(r.q)));   // общий склон: добротность по нему ложная
}

void TestMatchTools::ripple()
{
    const std::vector<double> f = grid(1, 2, 201);
    std::vector<Complex> noise, weak;
    for (const double x : f) {
        noise.push_back(0.7 * (1 + 0.004 * std::sin(300 * x)));   // ±0,035 дБ
        weak.push_back(1 - 0.056 / (1 + std::pow((x - 1.5) / 0.05, 2)));
    }
    QVERIFY(resonances(f, noise, true, -10).empty());
    const auto found = resonances(f, weak, true, -10);
    QCOMPARE(found.size(), size_t(1));
    QVERIFY(std::fabs(found[0].f0 - 1.5) < 1e-3);
    QVERIFY(std::isnan(found[0].low));   // -10 дБ не достигнуто
}

void TestMatchTools::degenerateData()
{
    QVERIFY(resonances({}, {}, true, -10).empty());
    QVERIFY(resonances({1}, {Complex(0.9, 0)}, true, -10).empty());
    const auto one = resonances({1}, {Complex(0.1, 0)}, true, -10);
    QCOMPARE(one.size(), size_t(1));
    QVERIFY(one[0].openLow && one[0].openHigh);
    QVERIFY(resonances({1, 2, 3}, {Complex(FLT_MAX, FLT_MAX), Complex(), Complex(std::nan(""), 0)}, true, -10).empty());

    std::vector<double> f = grid(9, 11, 101);
    std::vector<Complex> s;
    for (const double x : f)
        s.push_back(circuit(x, 10, 0.8, 45));
    const auto clean = resonances(f, s, true, -10);
    std::reverse(f.begin(), f.end());
    std::reverse(s.begin(), s.end());
    s[10] = Complex(FLT_MAX, FLT_MAX);
    s[20] = 0;   // частота с ошибкой расчёта: не идеальное согласование
    f.push_back(f[3]);
    s.push_back(s[3]);
    const auto dirty = resonances(f, s, true, -10);
    QCOMPARE(dirty.size(), clean.size());
    QVERIFY(std::fabs(dirty[0].f0 - clean[0].f0) < 1e-6 && std::fabs(dirty[0].q - clean[0].q) < 0.01);
}

void TestMatchTools::solutionsMatch()
{
    for (const Complex load : {Complex(0.3, 0.4), Complex(2, -3), Complex(5, 0), Complex(0.2, 0), Complex(1, 1), Complex(0.02, -0.7)}) {
        const Complex gamma = tmcsmith::reflection(load);
        const auto all = solutions(gamma);
        QCOMPARE(all.size(), size_t(6));
        for (const Solution &s : all) {
            QVERIFY(s.line >= 0 && s.line < 0.5 && s.length > 0 && s.length < 0.5);
            Complex z = throughLine(load, 1, s.line);
            if (s.kind == NETWORK_TRANSFORMER) {
                QVERIFY(std::fabs(z.imag()) < 1e-6 * (1 + std::abs(z)));   // трансформатор стоит там, где z вещественно
                z = s.value * s.value / z;
            } else {
                const double t = std::tan(2 * kPi * s.length);
                const Complex stub = s.kind == NETWORK_STUB_SHORT ? 1.0 / Complex(0, t) : Complex(0, t);
                QVERIFY(std::fabs(stub.imag() - s.value) < 1e-6 * (1 + std::fabs(s.value)));
                z = 1.0 / (1.0 / z + stub);
            }
            const double rest = std::abs(tmcsmith::reflection(z));
            QVERIFY2(rest < 1e-6, qPrintable(QStringLiteral("z=%1+j%2 цепь %3: отражение %4").arg(load.real()).arg(load.imag()).arg(s.kind).arg(rest)));
            QVERIFY(std::abs(matched(gamma, s, 1)) < 1e-9);
        }
    }
}

void TestMatchTools::responseAgainstLineFormulas()
{
    const Complex load(0.4, -0.9);
    for (const Solution &s : solutions(tmcsmith::reflection(load))) {
        for (const double scale : {0.83, 0.97, 1.21}) {
            Complex z = throughLine(load, 1, s.line * scale);
            if (s.kind == NETWORK_TRANSFORMER) {
                z = throughLine(z, s.value, 0.25 * scale);
            } else {
                const double t = std::tan(2 * kPi * s.length * scale);
                z = 1.0 / (1.0 / z + (s.kind == NETWORK_STUB_SHORT ? 1.0 / Complex(0, t) : Complex(0, t)));
            }
            QVERIFY(std::abs(matched(tmcsmith::reflection(load), s, scale) - tmcsmith::reflection(z)) < 1e-9);
        }
    }
}

void TestMatchTools::nothingToMatch()
{
    for (const Complex g : {Complex(), Complex(1, 0), Complex(0, -1), Complex(1.2, 0), Complex(std::nan(""), 0)})
        QVERIFY(solutions(g).empty());
}

void TestMatchTools::lineConstant()
{
    const double c = 299792458.0;
    QVERIFY(std::fabs(2 * kPi / lineBeta(3e9, 0, 1, 1) - c / 3e9) < 1e-12);
    // Волновод 60 мм, 3,6 ГГц, 198 мм: набег фазы 616,3°.
    QVERIFY(std::fabs(lineBeta(3.6e9, 0.060, 1, 1) * 0.198 * 180 / kPi - 616.3) < 0.1);
    QVERIFY(std::isnan(lineBeta(2.4e9, 0.060, 1, 1)));
    QVERIFY(std::isfinite(lineBeta(2.4e9, 0.060, 1, 2)));
    QVERIFY(std::isnan(lineBeta(3.6e9, 0.060, 2, 1)));
    QVERIFY(std::isnan(lineBeta(3.6e9, 0, 1, 0)));
    // Заполнение с eps = 4 вдвое укорачивает волну ТЕМ и вдвое снижает критическую частоту.
    QVERIFY(std::fabs(lineBeta(3e9, 0, 1, 4) / lineBeta(3e9, 0, 1, 1) - 2) < 1e-12);
    QVERIFY(std::fabs(lineBeta(2e9, 0.060, 1, 4) - lineBeta(4e9, 0.060, 1, 1)) < 1e-9);
}

QTEST_APPLESS_MAIN(TestMatchTools)
#include "tst_matchtools.moc"

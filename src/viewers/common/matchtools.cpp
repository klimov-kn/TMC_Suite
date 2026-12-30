// Анализ согласования — описание в matchtools.h.
/// @file matchtools.cpp
/// @brief Поиск резонансов и полос, расчёт согласующих цепей.
///
/// Часть модуля «Общие средства вьюверов».
/// @see https://www.tamic.ru/docs/code/viewers-common.html#match
#include "matchtools.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

#include "phasetools.h"

namespace tmcmatch {

namespace {

constexpr double kPi = 3.14159265358979323846;   ///< Число пи.
constexpr double kNan = std::numeric_limits<double>::quiet_NaN();   ///< Значения нет.
constexpr double kRipple = 0.1;   ///< Наименьшая глубина резонанса, дБ.

/// @brief Кривая доли прошедшей мощности g по возрастанию частоты.
struct Power
{
    /// Частоты.
    std::vector<double> f;
    /// Доля мощности.
    std::vector<double> g;
    /// |S|, дБ; у передачи знак обратный — резонанс всегда минимум.
    std::vector<double> db;
    /// |S|.
    std::vector<double> m;

    /// @brief Находит параболу через точки `i`-1, `i`, `i`+1 для 1/g (или g, если 1/g велико).
    /// @param[in]  i        средняя точка
    /// @param[out] a        коэффициент при (f - f[i])^2
    /// @param[out] b        коэффициент при (f - f[i])
    /// @param[out] inverse  true — парабола проведена по 1/g
    void parabola(size_t i, double &a, double &b, bool &inverse) const
    {
        const double top = std::max({g[i - 1], g[i], g[i + 1]});
        inverse = std::min({g[i - 1], g[i], g[i + 1]}) > 1e-3 * top;
        const auto v = [&](size_t k) { return inverse ? 1 / g[k] : g[k]; };
        const double h1 = f[i - 1] - f[i], h2 = f[i + 1] - f[i], d1 = v(i - 1) - v(i), d2 = v(i + 1) - v(i);
        a = (d1 / h1 - d2 / h2) / (h1 - h2);
        b = d1 / h1 - a * h1;
    }

    /// @brief Находит частоту между соседними точками, где g равна уровню.
    /// @param[in] i      левая точка; уровень лежит между g[i] и g[i+1]
    /// @param[in] level  уровень g
    /// @return Частота.
    double crossing(size_t i, double level) const
    {
        const size_t mid = i > 0 ? i : 1;
        double lo = f[i], hi = f[i + 1];
        if (mid + 1 < f.size()) {
            double a, b;
            bool inverse;
            parabola(mid, a, b, inverse);
            const double base = inverse ? 1 / g[mid] : g[mid], goal = inverse ? 1 / level : level;
            const auto above = [&](double x) { return base + b * (x - f[mid]) + a * (x - f[mid]) * (x - f[mid]) > goal; };
            const bool start = above(lo);
            if (start != above(hi)) {
                for (int k = 0; k < 60; ++k) {
                    const double middle = (lo + hi) / 2;
                    (above(middle) == start ? lo : hi) = middle;
                }
                return (lo + hi) / 2;
            }
        }
        return f[i] + (f[i + 1] - f[i]) * (level - g[i]) / (g[i + 1] - g[i]);
    }

    /// @brief Идёт от точки, пока g не меньше уровня.
    /// @param[in]  from   начальная точка
    /// @param[in]  step   -1 — вниз по частоте, +1 — вверх
    /// @param[in]  level  уровень g
    /// @param[out] last   последняя точка не ниже уровня
    /// @param[out] open   true — уровень не пересечён до края графика
    /// @return Частота пересечения или край графика.
    double edge(size_t from, int step, double level, size_t &last, bool &open) const
    {
        last = from;
        while (true) {
            if (step < 0 ? last == 0 : last + 1 == f.size()) {
                open = true;
                return f[last];
            }
            const size_t next = step < 0 ? last - 1 : last + 1;
            if (g[next] < level) {
                open = false;
                return crossing(std::min(last, next), level);
            }
            last = next;
        }
    }
};

} // namespace

std::vector<Resonance> resonances(const std::vector<double> &freq, const std::vector<Complex> &s, bool reflection, double levelDb)
{
    std::vector<size_t> order;
    for (size_t i = 0; i < std::min(freq.size(), s.size()); ++i)
        if (std::isfinite(freq[i]) && tmcphase::calculated(s[i].real(), s[i].imag()))
            order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&freq](size_t a, size_t b) { return freq[a] < freq[b]; });

    Power p;
    for (const size_t i : order) {
        if (!p.f.empty() && freq[i] == p.f.back())
            continue;
        const double m = std::abs(s[i]), db = 20 * std::log10(m);
        p.f.push_back(freq[i]);
        p.m.push_back(m);
        p.db.push_back(reflection ? db : -db);
        p.g.push_back(reflection ? 1 - m * m : m * m);
    }
    const size_t n = p.f.size();
    std::vector<Resonance> out;
    if (n == 0)
        return out;

    // Резонансы: минимум db, по обе стороны от которого кривая поднимается хотя бы на kRipple.
    std::vector<size_t> found;
    size_t lowest = 0;
    double highest = p.db[0];
    bool falling = false;   // от последнего максимума кривая уже опустилась на kRipple
    for (size_t i = 1; i < n; ++i) {
        if (!falling) {
            highest = std::max(highest, p.db[i]);
            if (p.db[i] <= highest - kRipple) {
                falling = true;
                lowest = i;
            }
        } else if (p.db[i] < p.db[lowest]) {
            lowest = i;
        } else if (p.db[i] >= p.db[lowest] + kRipple) {
            found.push_back(lowest);
            falling = false;
            highest = p.db[i];
        }
    }

    const double level = reflection ? 1 - std::pow(10.0, levelDb / 10) : std::pow(10.0, levelDb / 10);
    std::vector<bool> covered(n, false);
    const auto band = [&](size_t i, Resonance &r) {
        r.low = r.high = kNan;
        if (p.g[i] < level)
            return;
        size_t first, last;
        r.low = p.edge(i, -1, level, first, r.openLow);
        r.high = p.edge(i, 1, level, last, r.openHigh);
        r.points = int(last - first) + 1;
        std::fill(covered.begin() + long(first), covered.begin() + long(last) + 1, true);
    };
    for (size_t k = 0; k < found.size(); ++k) {
        const size_t i = found[k];
        Resonance r;
        double a, b, peak = p.g[i];
        bool inverse;
        p.parabola(i, a, b, inverse);
        r.f0 = p.f[i];
        if (inverse ? a > 0 : a < 0) {
            const double shift = std::clamp(-b / (2 * a), p.f[i - 1] - p.f[i], p.f[i + 1] - p.f[i]);
            const double top = (inverse ? 1 / p.g[i] : p.g[i]) + b * shift + a * shift * shift;
            r.f0 += shift;
            peak = inverse ? 1 / top : top;
            if (!(peak >= p.g[i]) || peak > 1)
                peak = p.g[i];
        }
        r.magnitude = p.m[i];
        band(i, r);
        // Добротность: половина наибольшей мощности по обе стороны, раньше соседнего резонанса.
        size_t first, last;
        bool openLow, openHigh;
        const double f1 = p.edge(i, -1, peak / 2, first, openLow), f2 = p.edge(i, 1, peak / 2, last, openHigh);
        const bool alone = (k == 0 || found[k - 1] < first) && (k + 1 == found.size() || found[k + 1] > last);
        r.q = openLow || openHigh || !alone || !(f2 > f1) ? kNan : r.f0 / (f2 - f1);
        out.push_back(r);
    }
    for (size_t i = 0; i < n; ++i) {
        if (covered[i] || p.g[i] < level)
            continue;
        Resonance r;
        r.f0 = r.q = kNan;
        band(i, r);
        r.magnitude = p.m[i];
        for (size_t k = i; k < i + size_t(r.points); ++k)
            r.magnitude = reflection ? std::min(r.magnitude, p.m[k]) : std::max(r.magnitude, p.m[k]);
        out.push_back(r);
    }
    std::stable_sort(out.begin(), out.end(), [](const Resonance &x, const Resonance &y) {
        return (std::isnan(x.f0) ? x.low : x.f0) < (std::isnan(y.f0) ? y.low : y.f0);
    });
    return out;
}

std::vector<Solution> solutions(Complex gamma)
{
    std::vector<Solution> out;
    const double m = std::abs(gamma);
    if (!(m > 0 && m < 1))
        return out;
    // Отрезок линии d поворачивает отражение на -4*pi*d.
    const auto distance = [&](double target) {
        const double turns = (std::arg(gamma) - target) / (2 * kPi);
        return (turns - std::floor(turns)) / 2;
    };
    const double vswr = tmcsmith::vswr(m);
    out.push_back({NETWORK_TRANSFORMER, distance(0), std::sqrt(vswr), 0.25});
    out.push_back({NETWORK_TRANSFORMER, distance(kPi), 1 / std::sqrt(vswr), 0.25});
    for (const Network kind : {NETWORK_STUB_SHORT, NETWORK_STUB_OPEN}) {
        for (const int sign : {1, -1}) {
            // Там, где проводимость линии равна 1 + jb, шлейф добавляет -jb.
            const double b = sign * 2 * m / std::sqrt(1 - m * m);
            const double d = distance(std::arg(Complex(0, -b) / Complex(2, b)));
            double length = kind == NETWORK_STUB_SHORT ? std::atan2(1.0, b) : std::atan(-b);
            if (length < 0)
                length += kPi;
            out.push_back({kind, d, -b, length / (2 * kPi)});
        }
    }
    return out;
}

Complex matched(Complex gamma, const Solution &solution, double scale)
{
    const Complex g = gamma * std::polar(1.0, -4 * kPi * solution.line * scale);
    const double turn = 2 * kPi * solution.length * scale;
    if (solution.kind == NETWORK_TRANSFORMER) {
        // Отношения вместо сопротивлений: холостой ход бесконечности не даёт.
        const double zt = solution.value;
        const Complex inside = ((1.0 + g) - zt * (1.0 - g)) / ((1.0 + g) + zt * (1.0 - g)) * std::polar(1.0, -2 * turn);
        return (zt * (1.0 + inside) - (1.0 - inside)) / (zt * (1.0 + inside) + (1.0 - inside));
    }
    // Проводимость шлейфа num / den: КЗ — cos / (j sin), ХХ — j sin / cos.
    const bool shorted = solution.kind == NETWORK_STUB_SHORT;
    const Complex num = shorted ? Complex(std::cos(turn), 0) : Complex(0, std::sin(turn));
    const Complex den = shorted ? Complex(0, std::sin(turn)) : Complex(std::cos(turn), 0);
    return (2.0 * g * den - num * (1.0 + g)) / (2.0 * den + num * (1.0 + g));
}

double lineBeta(double freqHz, double width, int mode, double eps)
{
    if (!(freqHz > 0) || !(eps > 0) || !(width >= 0))
        return kNan;
    const double k = 2 * kPi * freqHz / 299792458.0 * std::sqrt(eps), across = width > 0 ? std::max(1, mode) * kPi / width : 0;
    return k > across ? std::sqrt(k * k - across * across) : kNan;
}

} // namespace tmcmatch

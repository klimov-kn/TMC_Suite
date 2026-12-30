// Лепестки диаграммы направленности — описание в lobetools.h.
/// @file lobetools.cpp
/// @brief Поиск максимумов и границ лепестков на круговой или неполной сетке углов.
///
/// Часть модуля «Общие средства вьюверов».
/// @see https://www.tamic.ru/docs/code/viewers-common.html#lobes
#include "lobetools.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tmclobe {

namespace {

constexpr double kNan = std::numeric_limits<double>::quiet_NaN();   ///< Значения нет.
constexpr double kRipple = 0.1;   ///< Наименьший провал между лепестками, дБ.
constexpr double kEqual = 0.2;    ///< Наибольшее отличие равных главных лепестков, дБ.

/// @brief Диаграмма на сетке углов; у полного круга номер точки может быть любым целым.
struct Grid
{
    /// Углы по возрастанию, градусы.
    std::vector<double> a;
    /// Модуль диаграммы.
    std::vector<double> v;
    /// Сетка замкнута.
    bool circle = false;

    /// @brief Число точек.
    /// @return Точек на круге или в диапазоне.
    long size() const { return long(a.size()); }
    /// @brief Приводит номер к 0 ... size() - 1.
    /// @param[in] i  номер
    /// @return Номер в массивах.
    size_t index(long i) const { return size_t(((i % size()) + size()) % size()); }
    /// @brief Проверяет, есть ли точка с таким номером.
    /// @param[in] i  номер
    /// @return true — есть.
    bool has(long i) const { return circle || (i >= 0 && i < size()); }
    /// @brief Угол точки; через стык круга он продолжается без скачка.
    /// @param[in] i  номер
    /// @return Угол, градусы.
    double x(long i) const { return a[index(i)] + 360.0 * double((i - long(index(i))) / size()); }
    /// @brief Значение точки.
    /// @param[in] i  номер
    /// @return Модуль.
    double y(long i) const { return v[index(i)]; }

    /// @brief Проводит параболу через точки `i`-1, `i`, `i`+1.
    /// @param[in]  i  средняя точка
    /// @param[out] p  коэффициент при квадрате расстояния от средней точки
    /// @param[out] q  коэффициент при расстоянии
    void parabola(long i, double &p, double &q) const
    {
        const double h1 = x(i - 1) - x(i), h2 = x(i + 1) - x(i), d1 = y(i - 1) - y(i), d2 = y(i + 1) - y(i);
        p = (d1 / h1 - d2 / h2) / (h1 - h2);
        q = d1 / h1 - p * h1;
    }

    /// @brief Находит угол, где диаграмма пересекает уровень между соседними точками.
    /// @param[in] in     точка не ниже уровня
    /// @param[in] out    соседняя точка ниже уровня
    /// @param[in] level  уровень
    /// @return Угол, градусы.
    double crossing(long in, long out, double level) const
    {
        // Третья точка параболы — со стороны максимума: за границей может стоять излом |F| в нуле.
        const long back = 2 * in - out;
        if (has(back)) {
            double p, q, lo = 0, hi = x(out) - x(in);
            parabola(in, p, q);
            for (int k = 0; k < 60; ++k) {
                const double middle = (lo + hi) / 2;
                (y(in) + q * middle + p * middle * middle >= level ? lo : hi) = middle;
            }
            return x(in) + (lo + hi) / 2;
        }
        return x(in) + (x(out) - x(in)) * (y(in) - level) / (y(in) - y(out));
    }

    /// @brief Идёт от максимума, пока диаграмма не опустится ниже уровня.
    /// @param[in]  from   точка максимума
    /// @param[in]  step   -1 или +1
    /// @param[in]  level  уровень
    /// @param[out] last   последняя точка не ниже уровня
    /// @param[out] open   true — раньше кончился диапазон углов
    /// @return Угол границы, градусы; NaN — обойдён весь круг.
    double edge(long from, int step, double level, long &last, bool &open) const
    {
        open = false;
        for (last = from; std::labs(last - from) < size(); last += step) {
            if (!has(last + step)) {
                open = true;
                return x(last);
            }
            if (y(last + step) < level)
                return crossing(last, last + step, level);
        }
        return kNan;
    }
};

/// @brief Максимум диаграммы.
struct Peak
{
    /// Точка сетки.
    long at;
    /// Угол, градусы.
    double angle;
    /// Значение.
    double value;
    /// На краю неполного диапазона.
    bool edge;
};

/// @brief Собирает сетку: сортирует, отбрасывает нечисла, повторы и точки второго оборота.
/// @param[in] angle  углы, градусы
/// @param[in] value  модуль диаграммы
/// @return Сетка.
Grid makeGrid(const std::vector<double> &angle, const std::vector<double> &value)
{
    std::vector<size_t> order;
    for (size_t i = 0; i < std::min(angle.size(), value.size()); ++i)
        if (std::isfinite(angle[i]) && std::isfinite(value[i]))
            order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&angle](size_t i, size_t j) { return angle[i] < angle[j]; });
    Grid g;
    double widest = 0;
    for (const size_t i : order) {
        if (!g.a.empty() && angle[i] <= g.a.back())
            continue;
        if (!g.a.empty())
            widest = std::max(widest, angle[i] - g.a.back());
        if (!g.a.empty() && angle[i] - g.a.front() >= 360 - 1e-6) {
            g.circle = true;   // конец круга повторяет начало
            break;
        }
        g.a.push_back(angle[i]);
        g.v.push_back(std::fabs(value[i]));
    }
    g.circle = g.size() > 2 && (g.circle || g.a.front() + 360 - g.a.back() <= 1.5 * widest);
    return g;
}

/// @brief Находит максимумы, разделённые провалами не меньше `kRipple`.
/// @param[in] g    сетка
/// @param[in] top  наибольшее значение
/// @return Максимумы по возрастанию угла.
std::vector<Peak> peaks(const Grid &g, double top)
{
    const auto db = [&](long i) { return 20 * std::log10(std::max(g.y(i) / top, 1e-15)); };
    // Круг проходится от наименьшего значения: так ни один лепесток не разрезан.
    const long start = g.circle ? long(std::min_element(g.v.begin(), g.v.end()) - g.v.begin()) : 0;
    const long end = g.circle ? start + g.size() : g.size() - 1;
    std::vector<long> found;
    long highest = start, lowest = start;
    bool rising = true;
    for (long i = start + 1; i <= end; ++i) {
        if (rising) {
            if (db(i) > db(highest))
                highest = i;
            else if (db(i) <= db(highest) - kRipple) {
                found.push_back(highest);
                rising = false;
                lowest = i;
            }
        } else if (db(i) < db(lowest)) {
            lowest = i;
        } else if (db(i) >= db(lowest) + kRipple) {
            rising = true;
            highest = i;
        }
    }
    if (rising && !g.circle)
        found.push_back(highest);

    std::vector<Peak> out;
    for (const long i : found) {
        Peak p{i, g.x(i), g.y(i), !g.circle && (i == 0 || i == g.size() - 1)};
        if (!p.edge) {
            double a, b;
            g.parabola(i, a, b);
            if (a < 0) {
                const double shift = std::clamp(-b / (2 * a), g.x(i - 1) - g.x(i), g.x(i + 1) - g.x(i));
                p.angle += shift;
                p.value = std::max(p.value, g.y(i) + b * shift + a * shift * shift);
            }
        }
        out.push_back(p);
    }
    return out;
}

} // namespace

Report analyse(const std::vector<double> &angle, const std::vector<double> &value, double levelDb)
{
    Report out;
    const Grid g = makeGrid(angle, value);
    out.circle = g.circle;
    if (g.size() < 3)
        return out;
    const auto [least, most] = std::minmax_element(g.v.begin(), g.v.end());
    if (!(*most > 0))
        return out;
    if (20 * std::log10(*least / *most) > -kRipple) {
        out.uniform = true;
        return out;
    }

    std::vector<Peak> all = peaks(g, *most);
    std::stable_sort(all.begin(), all.end(), [](const Peak &p, const Peak &q) { return p.value > q.value; });
    const double level = std::pow(10.0, levelDb / 20), first = g.a.front();
    if (!all.empty())
        for (long i = 0; g.has(i + 1) && i < g.size(); ++i) {
            const double at = all.front().value * level;
            if ((g.y(i) >= at) != (g.y(i + 1) >= at))
                out.crossings.push_back(g.y(i) >= at ? g.crossing(i, i + 1, at) : g.crossing(i + 1, i, at));
        }
    std::vector<std::pair<double, double>> taken;   // границы уже найденных главных лепестков
    for (const Peak &p : all) {
        const bool inside = std::any_of(taken.begin(), taken.end(), [&](const std::pair<double, double> &t) {
            for (const double turn : {-360.0, 0.0, 360.0})
                if (p.angle + (g.circle ? turn : 0) >= t.first && p.angle + (g.circle ? turn : 0) <= t.second)
                    return true;
            return false;
        });
        if (inside)
            continue;
        Lobe l;
        l.level = 20 * std::log10(p.value / all.front().value);
        l.edge = p.edge;
        l.angle = p.angle;
        double turn = 0;
        if (g.circle) {
            turn = -360 * std::floor((p.angle - first) / 360);
            l.angle += turn;
        }
        if (l.level < -kEqual) {
            if (p.edge)
                continue;
            l.low = l.high = kNan;
            out.side = l;
            out.hasSide = true;
            break;
        }
        long a, b;
        l.low = g.edge(p.at, -1, p.value * level, a, l.openLow);
        l.high = g.edge(p.at, 1, p.value * level, b, l.openHigh);
        if (std::isnan(l.low) || std::isnan(l.high))
            taken.emplace_back(p.angle - 360, p.angle + 360);
        else
            taken.emplace_back(l.low, l.high);
        l.low += turn;
        l.high += turn;
        l.points = int(std::min(b - a + 1, g.size()));
        out.main.push_back(l);
    }
    return out;
}

} // namespace tmclobe

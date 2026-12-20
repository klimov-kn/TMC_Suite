// Маркеры обычного графика — описание в markertools.h.
/// @file markertools.cpp
/// @brief Поиск точек кривых для маркеров.
///
/// Часть модуля «Общие средства вьюверов».
/// @see https://www.tamic.ru/docs/code/viewers-common.html#markers
#include "markertools.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tmcmark {

namespace {

/// @brief Проверяет, есть ли у точки значение.
/// @param[in] c  кривая
/// @param[in] i  номер точки
/// @return true — обе координаты конечны.
bool valid(const Curve &c, int i)
{
    return std::isfinite(c.x(i)) && std::isfinite(c.y(i));
}

/// @brief Находит точку с наименьшей удалённостью.
/// @tparam Fn  функция «номер точки -> удалённость»
/// @param[in] c         кривая
/// @param[in] distance  удалённость точки
/// @return Номер точки; -1 — точек со значением нет.
template <class Fn>
int closest(const Curve &c, Fn distance)
{
    int found = -1;
    double least = std::numeric_limits<double>::infinity();
    for (int i = 0; i < c.count; ++i) {
        const double d = distance(i);
        if (d < least && valid(c, i)) {
            least = d;
            found = i;
        }
    }
    return found;
}

} // namespace

double Frame::py(double y) const
{
    return bottom - std::clamp((y - ymin) / (ymax - ymin), 0.0, 1.0) * (bottom - top);
}

const Curve *find(const std::vector<Curve> &curves, int id)
{
    for (const Curve &c : curves)
        if (c.id == id && c.count > 0)
            return &c;
    return nullptr;
}

int nearestParam(const Curve &c, double param)
{
    return closest(c, [&](int i) { return std::fabs(c.param[i] - param); });
}

int nearestX(const Curve &c, double x)
{
    return closest(c, [&](int i) { return std::fabs(c.x(i) - x); });
}

int pick(const std::vector<Curve> &curves, const Frame &frame, double px, double py, double reach, int *point)
{
    int found = -1;
    double least = reach;
    for (std::size_t k = 0; k < curves.size(); ++k) {
        const Curve &c = curves[k];
        int last = -1;   // предыдущая видимая точка
        for (int i = 0; i < c.count; ++i) {
            if (!valid(c, i) || c.x(i) < frame.xmin || c.x(i) > frame.xmax) {
                last = -1;
                continue;
            }
            const double bx = frame.px(c.x(i)), by = frame.py(c.y(i));
            double ax = bx, ay = by;
            if (last >= 0) {
                ax = frame.px(c.x(last));
                ay = frame.py(c.y(last));
            }
            // Расстояние до отрезка AB; у первой точки отрезок вырожден.
            const double dx = bx - ax, dy = by - ay, length = dx * dx + dy * dy;
            const double t = length > 0 ? std::clamp(((px - ax) * dx + (py - ay) * dy) / length, 0.0, 1.0) : 0.0;
            const double d = std::hypot(px - ax - t * dx, py - ay - t * dy);
            if (d < least) {
                least = d;
                found = int(k);
                *point = last >= 0 && std::fabs(px - ax) < std::fabs(px - bx) ? last : i;
            }
            last = i;
        }
    }
    return found;
}

int extreme(const Curve &c, double x0, double x1, bool maximum)
{
    int found = -1;
    for (int i = 0; i < c.count; ++i)
        if (valid(c, i) && c.x(i) >= x0 && c.x(i) <= x1
            && (found < 0 || (maximum ? c.y(i) > c.y(found) : c.y(i) < c.y(found))))
            found = i;
    return found;
}

int neighbour(const Curve &c, int from, int step)
{
    for (int i = from + step; i >= 0 && i < c.count; i += step)
        if (valid(c, i))
            return i;
    return from;
}

} // namespace tmcmark

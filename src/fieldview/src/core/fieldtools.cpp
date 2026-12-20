// Вычисления над узлами поля — описание в fieldtools.h.
/// @file fieldtools.cpp
/// @brief Отсчёты вдоль линии, разность кадров, оборот фазы, сравнение сеток.
///
/// Часть модуля FieldView (слой `core`). Описание функций — в `fieldtools.h`.
/// @see https://www.tamic.ru/docs/code/fieldview.html#analysis
#include "fieldtools.h"
#include "uitext.h"

#include <QStringList>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace fieldview {

std::vector<LinePoint> fieldAlongLine(const std::function<double(size_t)> &value, int nX, double delta, GridNode a,
                                      GridNode b, double turn)
{
    const int dj = b.j - a.j, di = b.i - a.i;
    const int steps = std::max(std::abs(dj), std::abs(di));
    const bool alongX = std::abs(dj) >= std::abs(di);
    const auto node = [&](int j, int i) { return value(size_t(i) * size_t(nX) + size_t(j)); };
    std::vector<LinePoint> out;
    out.reserve(size_t(steps) + 1);
    for (int k = 0; k <= steps; ++k) {
        // Вдоль длинной стороны линия идёт по узлам, вдоль короткой попадает между двумя соседними.
        const long long part = steps ? (long long)k * (alongX ? di : dj) : 0;
        const long long low = steps ? (part >= 0 ? part / steps : -((-part + steps - 1) / steps)) : 0;
        const double f = steps ? double(part - low * steps) / steps : 0;
        const int along = k * (((alongX ? dj : di) > 0) - ((alongX ? dj : di) < 0));
        const int j = a.j + (alongX ? along : int(low)), i = a.i + (alongX ? int(low) : along);
        LinePoint p;
        p.value = node(j, i);
        if (f > 0) {
            double d = (alongX ? node(j, i + 1) : node(j + 1, i)) - p.value;
            if (turn > 0)
                d = std::remainder(d, turn);
            p.value += f * d;
        }
        p.x = (j + (alongX ? 0 : f)) * delta;
        p.y = (i + (alongX ? f : 0)) * delta;
        p.s = steps ? std::hypot(double(dj), double(di)) * delta * k / steps : 0;
        out.push_back(p);
    }
    return out;
}

double phaseTurn(int units, double maxAbs)
{
    const bool radians = units == 2 || (units == 0 && maxAbs <= 2 * M_PI * 1.0001);
    return radians ? 2 * M_PI : 360.0;
}

std::vector<double> fieldDifference(const std::vector<double> &a, const std::vector<double> &b, double turn)
{
    std::vector<double> out(std::min(a.size(), b.size()));
    for (size_t k = 0; k < out.size(); ++k)
        out[k] = turn > 0 ? std::remainder(a[k] - b[k], turn) : a[k] - b[k];
    return out;
}

QString gridMismatch(const FieldHeader &a, const FieldHeader &b)
{
    QStringList diff;
    if (a.nX != b.nX || a.nY != b.nY)
        diff << uiText("узлов %1×%2 и %3×%4", "%1×%2 and %3×%4 nodes").arg(a.nX).arg(a.nY).arg(b.nX).arg(b.nY);
    // Числа заголовка записаны с 6 значащими цифрами: допуск — только на округление.
    const double d = std::max(std::fabs(a.delta), std::fabs(b.delta));
    if (!(std::fabs(a.delta - b.delta) <= 1e-5 * d))
        diff << uiText("шаг сетки %1 и %2 м", "grid step %1 and %2 m").arg(a.delta, 0, 'g', 6).arg(b.delta, 0, 'g', 6);
    const auto same = [d](double p, double q) {
        return std::fabs(p - q) <= 1e-3 * d + 1e-5 * std::max(std::fabs(p), std::fabs(q));
    };
    if (!same(a.xMin, b.xMin) || !same(a.yMin, b.yMin))
        diff << uiText("начало сетки (%1; %2) и (%3; %4) м", "grid origin (%1; %2) and (%3; %4) m")
                    .arg(a.xMin, 0, 'g', 6).arg(a.yMin, 0, 'g', 6).arg(b.xMin, 0, 'g', 6).arg(b.yMin, 0, 'g', 6);
    return diff.join(QStringLiteral(", "));
}

size_t lastRunStart(const std::vector<double> &time)
{
    size_t k = time.size();
    while (k > 1 && time[k - 2] <= time[k - 1])
        --k;
    return k > 0 ? k - 1 : 0;
}

} // namespace fieldview

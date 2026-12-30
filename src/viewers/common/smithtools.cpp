// Расчёты круговой диаграммы — описание в smithtools.h.
/// @file smithtools.cpp
/// @brief Пересчёт коэффициента отражения и линии сетки диаграммы Смита.
///
/// Часть модуля «Общие средства вьюверов».
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#include "smithtools.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tmcsmith {

namespace {

constexpr double kHalfPi = 1.57079632679489661923;   ///< Половина числа пи.
constexpr double kInf = std::numeric_limits<double>::infinity();   ///< Бесконечность.

} // namespace

Complex impedance(Complex gamma)
{
    const Complex d = 1.0 - gamma;
    return d == Complex(0) ? Complex(kInf, 0) : (1.0 + gamma) / d;
}

Complex admittance(Complex gamma)
{
    return impedance(-gamma);
}

Complex reflection(Complex z)
{
    if (!std::isfinite(z.real()) || !std::isfinite(z.imag()))
        return Complex(1, 0);
    return (z - 1.0) / (z + 1.0);
}

double vswr(double magnitude)
{
    if (!(magnitude <= 1))
        return std::numeric_limits<double>::quiet_NaN();
    return magnitude == 1 ? kInf : (1 + magnitude) / (1 - magnitude);
}

double magnitudeOfVswr(double vswr)
{
    if (!(vswr > 1))
        return 0;
    return std::isinf(vswr) ? 1 : (vswr - 1) / (vswr + 1);
}

double returnLoss(double magnitude)
{
    return magnitude > 0 ? -20 * std::log10(magnitude) : kInf;
}

std::vector<Complex> resistanceLine(double r, int n)
{
    // Окружность с центром r/(r+1) и радиусом 1/(r+1).
    std::vector<Complex> out;
    const double radius = 1 / (r + 1);
    for (int k = 0; k <= n; ++k)
        out.push_back(r * radius + std::polar(radius, 4 * kHalfPi * k / n));
    return out;
}

std::vector<Complex> reactanceLine(double x, int n)
{
    // Шаг по углу дуги, а не по r: точки ложатся равномерно и у большого, и у малого x.
    std::vector<Complex> out;
    const Complex start = reflection(Complex(0, x));
    if (x == 0) {
        for (int k = 0; k <= n; ++k)
            out.push_back(Complex(-1 + 2.0 * k / n, 0));
        return out;
    }
    const Complex center(1, 1 / x);
    const double radius = std::fabs(1 / x), from = std::arg(start - center), to = x > 0 ? -kHalfPi : kHalfPi;
    // Дуга идёт внутри единичного круга: для x > 0 угол растёт к -90°, для x < 0 — убывает к +90°.
    double sweep = to - from;
    if (x > 0 && sweep < 0)
        sweep += 4 * kHalfPi;
    if (x < 0 && sweep > 0)
        sweep -= 4 * kHalfPi;
    for (int k = 0; k <= n; ++k)
        out.push_back(center + std::polar(radius, from + sweep * k / n));
    return out;
}

int nearestPoint(const std::vector<Complex> &curve, Complex at)
{
    int best = -1;
    double least = kInf;
    for (size_t i = 0; i < curve.size(); ++i) {
        const double d = std::norm(curve[i] - at);   // NaN не меньше ничего
        if (d < least) {
            least = d;
            best = int(i);
        }
    }
    return best;
}

} // namespace tmcsmith

// Четырёхполюсник — описание в twoport.h.
/// @file twoport.cpp
/// @brief Реализация `twoport.h`.
#include "twoport.h"

#include <cmath>
#include <limits>

namespace tmcport {

namespace {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
/// Определитель меньше — матрица не обращается: разность близких чисел из файла с семью цифрами.
constexpr double kLeast = 1e-6;

Matrix nothing()
{
    const Complex n(kNaN, kNaN);
    return {{n, n, n, n}};
}

/// (I + s·S)(I - s·S)^-1.
Matrix ratio(const Matrix &m, double s)
{
    const Complex a = s * m.v[0], b = s * m.v[1], c = s * m.v[2], d = s * m.v[3];
    const Complex det = (1.0 - a) * (1.0 - d) - b * c;
    if (!(std::abs(det) > kLeast))
        return nothing();
    return {{((1.0 + a) * (1.0 - d) + b * c) / det, 2.0 * b / det, 2.0 * c / det, ((1.0 - a) * (1.0 + d) + b * c) / det}};
}

} // namespace

Matrix impedance(const Matrix &s, double z0)
{
    Matrix z = ratio(s, 1);
    for (Complex &v : z.v)
        v *= z0;
    return z;
}

Matrix admittance(const Matrix &s, double z0)
{
    Matrix y = ratio(s, -1);
    for (Complex &v : y.v)
        v /= z0;
    return y;
}

Matrix chain(const Matrix &s, double z0)
{
    const Complex a = s.v[0], b = s.v[1], c = s.v[2], d = s.v[3], k = 2.0 * c;
    if (!(std::abs(k) > kLeast))
        return nothing();
    return {{((1.0 + a) * (1.0 - d) + b * c) / k, z0 * ((1.0 + a) * (1.0 + d) - b * c) / k,
             ((1.0 - a) * (1.0 - d) - b * c) / k / z0, ((1.0 - a) * (1.0 + d) + b * c) / k}};
}

Matrix fromMagnetic(const Matrix &s)
{
    return {{-s.v[0], s.v[1], s.v[2], -s.v[3]}};
}

Matrix filled(const Matrix &s, Fill fill)
{
    Matrix out = s;
    if (fill == FILL_NONE)
        return out;
    out.v[1] = s.v[2];
    // Без потерь столбцы S ортогональны: S11* S12 + S21* S22 = 0.
    out.v[3] = fill == FILL_SYMMETRIC ? s.v[0] : std::abs(s.v[2]) > 0 ? -std::conj(s.v[0]) * s.v[2] / std::conj(s.v[2]) : Complex(kNaN, kNaN);
    return out;
}

double largestGain(const Matrix &s)
{
    // Наибольшее собственное число S*S^H.
    double p = 0;
    for (const Complex &v : s.v)
        p += std::norm(v);
    const double det = std::norm(s.v[0] * s.v[3] - s.v[1] * s.v[2]);
    return 0.5 * (p + std::sqrt(std::max(0.0, p * p - 4 * det)));
}

} // namespace tmcport

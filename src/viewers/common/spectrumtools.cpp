// Спектр временного сигнала — описание в spectrumtools.h.
/// @file spectrumtools.cpp
/// @brief Преобразование Фурье на произвольной сетке частот, полоса и отношение спектров.
///
/// Часть модуля «Общие средства вьюверов».
/// @see https://www.tamic.ru/docs/code/viewers-common.html#spectrum
#include "spectrumtools.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace tmcspec {

namespace {

/// Комплексное число.
using Complex = std::complex<double>;

/// Число пи.
constexpr double kPi = 3.14159265358979323846;
/// Нечисло: значение не определено.
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// @brief Быстрое преобразование Фурье на месте.
/// @param[in,out] a     отсчёты; их число — степень двойки
/// @param[in]     sign  -1 — прямое, 1 — обратное (без деления на число отсчётов)
void fft(std::vector<Complex> &a, int sign)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    std::vector<Complex> turn(n / 2);
    for (std::size_t k = 0; k < n / 2; ++k)
        turn[k] = std::polar(1.0, sign * 2 * kPi * double(k) / double(n));
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const std::size_t half = len / 2, step = n / len;
        for (std::size_t i = 0; i < n; i += len) {
            for (std::size_t k = 0; k < half; ++k) {
                const Complex &w = turn[k * step], &z = a[i + k + half];
                const Complex v(z.real() * w.real() - z.imag() * w.imag(), z.real() * w.imag() + z.imag() * w.real());
                a[i + k + half] = a[i + k] - v;
                a[i + k] += v;
            }
        }
    }
}

/// @brief Вес отсчёта.
/// @param[in] taper  окно
/// @param[in] i      номер отсчёта
/// @param[in] n      число отсчётов
/// @return Вес от 0 до 1; окно симметрично, крайние отсчёты не обнуляются.
double weight(Taper taper, std::size_t i, std::size_t n)
{
    const double a = 2 * kPi * (double(i) + 0.5) / double(n);
    switch (taper) {
    case TAPER_HANN:
        return 0.5 - 0.5 * std::cos(a);
    case TAPER_BLACKMAN:
        return 0.42 - 0.5 * std::cos(a) + 0.08 * std::cos(2 * a);
    default:
        return 1;
    }
}

} // namespace

Part cut(const Values &t, const Values &u, double from, double to)
{
    Part p;
    std::size_t a = 0, b = std::min(t.size(), u.size());
    while (a < b && !(t[a] >= from))
        ++a;
    while (b > a && !(t[b - 1] <= to))
        --b;
    const std::size_t n = b - a;
    if (n < 2 || !(t[b - 1] > t[a]))
        return p;
    const double dt = (t[b - 1] - t[a]) / double(n - 1);
    bool uneven = false;
    for (std::size_t i = a + 1; i < b; ++i) {
        if (!(t[i] > t[i - 1]))
            return p;
        uneven = uneven || std::fabs(t[i] - t[a] - dt * double(i - a)) > 0.05 * dt;
    }
    p.dt = dt;
    p.start = t[a];
    p.resampled = uneven;
    p.u.assign(u.begin() + std::ptrdiff_t(a), u.begin() + std::ptrdiff_t(b));
    if (uneven) {
        for (std::size_t i = 0, j = a; i < n; ++i) {
            const double x = t[a] + dt * double(i);
            while (j + 2 < b && t[j + 1] < x)
                ++j;
            p.u[i] = u[j] + (u[j + 1] - u[j]) * (x - t[j]) / (t[j + 1] - t[j]);
        }
    }
    for (double &v : p.u)
        if (!std::isfinite(v))
            v = 0;
    return p;
}

std::vector<Complex> transform(const Part &p, Taper taper, double f0, double df, int count)
{
    const std::size_t n = p.u.size(), m = std::size_t(std::max(count, 0));
    if (!n || !m || !(p.dt > 0))
        return {};
    std::size_t size = 1;
    while (size < n + m)
        size <<= 1;
    // nk = (n^2 + k^2 - (k - n)^2)/2: сумма превращается в свёртку с множителем exp(i*pi*df*dt*j^2).
    const double a = kPi * df * p.dt;
    const auto chirp = [a](std::size_t j) { return std::polar(1.0, std::fmod(a * double(j) * double(j), 2 * kPi)); };
    std::vector<Complex> x(size), h(size);
    double sum = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const double w = weight(taper, i, n);
        sum += w;
        x[i] = w * p.u[i] * std::conj(chirp(i)) * std::polar(1.0, -std::fmod(2 * kPi * f0 * p.dt * double(i), 2 * kPi));
    }
    for (std::size_t j = 0; j < std::max(n, m); ++j) {
        const Complex c = chirp(j);
        if (j < m)
            h[j] = c;
        if (j && j < n)
            h[size - j] = c;
    }
    fft(x, -1);
    fft(h, -1);
    for (std::size_t i = 0; i < size; ++i)
        x[i] *= h[i];
    fft(x, 1);
    std::vector<Complex> out(m);
    const double scale = 2 / (sum * double(size));
    for (std::size_t k = 0; k < m; ++k)
        out[k] = scale * x[k] * std::conj(chirp(k));
    return out;
}

double usefulLimit(const Part &p, double relative)
{
    const int count = int(p.u.size());
    if (!count)
        return 0;
    const double df = 0.5 / p.duration();
    const std::vector<Complex> s = transform(p, TAPER_HANN, 0, df, count + 1);
    double most = 0;
    for (const Complex &v : s)
        most = std::max(most, std::abs(v));
    if (!(most > 0))
        return 0;
    std::size_t last = s.size() - 1;
    while (last > 0 && std::abs(s[last]) < relative * most)
        --last;
    return double(last) * df;
}

Peak highest(const Values &amplitude, double f0, double df, double levelDb)
{
    Peak p{kNaN, kNaN, kNaN, kNaN};
    const std::ptrdiff_t n = std::ptrdiff_t(amplitude.size());
    const auto at = [&](std::ptrdiff_t i) { return amplitude[std::size_t(i)]; };
    std::ptrdiff_t top = -1;
    for (std::ptrdiff_t i = 0; i < n; ++i)
        if (std::isfinite(at(i)) && (top < 0 || at(i) > at(top)))
            top = i;
    if (top < 0 || !(at(top) > 0))
        return p;
    p.value = at(top);
    double shift = 0;
    if (top > 0 && top + 1 < n) {
        const double l = at(top - 1), c = at(top), r = at(top + 1), bend = l - 2 * c + r;
        if (bend < 0) {
            shift = 0.5 * (l - r) / bend;
            p.value = c - 0.25 * (l - r) * shift;
        }
    }
    p.freq = f0 + df * (double(top) + shift);
    const double level = p.value * std::pow(10.0, levelDb / 20);
    for (const int step : {-1, 1}) {
        std::ptrdiff_t i = top;
        while (i >= 0 && i < n && at(i) >= level)
            i += step;
        if (i < 0 || i >= n || i == top || !std::isfinite(at(i)))
            continue;
        const double inner = at(i - step), part = (inner - level) / (inner - at(i));
        (step < 0 ? p.low : p.high) = f0 + df * (double(i - step) + step * part);
    }
    return p;
}

Values ratio(const Values &a, const Values &b, double relative)
{
    double most = 0;
    for (const double v : b)
        most = std::max(most, v);
    Values out(std::min(a.size(), b.size()), kNaN);
    for (std::size_t i = 0; i < out.size(); ++i)
        if (b[i] > 0 && b[i] >= relative * most)
            out[i] = a[i] / b[i];
    return out;
}

} // namespace tmcspec

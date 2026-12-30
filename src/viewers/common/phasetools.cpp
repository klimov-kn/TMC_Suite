// Операции с фазой — описание в phasetools.h.
/// @file phasetools.cpp
/// @brief Приведение и разворот фазы, групповая задержка, отклонение от прямой, разность кривых, фаза сигнала.
///
/// Часть модуля «Общие средства вьюверов». Описание функций — в `phasetools.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#phase
#include "phasetools.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tmcphase {

namespace {

/// Нечисло: «фаза не определена».
const double kNan = std::numeric_limits<double>::quiet_NaN();

} // namespace

bool calculated(double re, double im)
{
    // Порог с большим запасом ниже FLT_MAX: |S| физического устройства несравнимо меньше.
    return std::fabs(re) < 1e30 && std::fabs(im) < 1e30 && (re != 0 || im != 0);
}

double wrapSigned(double value, double period)
{
    if (!std::isfinite(value))
        return kNan;
    const double r = std::remainder(value, period);
    return r <= -period / 2 ? r + period : r;   // обе границы — это +period/2
}

double wrapPositive(double value, double period)
{
    if (!std::isfinite(value))
        return kNan;
    double r = std::fmod(value, period);
    if (r < 0)
        r += period;
    return r < period ? r : 0.0;   // очень малое отрицательное число после сложения даёт ровно period
}

void unwrap(Values &phase, double period)
{
    double previous = kNan;
    for (double &p : phase) {
        if (!std::isfinite(p))
            continue;
        if (std::isfinite(previous))
            p = previous + std::remainder(p - previous, period);
        previous = p;
    }
}

bool stepTooCoarse(const Values &unwrapped, double period)
{
    double previous = kNan;
    for (const double p : unwrapped) {
        if (!std::isfinite(p))
            continue;
        if (std::isfinite(previous) && std::fabs(p - previous) > period / 3)
            return true;
        previous = p;
    }
    return false;
}

Values groupDelay(const Values &freqHz, const Values &unwrapped, double period)
{
    const size_t n = std::min(freqHz.size(), unwrapped.size());
    Values out(n, kNan);
    // Наклон между точками i и i+1; повтор частоты и точка без фазы дают NaN.
    const auto slope = [&](size_t i) {
        const double df = freqHz[i + 1] - freqHz[i];
        return df != 0 ? (unwrapped[i + 1] - unwrapped[i]) / df : kNan;
    };
    for (size_t i = 0; i < n; ++i) {
        const double left = i > 0 ? slope(i - 1) : kNan;
        const double right = i + 1 < n ? slope(i) : kNan;
        double d;
        if (std::isfinite(left) && std::isfinite(right)) {
            // Производная параболы: наклоны слева и справа с весами противоположных шагов.
            const double h1 = freqHz[i] - freqHz[i - 1], h2 = freqHz[i + 1] - freqHz[i];
            d = (left * h2 + right * h1) / (h1 + h2);
        } else {
            d = std::isfinite(left) ? left : right;
        }
        out[i] = std::isfinite(d) ? -d / period : kNan;
    }
    return out;
}

Values deviationFromLine(const Values &x, const Values &unwrapped)
{
    const size_t n = std::min(x.size(), unwrapped.size());
    Values out(n, kNan);
    // Средние вычитаются до сумм: частоты порядка 1e10 Гц иначе съедают точность.
    double mx = 0, mp = 0;
    size_t m = 0;
    for (size_t i = 0; i < n; ++i) {
        if (std::isfinite(unwrapped[i])) {
            mx += x[i];
            mp += unwrapped[i];
            ++m;
        }
    }
    if (m < 2)
        return out;
    mx /= double(m);
    mp /= double(m);
    double sxx = 0, sxp = 0;
    for (size_t i = 0; i < n; ++i) {
        if (std::isfinite(unwrapped[i])) {
            sxx += (x[i] - mx) * (x[i] - mx);
            sxp += (x[i] - mx) * (unwrapped[i] - mp);
        }
    }
    if (!(sxx > 0))
        return out;
    for (size_t i = 0; i < n; ++i)
        if (std::isfinite(unwrapped[i]))
            out[i] = unwrapped[i] - mp - sxp / sxx * (x[i] - mx);
    return out;
}

Values difference(const Values &x1, const Values &p1, const Values &x2, const Values &p2, double period)
{
    const size_t n1 = std::min(x1.size(), p1.size());
    Values out(n1, kNan), x, p;
    for (size_t i = 0; i < std::min(x2.size(), p2.size()); ++i) {
        if (std::isfinite(p2[i])) {
            x.push_back(x2[i]);
            p.push_back(p2[i]);
        }
    }
    if (x.empty())
        return out;
    unwrap(p, period);
    for (size_t i = 0; i < n1; ++i) {
        if (!std::isfinite(p1[i]) || x1[i] < x.front() || x1[i] > x.back())
            continue;
        const size_t k = size_t(std::lower_bound(x.begin(), x.end(), x1[i]) - x.begin());
        double v = p[k];
        if (x[k] != x1[i] && k > 0)
            v = p[k - 1] + (p[k] - p[k - 1]) * (x1[i] - x[k - 1]) / (x[k] - x[k - 1]);
        out[i] = wrapSigned(p1[i] - v, period);
    }
    return out;
}

Values signalPhase(const Values &t, const Values &u, double freq)
{
    const size_t n = std::min(t.size(), u.size());
    Values out(n, kNan);
    if (!(freq > 0))
        return out;
    double phase = kNan;
    for (size_t i = 1; i < n; ++i) {
        if (u[i - 1] > 0 && u[i] <= 0) {
            // В момент t0 полная фаза 2*pi*f*t0 + psi равна pi (по модулю 2*pi).
            const double t0 = t[i - 1] + (t[i] - t[i - 1]) * u[i - 1] / (u[i - 1] - u[i]);
            phase = wrapSigned(180.0 - 360.0 * std::fmod(freq * t0, 1.0), 360.0);
        }
        out[i] = phase;
    }
    return out;
}

} // namespace tmcphase

// Спектрограмма и резонансы по «звону» — описание в timefreqtools.h.
/// @file timefreqtools.cpp
/// @brief Кадры сигнала, их спектры, пики и наклон логарифма амплитуды.
///
/// Часть модуля «Общие средства вьюверов». Описание функций — в `timefreqtools.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#spectrum
#include "timefreqtools.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tmcspec {

namespace {

constexpr double kPi = 3.14159265358979323846;   ///< Число пи.

/// @brief Кадр участка.
/// @param[in] p      участок
/// @param[in] first  первый отсчёт кадра
/// @param[in] n      число отсчётов
/// @return Кадр с тем же шагом.
Part frameOf(const Part &p, size_t first, size_t n)
{
    Part f;
    f.dt = p.dt;
    f.start = p.start + double(first) * p.dt;
    f.u.assign(p.u.begin() + std::ptrdiff_t(first), p.u.begin() + std::ptrdiff_t(first + n));
    return f;
}

/// @brief Модуль спектра кадра на одной частоте.
/// @param[in] f      кадр
/// @param[in] taper  окно
/// @param[in] freq   частота, Гц
/// @return Модуль.
double amplitudeAt(const Part &f, Taper taper, double freq)
{
    const std::vector<std::complex<double>> s = transform(f, taper, freq, 1.0, 1);
    return s.empty() ? 0.0 : std::abs(s[0]);
}

/// @brief Затухание на одной частоте по скользящим кадрам.
/// @param[in]  p       участок
/// @param[in]  freq    частота, Гц
/// @param[in]  frame   длина кадра, отсчётов
/// @param[out] r       резонанс: заполняются decay, q, fit, frames, steady
void fitDecay(const Part &p, double freq, size_t frame, Resonance *r)
{
    const size_t n = p.u.size();
    const size_t hop = std::max<size_t>(1, frame / 8);
    std::vector<double> t, a;
    for (size_t first = 0; first + frame <= n; first += hop) {
        t.push_back(p.start + (double(first) + 0.5 * double(frame)) * p.dt);
        a.push_back(amplitudeAt(frameOf(p, first, frame), TAPER_BLACKMAN, freq));
    }
    // Подряд от начала, пока амплитуда выше −40 дБ от наибольшей: дальше — шум и хвосты соседей.
    const double top = a.empty() ? 0.0 : *std::max_element(a.begin(), a.end());
    size_t used = 0;
    while (used < a.size() && a[used] > top * 0.01)
        ++used;
    r->frames = int(used);
    if (used < 3 || !(top > 0)) {
        r->rough = true;
        r->decay = std::numeric_limits<double>::quiet_NaN();
        r->q = std::numeric_limits<double>::quiet_NaN();
        return;
    }
    double st = 0, sy = 0;
    for (size_t i = 0; i < used; ++i) {
        st += t[i];
        sy += std::log(a[i]);
    }
    st /= double(used);
    sy /= double(used);
    double stt = 0, sty = 0, syy = 0;
    for (size_t i = 0; i < used; ++i) {
        const double dtc = t[i] - st, dy = std::log(a[i]) - sy;
        stt += dtc * dtc;
        sty += dtc * dy;
        syy += dy * dy;
    }
    const double slope = stt > 0 ? sty / stt : 0.0;
    r->fit = syy > 0 ? (sty * sty) / (stt * syy) : 1.0;
    r->decay = -slope;
    const double span = t[used - 1] - t[0];
    // За весь участок амплитуда изменилась меньше чем на 10 % — колебание не затухает.
    r->steady = std::fabs(slope) * span < std::log(1.1);
    r->q = r->steady || r->decay <= 0 ? std::numeric_limits<double>::infinity() : kPi * freq / r->decay;
    if (r->steady)
        r->fit = 1.0;   // у постоянной амплитуды разброс логарифма — только шум, доля не показательна
}

} // namespace

double autoFrame(const Part &p)
{
    if (p.u.size() < 2 || !(p.dt > 0))
        return 0;
    const double n = std::max(32.0, double(p.u.size()) / 8.0);
    return std::min(n, double(p.u.size())) * p.dt;
}

Spectrogram spectrogram(const Part &p, Taper taper, double window, double overlap, double fMax, int bins, int most)
{
    Spectrogram s;
    if (p.u.size() < 2 || !(p.dt > 0) || !(fMax > 0) || bins < 2)
        return s;
    const size_t n = p.u.size();
    const size_t frame = std::clamp<size_t>(size_t(std::llround(window / p.dt)), 2, n);
    size_t hop = std::max<size_t>(1, size_t(std::llround(double(frame) * (1.0 - std::clamp(overlap, 0.0, 0.95)))));
    const size_t count = (n - frame) / hop + 1;
    if (most > 0 && count > size_t(most))
        hop = std::max<size_t>(hop, (n - frame) / size_t(most - 1 > 0 ? most - 1 : 1));
    s.bins = bins;
    s.window = double(frame) * p.dt;
    s.hop = double(hop) * p.dt;
    s.t0 = p.start + 0.5 * s.window;
    s.df = fMax / double(bins - 1);
    const double edge = 0.5 / p.dt;
    for (size_t first = 0; first + frame <= n; first += hop) {
        const std::vector<std::complex<double>> v = transform(frameOf(p, first, frame), taper, 0.0, s.df, bins);
        for (int k = 0; k < bins; ++k)
            s.amp.push_back(s.df * k <= edge ? std::abs(v[size_t(k)]) : std::numeric_limits<double>::quiet_NaN());
        ++s.frames;
    }
    return s;
}

double ringStart(const Values &t, const Values &u)
{
    if (t.empty() || u.size() != t.size())
        return 0;
    size_t best = 0;
    for (size_t i = 1; i < u.size(); ++i) {
        if (std::fabs(u[i]) > std::fabs(u[best]))
            best = i;
    }
    return t[best];
}

std::vector<Resonance> resonances(const Part &p, double fMax, double floorDb, int most)
{
    std::vector<Resonance> out;
    const double T = p.duration();
    if (p.u.size() < 16 || !(T > 0) || !(fMax > 0) || most < 1)
        return out;
    fMax = std::min(fMax, 0.5 / p.dt);
    // Спектр всего участка: 8 точек на линию 1/T.
    const int count = int(std::clamp(std::ceil(fMax * T * 8), 64.0, double(1 << 17))) + 1;
    const double df = fMax / double(count - 1);
    Values a;
    for (const std::complex<double> &v : transform(p, TAPER_BLACKMAN, 0.0, df, count))
        a.push_back(std::abs(v));
    const double top = *std::max_element(a.begin(), a.end());
    if (!(top > 0))
        return out;
    const double floor = top * std::pow(10.0, floorDb / 20.0);
    // Ниже трёх линий 1/T — главный лепесток постоянной составляющей окна Блэкмана.
    const int lowest = int(std::ceil(3.0 / T / df)) + 1;
    struct Pick { int k; double f; double v; };
    std::vector<Pick> picks;
    for (int k = std::max(1, lowest); k + 1 < count; ++k) {
        if (!(a[size_t(k)] > a[size_t(k) - 1] && a[size_t(k)] >= a[size_t(k) + 1]) || a[size_t(k)] < floor)
            continue;
        // Выступ: наименьшее значение до более высокого пика с каждой стороны.
        double left = a[size_t(k)], right = a[size_t(k)];
        for (int j = k - 1; j >= 0 && a[size_t(j)] <= a[size_t(k)]; --j)
            left = std::min(left, a[size_t(j)]);
        for (int j = k + 1; j < count && a[size_t(j)] <= a[size_t(k)]; ++j)
            right = std::min(right, a[size_t(j)]);
        if (a[size_t(k)] < 2.0 * std::max(left, right))
            continue;
        // Вершина — парабола по трём точкам в логарифме: у окна Блэкмана так частота точнее доли шага.
        const double y0 = std::log(a[size_t(k) - 1]), y1 = std::log(a[size_t(k)]), y2 = std::log(a[size_t(k) + 1]);
        const double den = y0 - 2 * y1 + y2;
        const double shift = den < 0 ? std::clamp(0.5 * (y0 - y2) / den, -0.5, 0.5) : 0.0;
        picks.push_back({k, (k + shift) * df, a[size_t(k)]});
    }
    std::sort(picks.begin(), picks.end(), [](const Pick &x, const Pick &y) { return x.v > y.v; });
    if (picks.size() > size_t(most))
        picks.resize(size_t(most));

    for (const Pick &pk : picks) {
        double gap = std::numeric_limits<double>::infinity();
        for (const Pick &o : picks) {
            if (&o != &pk)
                gap = std::min(gap, std::fabs(o.f - pk.f));
        }
        Resonance r;
        r.freq = pk.f;
        r.level = pk.v;
        // Кадр: сосед должен лечь за главный лепесток Блэкмана ±3/L (там боковые лепестки −58 дБ), и в кадре —
        // хотя бы четыре периода; при этом кадр не длиннее половины участка, чтобы кадров было несколько.
        double want = std::max(4.0 / gap, 4.0 / pk.f);
        const double longest = T / 2.0;
        if (want > longest) {
            r.rough = true;
            r.needed = 2.0 * want;
            want = longest;
        }
        const size_t frame = std::clamp<size_t>(size_t(std::llround(want / p.dt)), 8, p.u.size());
        fitDecay(p, pk.f, frame, &r);
        out.push_back(r);
    }
    return out;
}

} // namespace tmcspec

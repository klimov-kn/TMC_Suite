// Рефлектограмма — описание в tdrtools.h.
/// @file tdrtools.cpp
/// @brief Реализация `tdrtools.h`.
#include "tdrtools.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "sensortools.h"

namespace tmctdr {

namespace {

constexpr double kLight = 299792458.0;
constexpr double kPi = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
/// Точек спектра в полосе: отражения однозначны на любом расстоянии, которое сигнал проходит за время записи.
constexpr int kLeast = 101, kMost = 2001;

/// Вес частоты: окно Хэннинга по фазовой постоянной, а не по частоте — по ней и идёт преобразование.
double weight(double x, bool smooth)
{
    return smooth ? 0.5 - 0.5 * std::cos(2 * kPi * x) : 1;
}

} // namespace

double Line::cutoff() const
{
    return width > 0 && mode > 0 ? mode * kLight / (2 * width * std::sqrt(eps)) : 0;
}

double Line::beta(double f) const
{
    const double c = cutoff();
    return f > c ? 2 * kPi / kLight * std::sqrt(eps * (f * f - c * c)) : kNaN;
}

double Line::velocity(double f) const
{
    const double c = cutoff();
    return f > c ? kLight / std::sqrt(eps) * std::sqrt(1 - c * c / (f * f)) : kNaN;
}

double Gate::at(double t) const
{
    if (!on())
        return 1;
    const double out = std::max(from - t, t - to);
    return out <= 0 ? 1 : out >= edge ? 0 : 0.5 + 0.5 * std::cos(kPi * out / edge);
}

Response response(const Values &t, const Values &up, const Values &uo, const Line &line, const Gate &gate, double levelDb)
{
    Response r;
    const size_t n = std::min({t.size(), up.size(), uo.size()});
    if (n < 3)
        return r;
    const Values time(t.begin(), t.begin() + long(n)), in(up.begin(), up.begin() + long(n));
    Values out(n);
    for (size_t i = 0; i < n; ++i)
        out[i] = uo[i] * gate.at(t[i]);
    const tmcspec::Part a = tmcspec::cut(time, in, time.front(), time.back());
    const double top = tmcspec::usefulLimit(a, std::pow(10.0, levelDb / 20));
    if (!(a.duration() > 0) || !(top > 0))
        return r;

    // Грубый проход: полоса вокруг наибольшей частоты падающей волны.
    constexpr int kRough = 801;
    const double least = line.cutoff() * 1.02, step = 1.05 * top / (kRough - 1);
    const std::vector<Complex> rough = tmcspec::transform(a, tmcspec::TAPER_NONE, 0, step, kRough);
    int peak = -1;
    for (int k = 1; k < kRough; ++k)
        if (k * step >= least && (peak < 0 || std::abs(rough[size_t(k)]) > std::abs(rough[size_t(peak)])))
            peak = k;
    if (peak < 0 || !(std::abs(rough[size_t(peak)]) > 0))
        return r;
    const double floor = std::abs(rough[size_t(peak)]) * std::pow(10.0, levelDb / 20);
    int lo = peak, hi = peak;
    while (lo > 1 && (lo - 1) * step >= least && std::abs(rough[size_t(lo - 1)]) >= floor)
        --lo;
    while (hi + 1 < kRough && std::abs(rough[size_t(hi + 1)]) >= floor)
        ++hi;
    if (hi - lo < 4)
        return r;

    // Шаг вчетверо мельче 1/T: дальние отражения не накладываются на ближние.
    const double band = (hi - lo) * step;
    const int count = std::clamp(int(std::ceil(4 * band * a.duration())) + 1, kLeast, kMost);
    r.f0 = lo * step;
    r.df = band / (count - 1);
    const std::vector<Complex> x = tmcspec::transform(a, tmcspec::TAPER_NONE, r.f0, r.df, count);
    const std::vector<Complex> y = tmcspec::transform(tmcspec::cut(time, out, time.front(), time.back()), tmcspec::TAPER_NONE, r.f0, r.df, count);
    for (size_t k = 0; k < x.size() && k < y.size(); ++k)
        r.value.push_back(y[k] / x[k]);
    return r;
}

Response sampled(const Values &freq, const std::vector<Complex> &s, const Line &line)
{
    std::vector<std::pair<double, Complex>> p;
    for (size_t k = 0; k < std::min(freq.size(), s.size()); ++k)
        if (std::isfinite(line.beta(freq[k])) && std::isfinite(s[k].real()) && std::isfinite(s[k].imag()))
            p.emplace_back(freq[k], s[k]);
    std::stable_sort(p.begin(), p.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    Response r;
    for (const auto &[f, v] : p) {
        if (!r.freq.empty() && f - r.freq.back() <= 1e-9 * f)
            continue;
        r.freq.push_back(f);
        r.value.push_back(v);
    }
    if (!r.freq.empty())
        r.f0 = r.freq.front();
    return r;
}

double reach(const Response &r, const Line &line, int passes)
{
    if (r.value.size() < 3)
        return 0;
    double most = 0;
    for (size_t k = 1; k < r.value.size(); ++k)
        most = std::max(most, line.beta(r.at(k)) - line.beta(r.at(k - 1)));
    return most > 0 ? 2 * kPi / (passes * most) : 0;
}

Values profile(const Response &r, const Line &line, const Values &z, int passes, bool smooth)
{
    Values out(z.size(), 0);
    const size_t n = r.value.size();
    if (n < 3)
        return out;
    Values beta(n), w(n);
    for (size_t k = 0; k < n; ++k)
        beta[k] = line.beta(r.at(k));
    const double span = beta.back() - beta.front();
    double sum = 0;
    for (size_t k = 0; k < n; ++k) {
        // Интеграл по фазовой постоянной: у отсечки она меняется быстро, и частоты там весят больше.
        const double d = k == 0 ? beta[1] - beta[0] : k + 1 == n ? beta[k] - beta[k - 1] : 0.5 * (beta[k + 1] - beta[k - 1]);
        w[k] = d * weight((beta[k] - beta.front()) / span, smooth);
        sum += w[k];
    }
    for (size_t i = 0; i < z.size(); ++i) {
        Complex a = 0;
        for (size_t k = 0; k < n; ++k)
            a += w[k] * r.value[k] * std::polar(1.0, passes * beta[k] * z[i]);
        out[i] = std::abs(a) / sum;
    }
    return out;
}

double resolution(const Response &r, const Line &line, int passes, bool smooth)
{
    if (r.value.size() < 3)
        return 0;
    // Ширина пика по половине амплитуды: 1,21 и 2 шага 2*pi/(полоса фазовой постоянной).
    return (smooth ? 2.0 : 1.21) * 2 * kPi / (passes * (line.beta(r.upper()) - line.beta(r.f0)));
}

std::vector<Echo> echoes(const Values &z, const Values &level, double floorDb, double apart, int most)
{
    std::vector<Echo> out;
    // Тот же отбор, что у приходов импульса: сильные первыми, ближе `apart` — не считаются.
    for (const tmcsens::Arrival &a : tmcsens::arrivals(z, level, floorDb, apart, most))
        out.push_back({a.time, a.level});
    return out;
}

Gate firstEcho(const Values &t, const Values &envelope, double floorDb, double apart, double after)
{
    Gate g;
    const size_t n = std::min(t.size(), envelope.size());
    const auto index = [&](double time) { return size_t(std::lower_bound(t.begin(), t.begin() + long(n), time) - t.begin()); };
    size_t from = index(after);
    size_t lo = 0, peak = 0, hi = 0;
    bool found = false;
    for (const tmcsens::Arrival &a : tmcsens::arrivals(t, envelope, floorDb, apart, 100)) {
        if (a.time <= after)
            continue;
        const size_t at = index(a.time);
        const size_t least = size_t(std::min_element(envelope.begin() + long(from), envelope.begin() + long(at) + 1) - envelope.begin());
        // Рябь на спаде прежнего отклика — не отражение: огибающая должна подняться хотя бы вдвое.
        if (a.level < 2 * envelope[least])
            continue;
        if (found) {
            hi = least;
            break;
        }
        found = true;
        lo = least;
        peak = from = at;
    }
    if (!found)
        return g;
    const double floor = 0.01 * envelope[peak];
    if (hi == 0)
        for (hi = peak; hi + 1 < n && envelope[hi] > floor;)
            ++hi;
    for (size_t i = peak; i > lo; --i)
        if (envelope[i] <= floor)
            lo = i;
    g.from = t[lo];
    g.to = t[hi];
    g.edge = 0.05 * (g.to - g.from);
    return g;
}

} // namespace tmctdr

// Погонная ЭПР — описание в echotools.h.
/// @file echotools.cpp
/// @brief Разбор файла `.t`, спектр импульса, амплитуда установившейся синусоиды, ширина рассеяния.
///
/// Часть модуля «Общие средства вьюверов». Описание функций — в `echotools.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#echo
#include "echotools.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <string_view>

namespace tmcecho {

namespace {

/// Комплексное число.
using Complex = std::complex<double>;

constexpr double kPi = 3.14159265358979323846;                       ///< Число пи.
constexpr double kLight = 299792458;                                 ///< Скорость света, м/с.
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();    ///< Нечисло.
constexpr double kEdge = 0.1;                                        ///< Доля записи со спадом до нуля.
constexpr double kBand = 0.1;                                        ///< Граница спектра падающей волны, доля наибольшего.
constexpr std::string_view kPortKey = "#TMC_GROTS_Port";             ///< Строка входа: номер блока, шаг, ширина, частота.
constexpr std::string_view kToneKey = "#TMC_GROTS_SigFreq";          ///< Частоты, для которых рассчитан импульс, Гц.
constexpr std::string_view kWideKey = "#TMC_GROTS_Wideband";         ///< Признак импульса.

/// @brief Сигналы одного из входов файла.
struct Port
{
    double block = 0;    ///< Номер блока.
    double width = 0;    ///< Ширина, м.
    double freq = 0;     ///< Частота, Гц.
    Values up;           ///< Падающая волна.
    Values uo;           ///< Отражённая волна.
};

/// @brief Читает следующее число строки.
/// @param[in,out] p      место в строке; переставляется за число
/// @param[in]     end    конец строки
/// @param[out]    value  число
/// @return true — число прочитано.
bool next(const char *&p, const char *end, double *value)
{
    while (p < end && (*p == ' ' || *p == '\t'))
        ++p;
    const auto [stop, code] = std::from_chars(p, end, *value);
    if (code != std::errc())
        return false;
    p = stop;
    return true;
}

/// @brief Вес отсчёта импульса: конец записи плавно сводится к нулю, обрыв эха не даёт ложных колебаний спектра.
/// @param[in] t      время отсчёта, с
/// @param[in] total  длительность записи, с
/// @return Вес от 0 до 1.
double weight(double t, double total)
{
    const double left = (total - t) / (kEdge * total);
    return left >= 1 ? 1 : 0.5 - 0.5 * std::cos(kPi * std::max(0.0, left));
}

/// @brief Спектр импульса на заданных частотах.
/// @param[in] s     сигналы
/// @param[in] u     падающая или отражённая волна
/// @param[in] freq  частоты, Гц
/// @return Суммы Фурье без множителя шага: он сокращается в отношении.
Spectrum transform(const Signal &s, const Values &u, const Values &freq)
{
    constexpr std::size_t kRun = 256;   // поворот накапливает округление: точное значение каждые 256 отсчётов
    const std::size_t n = s.t.size();
    const double start = s.t.front(), dt = (s.t.back() - start) / double(n - 1), total = s.duration();
    Values v(n);
    for (std::size_t i = 0; i < n; ++i)
        v[i] = u[i] * weight(s.t[i], total);
    Spectrum out;
    for (const double f : freq) {
        const double w = -2 * kPi * f;
        const Complex turn = std::polar(1.0, w * dt);
        double re = 0, im = 0;
        for (std::size_t from = 0; from < n; from += kRun) {
            Complex e = std::polar(1.0, w * (start + dt * double(from)));
            for (std::size_t i = from; i < std::min(n, from + kRun); ++i) {
                re += v[i] * e.real();
                im += v[i] * e.imag();
                e = Complex(e.real() * turn.real() - e.imag() * turn.imag(), e.real() * turn.imag() + e.imag() * turn.real());
            }
        }
        out.emplace_back(re, im);
    }
    return out;
}

/// @brief Комплексная амплитуда установившейся синусоиды: наименьшие квадраты с постоянной составляющей.
/// @param[in] s  сигналы
/// @param[in] u  падающая или отражённая волна
/// @param[in] f  частота, Гц
/// @return Амплитуда; NaN — на участке меньше одного периода или отсчётов не хватает.
Complex steady(const Signal &s, const Values &u, double f)
{
    const double total = s.duration(), periods = std::floor(0.25 * total * f + 1e-6);
    if (periods < 1)
        return kNaN;
    const double from = total - periods / f, middle = (from + total) / 2;
    std::array<std::array<double, 4>, 3> a{};   // нормальная система: косинус, синус, постоянная | правая часть
    for (std::size_t i = 0; i < s.t.size(); ++i) {
        if (s.t[i] <= from)
            continue;
        const double w = 2 * kPi * f * (s.t[i] - middle);
        const std::array<double, 4> row = {std::cos(w), std::sin(w), 1, u[i]};
        for (std::size_t r = 0; r < 3; ++r)
            for (std::size_t c = 0; c < 4; ++c)
                a[r][c] += row[r] * row[c];
    }
    for (std::size_t k = 0; k < 3; ++k) {   // матрица положительна: перестановки строк не нужны
        if (!(a[k][k] > 1e-9))
            return kNaN;
        for (std::size_t r = 0; r < 3; ++r) {
            const double m = r == k ? 0 : a[r][k] / a[k][k];
            for (std::size_t c = k; c < 4; ++c)
                a[r][c] -= m * a[k][c];
        }
    }
    return Complex(a[0][3] / a[0][0], -a[1][3] / a[1][1]);
}

/// @brief Отношение `Uo / Up` на тонах набора: наименьшие квадраты с окном Ханна по второй половине записи.
/// @param[in] s     сигналы
/// @param[in] freq  частоты, Гц: берутся те, что есть в наборе
/// @return Отношения; NaN — тона нет в наборе или тоны на этом участке не разделить.
Spectrum tones(const Signal &s, const Values &freq)
{
    const std::size_t n = s.t.size(), from = n / 2, count = s.tones.size(), m = 2 * count;
    const double length = s.t.back() - s.t[from], middle = (s.t.back() + s.t[from]) / 2;
    Spectrum out(freq.size(), kNaN);
    for (std::size_t i = 1; i < count; ++i)
        if ((s.tones[i] - s.tones[i - 1]) * length < 1.5)
            return out;
    // 8 отсчётов на период высшей частоты: больше не нужно.
    const std::size_t step = std::max<std::size_t>(1, std::size_t(double(n - from) / (8 * s.high * length)));
    std::vector<Values> a(m, Values(m + 2));    // нормальная система и две правые части
    Values row(m + 2);
    for (std::size_t i = from; i < n; i += step) {
        const double x = s.t[i] - middle, w = 0.5 + 0.5 * std::cos(2 * kPi * x / length);
        for (std::size_t k = 0; k < count; ++k) {
            row[2 * k] = std::cos(2 * kPi * s.tones[k] * x);
            row[2 * k + 1] = std::sin(2 * kPi * s.tones[k] * x);
        }
        row[m] = s.up[i];
        row[m + 1] = s.uo[i];
        for (std::size_t r = 0; r < m; ++r)
            for (std::size_t c = r; c < m + 2; ++c)
                a[r][c] += w * row[r] * row[c];
    }
    // Матрица симметрична и положительна: исключение по верхнему треугольнику без перестановок.
    for (std::size_t k = 0; k < m; ++k)
        for (std::size_t r = k + 1; r < m; ++r) {
            const double q = a[k][r] / a[k][k];
            for (std::size_t c = r; c < m + 2; ++c)
                a[r][c] -= q * a[k][c];
        }
    for (std::size_t k = m; k-- > 0;)
        for (std::size_t b = m; b < m + 2; ++b) {
            for (std::size_t c = k + 1; c < m; ++c)
                a[k][b] -= a[k][c] * a[c][b];
            a[k][b] /= a[k][k];
        }
    for (std::size_t i = 0; i < freq.size(); ++i)
        for (std::size_t k = 0; k < count; ++k)
            if (std::fabs(s.tones[k] - freq[i]) <= 1e-6 * freq[i])
                out[i] = Complex(a[2 * k][m + 1], -a[2 * k + 1][m + 1]) / Complex(a[2 * k][m], -a[2 * k + 1][m]);
    return out;
}

/// @brief Округляет шаг вверх до 1, 2 или 5, умноженного на степень десяти.
/// @param[in] least  наименьший шаг, больше 0
/// @return Круглый шаг.
double roundStep(double least)
{
    const double power = std::pow(10.0, std::floor(std::log10(least)));
    for (const double k : {1.0, 2.0, 5.0})
        if (k * power >= least * (1 - 1e-9))
            return k * power;
    return 10 * power;
}

} // namespace

Signal parse(const char *text, std::size_t size)
{
    Signal out;
    std::vector<Port> ports;
    std::vector<std::pair<double, double>> row;
    const char *const end = text + size;
    for (const char *p = text; p < end;) {
        const char *const stop = std::find(p, end, '\n');
        const std::string_view line(p, std::size_t(stop - p));
        const bool whole = stop < end;   // без перевода строки последнее число может быть недописано
        const char *q = p;
        p = whole ? stop + 1 : end;
        if (line.substr(0, kPortKey.size()) == kPortKey) {
            q += kPortKey.size();
            Port port;
            double step = 0;
            if (next(q, stop, &port.block) && next(q, stop, &step) && next(q, stop, &port.width) && next(q, stop, &port.freq))
                ports.push_back(port);
        } else if (line.substr(0, kToneKey.size()) == kToneKey) {
            q += kToneKey.size();
            for (double f = 0; next(q, stop, &f) && f > 0;) {
                out.tones.push_back(f);
                out.low = out.low > 0 ? std::min(out.low, f) : f;
                out.high = std::max(out.high, f);
            }
        } else if (line.substr(0, kWideKey.size()) == kWideKey) {
            q += kWideKey.size();
            double flag = 0;
            out.wideband = next(q, stop, &flag) && flag != 0;
        } else if (!ports.empty() && whole && !line.empty() && line[0] != '#' && line[0] != '!') {
            double number = 0, time = 0;
            if (!next(q, stop, &number) || !next(q, stop, &time))
                continue;
            row.assign(ports.size(), {kNaN, kNaN});
            double block = 0, up = 0, uo = 0;
            while (next(q, stop, &block) && next(q, stop, &up) && next(q, stop, &uo))
                for (std::size_t k = 0; k < ports.size(); ++k)
                    if (ports[k].block == block)
                        row[k] = {up, uo};
            if (std::any_of(row.begin(), row.end(), [](const auto &v) { return !std::isfinite(v.first) || !std::isfinite(v.second); }))
                continue;
            out.t.push_back(time);
            for (std::size_t k = 0; k < ports.size(); ++k) {
                ports[k].up.push_back(row[k].first);
                ports[k].uo.push_back(row[k].second);
            }
        }
    }
    double most = 0;
    for (Port &port : ports) {
        double power = 0;
        for (const double v : port.up)
            power += v * v;
        if (power <= most)
            continue;
        most = power;
        out.freq = port.freq;
        out.width = port.width;
        out.up = std::move(port.up);
        out.uo = std::move(port.uo);
    }
    if (most == 0)
        out.t.clear();   // излучающего входа нет
    std::sort(out.tones.begin(), out.tones.end());
    // У многочастотного порта нет частоты согласования: ядро пишет 0.
    if (out.wideband && out.freq == 0 && !out.tones.empty())
        out.freq = (out.low + out.high) / 2;
    return out;
}

bool Signal::tonal() const
{
    if (!wideband || tones.size() < 2 || up.empty())
        return false;
    double all = 0, tail = 0;
    for (std::size_t i = 0; i < up.size(); ++i)
        (i < up.size() / 4 * 3 ? all : tail) = std::max(i < up.size() / 4 * 3 ? all : tail, std::fabs(up[i]));
    return tail > 0.01 * all;
}

Values frequencies(const Signal &s)
{
    if (!s.valid())
        return {};
    if (!s.wideband)
        return {s.freq};
    if (s.tonal())
        return s.tones;
    const double step = 0.5 / s.duration(), nyquist = 0.5 * double(s.t.size() - 1) / (s.t.back() - s.t.front());
    Values scan;
    for (int i = 1; i * step < std::min(5 * s.freq, nyquist); ++i)
        scan.push_back(i * step);
    const Spectrum up = transform(s, s.up, scan);
    if (up.empty())
        return {};
    std::size_t top = 0;
    for (std::size_t i = 0; i < up.size(); ++i)
        if (std::abs(up[i]) > std::abs(up[top]))
            top = i;
    const double least = kBand * std::abs(up[top]);
    std::size_t lo = top, hi = top;
    while (lo > 0 && std::abs(up[lo - 1]) >= least)
        --lo;
    while (hi + 1 < up.size() && std::abs(up[hi + 1]) >= least)
        ++hi;
    if (hi == lo)
        return {scan[top]};
    const double grid = roundStep((scan[hi] - scan[lo]) / 125);
    Values out;
    for (double k = std::ceil(scan[lo] / grid - 1e-9); k * grid <= scan[hi] * (1 + 1e-12); ++k)
        out.push_back(k * grid);
    return out;
}

Spectrum reflection(const Signal &s, const Values &freq)
{
    if (!s.valid())
        return Spectrum(freq.size(), kNaN);
    Spectrum out;
    if (!s.wideband) {
        for (const double f : freq)
            out.push_back(steady(s, s.uo, f) / steady(s, s.up, f));
        return out;
    }
    if (s.tonal())
        return tones(s, freq);
    const Spectrum up = transform(s, s.up, freq);
    out = transform(s, s.uo, freq);
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] /= up[i];
    return out;
}

double echoWidth(double freq, double width, std::complex<double> object, std::complex<double> empty)
{
    return 2 * kPi * freq / kLight * width * width * std::norm(object - empty);
}

double mean(const Values &x, const Values &sigma, double from, double to)
{
    const double slack = 1e-9 * std::max(std::fabs(from), std::fabs(to));
    double sum = 0;
    int count = 0;
    for (std::size_t i = 0; i < std::min(x.size(), sigma.size()); ++i) {
        if (x[i] < from - slack || x[i] > to + slack || !std::isfinite(sigma[i]))
            continue;
        sum += sigma[i];
        ++count;
    }
    return count ? sum / count : kNaN;
}

double decibels(double sigma)
{
    return 10 * std::log10(sigma);
}

} // namespace tmcecho

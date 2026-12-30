// Дальний датчик — описание в fartools.h.
/// @file fartools.cpp
/// @brief Реализация `fartools.h`.
#include "fartools.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace tmcfar {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kC = 299792458.0;
/// Из амплитуды файла в В/м: ядро умножает U на sqrt(Delta*1,0682/3)*Delta/sqrt(lambda) (калибровка сеточной функции
/// Грина, CFieldIntegrated::AddDirectionalPatternFileOneEmitter), поле датчика E = U*sqrt(sqrt(2)*Z0*Delta), а излучатель
/// двумерной задачи создаёт E*Delta/(2*sqrt(lambda*R)). Шаг сетки и длина волны сокращаются.
const double kField = std::sqrt(1.4142135623730951 * TMC_SENSOR_Z0) * std::sqrt(3.0 / (0.999996 / 0.9361811)) / 2;

/// Число после `key` в пределах строки.
bool number(const char *&s, const char *end, const char *key, double *v)
{
    const std::size_t n = std::strlen(key);
    const char *p = std::search(s, end, key, key + n);
    if (p == end)
        return false;
    p += n;
    while (p < end && (*p == ' ' || *p == '='))
        ++p;
    char *stop = nullptr;
    *v = std::strtod(p, &stop);
    if (stop == p || stop > end)
        return false;
    s = stop;
    return true;
}

void add(std::string &out, const char *format, double v)
{
    char b[48];
    out.append(b, std::size_t(std::snprintf(b, sizeof b, format, v)));
}

} // namespace

Array readArray(const char *data, size_t size)
{
    Array a;
    const std::string text(data, size);   // strtod нужен завершающий ноль
    const char *s = text.c_str(), *const last = s + text.size();
    for (int line = 0; s < last; ++line) {
        const char *eol = std::find(s, last, '\n');
        const char *p = s;
        if (line == 0) {
            double ghz = 0;
            if (!number(p, eol, "Frequence", &ghz) || !(ghz > 0))
                return a;
            a.freq = ghz * 1e9;
        } else if (line >= 3 && std::find_if(s, eol, [](char c) { return c > ' '; }) != eol) {
            double x, y, amp, phase, lo, hi;
            if (!number(p, eol, "X", &x) || !number(p, eol, "Y", &y) || !number(p, eol, "Amplitude", &amp) || !number(p, eol, "Faza", &phase)
                || !number(p, eol, "FiMin", &lo) || !number(p, eol, "FiMax", &hi))
                return a;
            const char *form = std::find(p, eol, ';');
            std::string f;
            for (; form < eol; ++form)
                if (*form > ' ' && *form != ';')
                    f += *form;
            const int k = f == "1." || f == "1" ? 0 : f == "cos(f)" ? 1 : f == "sin(f)" ? 2 : -1;
            if (k < 0)
                return a;
            x *= 1e-3;
            y *= 1e-3;
            if (line == 3) {
                a.box[0] = a.box[1] = x;
                a.box[2] = a.box[3] = y;
            }
            a.box[0] = std::min(a.box[0], x);
            a.box[1] = std::max(a.box[1], x);
            a.box[2] = std::min(a.box[2], y);
            a.box[3] = std::max(a.box[3], y);
            if (amp != 0) {
                // Середина сектора излучения — наружная нормаль стороны контура.
                const double middle = (lo + hi) * kPi / 360, nx = std::round(std::cos(middle)), ny = std::round(std::sin(middle));
                const Emitter *old = a.emitters.empty() ? nullptr : &a.emitters.back();
                if (!old || old->x != x || old->y != y || old->nx != nx || old->ny != ny) {
                    Emitter e;
                    e.x = x;
                    e.y = y;
                    e.nx = nx;
                    e.ny = ny;
                    a.emitters.push_back(e);
                }
                Emitter &e = a.emitters.back();
                const Complex v = std::polar(amp, phase * kPi / 180);
                if (k == 0)
                    e.e += v;
                else
                    e.h += v * (k == 1 ? nx : ny);
            }
        }
        s = eol + 1;
    }
    a.valid = !a.emitters.empty();
    return a;
}

Complex fieldAt(const Array &a, double x, double y)
{
    const double k = 2 * kPi * a.freq / kC;
    Complex sum = 0;
    for (const Emitter &e : a.emitters) {
        const double dx = x - e.x, dy = y - e.y, d = std::hypot(dx, dy);
        if (!(d > 0))
            continue;
        sum += (e.e * ((dx * e.nx + dy * e.ny) / d) + e.h) * std::polar(1 / std::sqrt(d), -std::fmod(k * d, 2 * kPi));
    }
    return sum * std::polar(kField, kPi / 4);
}

double contourPower(const Array &a)
{
    // Шаг контура — расстояние между соседними точками одной стороны; медиана не замечает округления координат в файле.
    Values steps;
    for (size_t i = 1; i < a.emitters.size(); ++i) {
        const Emitter &p = a.emitters[i - 1], &q = a.emitters[i];
        if (p.nx == q.nx && p.ny == q.ny)
            steps.push_back(std::hypot(q.x - p.x, q.y - p.y));
    }
    if (steps.empty())
        return NAN;
    std::nth_element(steps.begin(), steps.begin() + long(steps.size() / 2), steps.end());
    const double delta = steps[steps.size() / 2];
    double sum = 0;
    for (const Emitter &e : a.emitters)
        sum += (e.e * std::conj(e.h)).real();
    // Поле на контуре: E = e*kField*2*sqrt(lambda)/Delta; поток — Re(E*conj(H))/2 на длине Delta.
    return sum * 2 * kField * kField * (kC / a.freq) / (delta * TMC_SENSOR_Z0);
}

double farPower(const Array &a, int angles)
{
    const double k = 2 * kPi * a.freq / kC;
    double sum = 0;
    for (int i = 0; i < angles; ++i) {
        const double c = std::cos(2 * kPi * i / angles), s = std::sin(2 * kPi * i / angles);
        Complex u = 0;
        for (const Emitter &e : a.emitters)
            u += (e.e * (c * e.nx + s * e.ny) + e.h) * std::polar(1.0, k * (e.x * c + e.y * s));
        sum += std::norm(u);
    }
    return sum * kField * kField * kPi / angles / TMC_SENSOR_Z0;
}

Complex tone(const Values &t, const Values &u, double freq, double from, double to)
{
    if (t.size() < 2 || !(to > from))
        return 0;
    const double dt = (t.back() - t.front()) / double(t.size() - 1), w = 2 * kPi * freq;
    Complex sum = 0;
    // В .t семь цифр: граница окна сравнивается с допуском в сотую шага.
    for (std::size_t i = 0; i < t.size() && t[i] < to - 0.01 * dt; ++i)
        if (t[i] >= from - 0.01 * dt)
            sum += std::polar(u[i], -std::fmod(w * t[i], 2 * kPi));
    return sum * (2 * dt / (to - from));
}

double windowEnd(double from, double to, double freq, const Values &tones)
{
    bool whole = tones.size() > 1;
    for (size_t i = 1; i < tones.size(); ++i) {
        const double d = std::fabs(tones[i] - tones[i - 1]) * (to - from);
        whole = whole && d >= 0.5 && std::fabs(d - std::round(d)) <= 0.01;
    }
    if (whole)
        return to;
    return freq > 0 ? from + std::floor((to - from) * freq + 0.9999) / freq : to;
}

double step(const Values &freq)
{
    if (freq.size() < 8)
        return 0;
    const double df = (freq.back() - freq.front()) / double(freq.size() - 1);
    for (std::size_t i = 0; i < freq.size(); ++i)
        if (!(std::fabs(freq[i] - freq[0] - df * double(i)) < 0.02 * df))
            return 0;
    return df;
}

std::vector<Complex> Job::spectrum() const
{
    std::vector<Complex> c(incident.size());
    if (pulse == Pulse::AsCalculated) {
        // Импульс: 2*U(f)*df = tone*window*df; периодический набор частот: window = 1/df, множитель 1.
        for (std::size_t k = 0; k < c.size(); ++k)
            c[k] = incident[k] * (window * df);
        return c;
    }
    const double centre = 0.5 * (freq.front() + freq.back()), half = 0.5 * (freq.back() - freq.front()), width = half / std::sqrt(std::log(10.0));
    const double at = 3 / (kPi * width);    // к нулю времени огибающая спадает до exp(-9)
    double sum = 0;
    for (std::size_t k = 0; k < c.size(); ++k) {
        const double q = (freq[k] - centre) / width, a = std::exp(-q * q);
        c[k] = std::polar(a, -std::fmod(2 * kPi * freq[k] * at, 2 * kPi));
        sum += a;
    }
    for (Complex &v : c)
        v /= sum;
    return c;
}

Values synthesize(const std::vector<Complex> &c, double f0, double df, double t0, double dt, size_t count)
{
    Values u(count, 0.0);
    for (std::size_t k = 0; k < c.size(); ++k) {
        const double f = f0 + df * double(k);
        const Complex turn = std::polar(1.0, 2 * kPi * f * dt);
        Complex v = 0;
        for (std::size_t n = 0; n < count; ++n) {
            if (n % 256 == 0)   // накопленное округление не растёт
                v = c[k] * std::polar(1.0, 2 * kPi * std::fmod(f * (t0 + dt * double(n)), 1.0));
            u[n] += v.real();
            v *= turn;
        }
    }
    return u;
}

std::string signalFile(const Job &job, int block)
{
    const std::vector<Complex> c = job.spectrum();
    std::vector<Complex> r(c.size());
    double most = 0;
    for (const Complex &v : job.incident)
        most = std::max(most, std::abs(v));
    for (std::size_t k = 0; k < c.size(); ++k)
        r[k] = std::abs(job.incident[k]) > 1e-6 * most ? job.reflected[k] / job.incident[k] * c[k] : Complex(0);
    const double dt = 1 / (40 * job.freq.back());
    const std::size_t n = std::size_t(job.period() / dt);
    const Values up = synthesize(c, job.freq.front(), job.df, 0, dt, n), uo = synthesize(r, job.freq.front(), job.df, 0, dt, n);
    const double centre = 0.5 * (job.freq.front() + job.freq.back());
    std::string out = "#TMC_GraphicsOutputSignalFile FormVer2.0 2000 \n";
    out += kMark;
    add(out, "\n#TMC_GROTS_Freq %.10g\n", centre);
    out += "#TMC_GROTS_InpNum -2\n!nT\tnBlock\tUp\tUo\n";
    for (std::size_t i = 0; i < n; ++i) {
        char b[96];
        out.append(b, std::size_t(std::snprintf(b, sizeof b, "%9d %.9e %3d %14.7g %14.7g\n", int(i), double(i) * dt, block, up[i], uo[i])));
    }
    return out;
}

std::string sensorFile(const Job &job, const Far &place, const std::vector<std::vector<Complex>> &field, double start)
{
    const std::vector<Complex> c = job.spectrum();
    double most = 0;
    for (const Complex &v : job.incident)
        most = std::max(most, std::abs(v));
    const double dt = 1 / ((place.arc ? 16 : 40) * job.freq.back()), delta = std::sqrt(2.0) * kC * dt;
    const std::size_t n = std::size_t(job.period() / dt);
    std::string out = TMC_SENSOR_FILE_ID "\n";
    out += kMark;
    out += "\n!NAME " + place.name + "\n!KIND " + (place.arc ? "ARC" : "POINT") + "\n!KERNEL " + (job.xKernel ? "X" : "H") + "\n!SHOW \n";
    add(out, "!FREQ %.10g\n", 0.5 * (job.freq.front() + job.freq.back()));
    add(out, "!DELTA %.17g\n", delta);
    add(out, "!DT %.17g\n", dt);
    out += "!SCALE 1\n!LONGUNIT mm 0.001\n!TIMEUNIT ns 1e-09\n";
    if (place.arc) {
        add(out, "!ARC %.10g", place.xc);
        add(out, " %.10g", place.yc);
        add(out, " %.10g\n", place.r);
    }
    std::vector<Values> column;
    for (std::size_t i = 0; i < place.angle.size(); ++i) {
        const double fi = place.angle[i] * kPi / 180;
        add(out, "!P %.10g", place.xc + place.r * std::cos(fi));
        add(out, " %.10g", place.yc + place.r * std::sin(fi));
        add(out, " %.10g 1 0 0\n", place.angle[i]);
        std::vector<Complex> e(c.size());
        for (std::size_t k = 0; k < c.size(); ++k)
            e[k] = std::abs(job.incident[k]) > 1e-6 * most ? field[k][i] / job.incident[k] * c[k] : Complex(0);
        column.push_back(synthesize(e, job.freq.front(), job.df, start, dt, n));
        if (place.arc)
            continue;
        // Волна уходит от центра: H = E/Z0 поперёк луча. Разности соседей записываются так, чтобы CTmcSensorField
        // восстановил её точно, вместе со средним двух подтактов.
        const double q = 0.5 * kC * dt / delta;
        for (std::size_t k = 0; k < c.size(); ++k) {
            const double half = kPi * job.freq[k] * dt;
            e[k] *= std::polar(-1 / (q * std::cos(half)), half);
        }
        const Values s = synthesize(e, job.freq.front(), job.df, start, dt, n);
        for (const double part : {std::cos(fi), std::sin(fi)}) {
            column.push_back(s);
            for (double &v : column.back())
                v *= part;
        }
    }
    out += "!DATA nT t[s] ";
    out += place.arc ? "U of every point\n" : "U SX SY\n";
    for (std::size_t j = 0; j < n; ++j) {
        add(out, "%.0f", double(j));
        add(out, " %.12g", start + double(j) * dt);
        for (const Values &v : column)
            add(out, " %.6g", v[j]);
        out += '\n';
    }
    return out;
}

} // namespace tmcfar

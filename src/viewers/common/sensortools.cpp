// Датчики поля: чтение .sns и обработка — описание в sensortools.h.
/// @file sensortools.cpp
/// @brief Реализация `sensortools.h`.
#include "sensortools.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace tmcsens {

namespace {

using Complex = std::complex<double>;
constexpr double kPi = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

std::size_t powerOfTwo(std::size_t n)
{
    std::size_t m = 1;
    while (m < n)
        m <<= 1;
    return m;
}

int largest(const Values &v)
{
    int best = -1;
    for (int i = 0; i < int(v.size()); ++i)
        if (std::isfinite(v[i]) && (best < 0 || std::fabs(v[i]) > std::fabs(v[best])))
            best = i;
    return best;
}

/// Время пересечения уровня между точками i и i + 1.
double crossing(const Values &t, const Values &v, int i, double level)
{
    const double d = v[i + 1] - v[i];
    return d == 0 ? t[i] : t[i] + (level - v[i]) / d * (t[i + 1] - t[i]);
}

} // namespace

// --- чтение ---

void Sensor::parseLine(const char *s)
{
    if (m_first) {
        m_first = false;
        m_valid = std::strncmp(s, TMC_SENSOR_FILE_ID, std::strlen(TMC_SENSOR_FILE_ID)) == 0;
        return;
    }
    if (!m_valid || !*s)
        return;
    if (*s == '!') {
        std::istringstream in(s + 1);
        in.imbue(std::locale::classic());
        std::string key;
        in >> key;
        if (key == "NAME")
            in >> name;
        else if (key == "KIND") {
            std::string k;
            in >> k;
            kind = k == "ARC" ? Kind::Arc : k == "LINE" ? Kind::Line : Kind::Point;
        } else if (key == "KERNEL") {
            std::string k;
            in >> k;
            xKernel = k == "X";
        } else if (key == "SHOW")
            in >> show;
        else if (key == "FREQ")
            in >> freq;
        else if (key == "DELTA")
            in >> delta;
        else if (key == "DT")
            in >> dt;
        else if (key == "SCALE")
            in >> scale;
        else if (key == "LONGUNIT")
            in >> longName >> longUnit;
        else if (key == "TIMEUNIT")
            in >> timeName >> timeUnit;
        else if (key == "ARC")
            in >> arc[0] >> arc[1] >> arc[2];
        else if (key == "LINE")
            in >> line[0] >> line[1] >> line[2] >> line[3];
        else if (key == "P") {
            Place p;
            in >> p.x >> p.y >> p.angle >> p.medium.dEps >> p.medium.dY >> p.medium.dPlasma;
            if (in)
                places.push_back(p);
        } else if (key == "DATA") {
            m_header = dt > 0 && delta > 0 && (kind == Kind::Line || !places.empty());
            m_valid = m_header;
            column.assign(kind == Kind::Point ? 3 : kind == Kind::Arc ? places.size() : 1, {});
        }
        return;
    }
    if (!m_header)
        return;
    char *end = nullptr;
    std::strtol(s, &end, 10);
    const double time = std::strtod(end, &end);
    // Строка принимается целиком: недописанная или испорченная — пропускается.
    static thread_local Values row;
    row.clear();
    for (std::size_t k = 0; k < column.size(); ++k) {
        char *next = nullptr;
        const double v = std::strtod(end, &next);
        if (next == end)
            return;
        end = next;
        row.push_back(v);
    }
    if (!t.empty() && !(time > t.back()))
        return;
    t.push_back(time);
    for (std::size_t k = 0; k < column.size(); ++k)
        column[k].push_back(row[k]);
}

void Sensor::feed(const char *data, size_t size)
{
    const char *const last = data + size;
    while (data < last) {
        const char *eol = static_cast<const char *>(std::memchr(data, '\n', size_t(last - data)));
        m_rest.append(data, eol ? eol : last);
        if (!eol)
            return;
        if (!m_rest.empty() && m_rest.back() == '\r')
            m_rest.pop_back();
        parseLine(m_rest.c_str());
        m_rest.clear();
        data = eol + 1;
    }
}

Ports readPorts(const char *data, size_t size)
{
    Ports p;
    std::vector<std::pair<int, double>> widths;
    const std::string text(data, size);
    const char *s = text.c_str(), *const last = s + text.size();
    while (s < last) {
        const char *eol = std::strchr(s, '\n');
        const bool whole = eol != nullptr;
        if (!eol)
            eol = last;
        const char *c = s;
        while (c < eol && (*c == ' ' || *c == '\t'))
            ++c;
        int block = 0;
        double step = 0, width = 0;
        if (*c == '#' && std::sscanf(c, "#TMC_GROTS_Port %d %lg %lg", &block, &step, &width) == 3)
            widths.emplace_back(block, width);
        if (c < eol && *c >= '0' && *c <= '9') {
            const std::string line(c, eol);
            char *e = nullptr;
            std::strtol(line.c_str(), &e, 10);
            const double time = std::strtod(e, &e);
            std::vector<std::pair<int, std::pair<double, double>>> v;
            for (;;) {
                char *n1 = nullptr, *n2 = nullptr, *n3 = nullptr;
                const int block = int(std::strtol(e, &n1, 10));
                if (n1 == e)
                    break;
                const double up = std::strtod(n1, &n2), uo = std::strtod(n2, &n3);
                if (n2 == n1 || n3 == n2)
                    break;
                v.push_back({block, {up, uo}});
                e = n3;
            }
            if (p.port.empty() && whole)
                for (const auto &b : v) {
                    Port q;
                    q.block = b.first;
                    for (const auto &w : widths)
                        if (w.first == b.first)
                            q.width = w.second;
                    p.port.push_back(q);
                }
            if (!v.empty() && v.size() == p.port.size() && (p.t.empty() || time > p.t.back())) {
                p.t.push_back(time);
                for (std::size_t i = 0; i < v.size(); ++i) {
                    p.port[i].up.push_back(v[i].second.first);
                    p.port[i].uo.push_back(v[i].second.second);
                }
            }
        }
        s = eol + 1;
    }
    return p;
}

int Ports::source() const
{
    int best = -1;
    double most = 0;
    for (int i = 0; i < int(port.size()); ++i) {
        double w = 0;
        for (const double v : port[i].up)
            w += v * v;
        if (w > most) {
            most = w;
            best = i;
        }
    }
    return best;
}

// --- поле ---

Field field(const Sensor &s, double amplitude)
{
    Field f;
    if (s.kind != Kind::Point || s.column.size() != 3 || s.places.empty())
        return f;
    CTmcSensorField q(s.xKernel, 299792458.0 * s.dt / s.delta, s.scale * amplitude);
    f.t = s.t;
    f.impedance = TMC_SENSOR_Z0 / std::sqrt(std::max(1e-12, s.places[0].medium.dEps));
    const std::size_t n = s.t.size();
    for (Values *v : {&f.ex, &f.ey, &f.ez, &f.hx, &f.hy, &f.hz, &f.sx, &f.sy})
        v->reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        q.Step(s.column[0][i], s.column[1][i], s.column[2][i]);
        f.ex.push_back(q.Ex());
        f.ey.push_back(q.Ey());
        f.ez.push_back(q.Ez());
        f.hx.push_back(q.Hx());
        f.hy.push_back(q.Hy());
        f.hz.push_back(q.Hz());
        f.sx.push_back(q.Sx());
        f.sy.push_back(q.Sy());
    }
    return f;
}

Values magnitude(const Values &a, const Values &b)
{
    Values m(std::min(a.size(), b.size()));
    for (std::size_t i = 0; i < m.size(); ++i)
        m[i] = std::hypot(a[i], b[i]);
    return m;
}

Values principal(const Values &a, const Values &b, double *angle, const Values *like)
{
    double aa = 0, bb = 0, ab = 0;
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        aa += a[i] * a[i];
        bb += b[i] * b[i];
        ab += a[i] * b[i];
    }
    const double fi = 0.5 * std::atan2(2 * ab, aa - bb), c = std::cos(fi), s = std::sin(fi);
    Values u(n);
    for (std::size_t i = 0; i < n; ++i)
        u[i] = a[i] * c + b[i] * s;
    double same = 0;
    for (std::size_t i = 0; like && i < std::min(n, like->size()); ++i)
        same += u[i] * (*like)[i];
    if (same < 0)
        for (double &v : u)
            v = -v;
    if (angle)
        *angle = fi * 180 / kPi;
    return u;
}

double flowAngle(const Field &f, double *density)
{
    double x = 0, y = 0;
    for (std::size_t i = 0; i < f.sx.size(); ++i) {
        x += f.sx[i];
        y += f.sy[i];
    }
    const double dt = f.t.size() > 1 ? (f.t.back() - f.t.front()) / double(f.t.size() - 1) : 0;
    if (density)
        *density = std::hypot(x, y) * dt;
    return std::hypot(x, y) > 0 ? std::atan2(y, x) * 180 / kPi : kNaN;
}

void split(const Field &f, double degrees, Values &forward, Values &backward)
{
    const double nx = std::cos(degrees * kPi / 180), ny = std::sin(degrees * kPi / 180);
    const std::size_t n = f.t.size();
    forward.assign(n, 0);
    backward.assign(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        // H-ядро: Ez и поперечная часть H = n x E/Z; X-ядро: поперечная часть E и Hz.
        const double e = f.ez[i] - ny * f.ex[i] + nx * f.ey[i];
        const double h = f.hz[i] + ny * f.hx[i] - nx * f.hy[i];
        forward[i] = 0.5 * (e + f.impedance * h);
        backward[i] = 0.5 * (e - f.impedance * h);
    }
}

// --- сигнал ---

std::vector<Complex> analytic(const Values &u)
{
    const std::size_t n = u.size();
    if (!n)
        return {};
    const std::size_t m = powerOfTwo(2 * n);   // с запасом нулей: конец записи не влияет на начало
    std::vector<Complex> a(m);
    for (std::size_t i = 0; i < n; ++i)
        a[i] = std::isfinite(u[i]) ? u[i] : 0;
    tmcspec::fft(a, -1);
    for (std::size_t k = 1; k < m / 2; ++k)
        a[k] *= 2;
    for (std::size_t k = m / 2 + 1; k < m; ++k)
        a[k] = 0;
    tmcspec::fft(a, 1);
    a.resize(n);
    for (Complex &v : a)
        v /= double(m);
    return a;
}

Values envelope(const Values &u)
{
    const std::vector<Complex> a = analytic(u);
    Values e(a.size());
    for (std::size_t i = 0; i < e.size(); ++i)
        e[i] = std::abs(a[i]);
    return e;
}

Values instantFrequency(const Values &u, double dt, double relative)
{
    const std::vector<Complex> a = analytic(u);
    Values f(a.size(), kNaN);
    double most = 0;
    for (const Complex &v : a)
        most = std::max(most, std::abs(v));
    for (std::size_t i = 1; i + 1 < a.size(); ++i)
        if (most > 0 && std::abs(a[i]) >= relative * most && dt > 0)
            f[i] = std::arg(a[i + 1] * std::conj(a[i - 1])) / (4 * kPi * dt);
    return f;
}

Values instantPhase(const Values &u, double relative)
{
    const std::vector<Complex> a = analytic(u);
    Values p(a.size(), kNaN);
    double most = 0;
    for (const Complex &v : a)
        most = std::max(most, std::abs(v));
    for (std::size_t i = 0; i < a.size(); ++i)
        if (most > 0 && std::abs(a[i]) >= relative * most)
            p[i] = std::arg(a[i]) * 180 / kPi;
    return p;
}

Values accumulate(const Values &u, double dt)
{
    Values w(u.size(), 0);
    for (std::size_t i = 1; i < u.size(); ++i)
        w[i] = w[i - 1] + 0.5 * dt * (u[i] + u[i - 1]);
    return w;
}

Values smooth(const Values &u, double dt, double window)
{
    const int n = int(u.size()), half = dt > 0 ? int(std::lround(0.5 * window / dt)) : 0;
    if (half < 1)
        return u;
    Values sum(u.size() + 1, 0), v(u.size());
    for (int i = 0; i < n; ++i)
        sum[i + 1] = sum[i] + u[i];
    for (int i = 0; i < n; ++i) {
        const int a = std::max(0, i - half), b = std::min(n, i + half + 1);
        v[i] = (sum[b] - sum[a]) / (b - a);
    }
    return v;
}

Values derivative(const Values &u, double dt)
{
    const int n = int(u.size());
    Values d(u.size(), 0);
    for (int i = 0; i < n && n > 1 && dt > 0; ++i) {
        const int a = std::max(0, i - 1), b = std::min(n - 1, i + 1);
        d[i] = (u[b] - u[a]) / ((b - a) * dt);
    }
    return d;
}

Pulse pulse(const Values &t, const Values &u, double dt)
{
    Pulse p;
    const int n = int(std::min(t.size(), u.size()));
    const int k = largest(u);
    if (n < 4 || k < 0 || !(std::fabs(u[k]) > 0) || !(dt > 0))
        return p;
    p.peak = std::fabs(u[k]);
    p.peakTime = t[k];
    const Values env = envelope(u);
    const int m = largest(env);
    p.top = env[m];
    p.topTime = t[m];
    double w = 0, wt = 0;
    for (int i = 0; i < n; ++i) {
        w += u[i] * u[i];
        wt += u[i] * u[i] * t[i];
    }
    p.energy = w * dt;
    p.centroid = wt / w;
    p.left = env[n - 1] / p.top;
    double t10 = kNaN;
    for (int i = 0; i < m; ++i)
        if (env[i] < 0.1 * p.top && env[i + 1] >= 0.1 * p.top) {
            t10 = crossing(t, env, i, 0.1 * p.top);
            break;
        }
    p.arrival = std::isnan(t10) ? t[0] : t10;
    // Фронт — у того подъёма, который ведёт к максимуму.
    const auto shape = [&](const Values &a, int at, double top) {
        double a90 = kNaN, a10 = kNaN, lo = kNaN, hi = kNaN;
        for (int i = at - 1; i >= 0 && std::isnan(a10); --i) {
            if (std::isnan(a90) && a[i] < 0.9 * top)
                a90 = crossing(t, a, i, 0.9 * top);
            if (std::isnan(lo) && a[i] < 0.5 * top)
                lo = crossing(t, a, i, 0.5 * top);
            if (a[i] < 0.1 * top)
                a10 = crossing(t, a, i, 0.1 * top);
        }
        for (int i = at; i + 1 < n; ++i)
            if (a[i + 1] < 0.5 * top) {
                hi = crossing(t, a, i, 0.5 * top);
                break;
            }
        p.rise = a90 - a10;
        p.width = hi - lo;
    };
    shape(env, m, p.top);
    const double envelopeWidth = p.width;
    // На длительности меньше одного колебания огибающая шире самого импульса: у импульса без несущей мерится он сам.
    double slope = 0;
    for (int i = 1; i < n; ++i)
        slope += (u[i] - u[i - 1]) * (u[i] - u[i - 1]);
    if (std::sqrt(slope / w) / (2 * kPi * dt) * envelopeWidth < 0.9) {
        Values size(u.begin(), u.begin() + n);
        for (double &v : size)
            v = std::fabs(v);
        shape(size, k, p.peak);
    }
    if (!std::isnan(envelopeWidth)) {
        double tail = 0;
        for (int i = 0; i < n; ++i)
            if (t[i] > p.topTime + 2 * envelopeWidth)
                tail += u[i] * u[i];
        p.tail = tail / w;
    }
    // Спектр: средняя частота энергии и полоса -10 дБ.
    const tmcspec::Part part = tmcspec::cut(t, u, -INFINITY, INFINITY);
    const double top = std::min(0.5 / dt, 1.5 * tmcspec::usefulLimit(part, 0.001));
    if (top > 0) {
        const Spectrum s = spectrum(t[0], u, dt, top, 2048);
        Values amp(s.value.size());
        double a = 0, b = 0;
        for (std::size_t i = 0; i < amp.size(); ++i) {
            amp[i] = std::abs(s.value[i]);
            a += amp[i] * amp[i];
            b += amp[i] * amp[i] * s.df * double(i);
        }
        const tmcspec::Peak q = tmcspec::highest(amp, 0, s.df, -10);
        p.centre = a > 0 ? b / a : kNaN;
        p.low = q.low;
        p.high = q.high;
    }
    return p;
}

std::vector<Arrival> arrivals(const Values &t, const Values &env, double floorDb, double apart, int most)
{
    const int n = int(std::min(t.size(), env.size()));
    const int m = largest(env);
    std::vector<Arrival> all, out;
    if (m < 0 || !(env[m] > 0))
        return out;
    const double floor = env[m] * std::pow(10.0, floorDb / 20);
    for (int i = 1; i + 1 < n; ++i)
        if (env[i] >= floor && env[i] > env[i - 1] && env[i] >= env[i + 1])
            all.push_back({t[i], env[i]});
    std::sort(all.begin(), all.end(), [](const Arrival &a, const Arrival &b) { return a.level > b.level; });
    for (const Arrival &a : all) {
        if (int(out.size()) >= most)
            break;
        bool free = true;
        for (const Arrival &b : out)
            free = free && std::fabs(a.time - b.time) >= apart;
        if (free)
            out.push_back(a);
    }
    std::sort(out.begin(), out.end(), [](const Arrival &a, const Arrival &b) { return a.time < b.time; });
    return out;
}

Match match(double ta, const Values &a, double tb, const Values &b, double dt)
{
    Match r;
    double wa = 0, wb = 0;
    for (const double v : a)
        wa += v * v;
    for (const double v : b)
        wb += v * v;
    if (!(wa > 0) || !(wb > 0) || !(dt > 0))
        return r;
    const std::size_t m = powerOfTwo(a.size() + b.size());
    std::vector<Complex> x(m), y(m);
    std::copy(a.begin(), a.end(), x.begin());
    std::copy(b.begin(), b.end(), y.begin());
    tmcspec::fft(x, -1);
    tmcspec::fft(y, -1);
    for (std::size_t i = 0; i < m; ++i)
        x[i] *= std::conj(y[i]);
    tmcspec::fft(x, 1);
    std::size_t k = 0;
    for (std::size_t i = 0; i < m; ++i)
        if (std::fabs(x[i].real()) > std::fabs(x[k].real()))
            k = i;
    const double c = x[k].real() / double(m) / std::sqrt(wa * wb);
    r.fidelity = std::min(1.0, std::fabs(c));
    r.inverted = c < 0;
    // Доля шага — по параболе через соседей.
    const double l = std::fabs(x[(k + m - 1) % m].real()), q = std::fabs(x[k].real()), h = std::fabs(x[(k + 1) % m].real());
    const double bend = l - 2 * q + h, shift = bend < 0 ? 0.5 * (l - h) / bend : 0;
    const double lag = k < a.size() ? double(k) : double(k) - double(m);
    r.delay = ta - tb + (lag + shift) * dt;
    return r;
}

Spectrum spectrum(double t0, const Values &u, double dt, double fMax, int count)
{
    Spectrum s;
    if (u.empty() || count < 2 || !(fMax > 0) || !(dt > 0))
        return s;
    tmcspec::Part p;
    p.u = u;
    p.dt = dt;
    p.start = t0;
    s.df = fMax / (count - 1);
    s.value = tmcspec::transform(p, tmcspec::TAPER_NONE, 0, s.df, count);
    // transform делит на число точек (амплитуда синусоиды) и считает фазу от начала участка.
    const double k = 0.5 * p.duration();
    for (std::size_t i = 0; i < s.value.size(); ++i)
        s.value[i] *= std::polar(k, -std::fmod(2 * kPi * s.df * double(i) * t0, 2 * kPi));
    return s;
}

Band band(const Spectrum &s)
{
    Band r;
    const int n = int(s.value.size());
    Values a(s.value.size());
    for (int i = 0; i < n; ++i)
        a[i] = std::abs(s.value[i]);
    const int m = largest(a);
    if (n < 3 || m < 0 || !(a[m] > 0))
        return r;
    r.peak = s.df * m;
    if (m > 0 && m + 1 < n) {
        // Вершина между точками — по параболе.
        const double d = a[m - 1] - 2 * a[m] + a[m + 1];
        if (d < 0)
            r.peak += s.df * 0.5 * (a[m - 1] - a[m + 1]) / d;
    }
    const auto edges = [&](double level, double &low, double &high) {
        low = 0;
        for (int i = m; i > 0; --i)
            if (a[i - 1] < level) {
                low = s.df * (i - (a[i] - level) / (a[i] - a[i - 1]));
                break;
            }
        for (int i = m; i + 1 < n; ++i)
            if (a[i + 1] < level) {
                high = s.df * (i + (a[i] - level) / (a[i] - a[i + 1]));
                break;
            }
    };
    edges(a[m] * std::pow(10, -0.15), r.low3, r.high3);
    edges(a[m] * std::pow(10, -0.5), r.low10, r.high10);

    Values sum(a.size(), 0);
    double moment = 0;
    for (int i = 1; i < n; ++i) {
        const double e = 0.5 * (a[i - 1] * a[i - 1] + a[i] * a[i]);
        sum[i] = sum[i - 1] + e;
        moment += e * (i - 0.5);
    }
    r.centre = s.df * moment / sum[n - 1];
    const auto part = [&](double share) {
        const double need = share * sum[n - 1];
        int i = 1;
        while (i + 1 < n && sum[i] < need)
            ++i;
        return s.df * (i - (sum[i] > sum[i - 1] ? (sum[i] - need) / (sum[i] - sum[i - 1]) : 0));
    };
    r.low90 = part(0.05);
    r.high90 = part(0.95);
    return r;
}

Transfer transfer(const Spectrum &a, const Spectrum &b, double relative)
{
    Transfer r;
    const std::size_t n = std::min(a.value.size(), b.value.size());
    r.gain.assign(n, kNaN);
    r.phase.assign(n, kNaN);
    r.delay.assign(n, kNaN);
    double most = 0;
    for (std::size_t i = 0; i < n; ++i)
        most = std::max(most, std::abs(b.value[i]));
    double last = kNaN, turn = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (!(std::abs(b.value[i]) >= relative * most) || !(most > 0)) {
            last = kNaN;
            continue;
        }
        const Complex h = a.value[i] / b.value[i];
        if (!(std::abs(h) > 0))
            continue;
        r.gain[i] = 20 * std::log10(std::abs(h));
        const double fi = std::arg(h);
        if (!std::isnan(last))
            turn -= 2 * kPi * std::round((fi - last) / (2 * kPi));
        else
            turn = 0;
        last = fi;
        r.phase[i] = (fi + turn) * 180 / kPi;
    }
    for (std::size_t i = 1; i + 1 < n; ++i)
        r.delay[i] = -(r.phase[i + 1] - r.phase[i - 1]) / 360 / (2 * a.df);
    return r;
}

Values resample(const Values &t, const Values &u, double t0, double dt, size_t count)
{
    Values v(count, 0);
    const std::size_t n = std::min(t.size(), u.size());
    std::size_t j = 0;
    for (std::size_t i = 0; i < count && n > 1; ++i) {
        const double x = t0 + dt * double(i);
        if (x < t[0] || x > t[n - 1])
            continue;
        while (j + 2 < n && t[j + 1] < x)
            ++j;
        v[i] = u[j] + (u[j + 1] - u[j]) * (x - t[j]) / (t[j + 1] - t[j]);
    }
    return v;
}

namespace {

/// Каждый k-й отсчёт.
Values every(const Values &u, int k)
{
    Values v;
    v.reserve(u.size() / std::size_t(k) + 1);
    for (std::size_t i = 0; i < u.size(); i += std::size_t(k))
        v.push_back(u[i]);
    return v;
}

/// Прореживание, при котором на период верхней частоты спектра остаётся не меньше 16 отсчётов.
int thinning(const Values &t, const Values &u, double dt)
{
    const double top = tmcspec::usefulLimit(tmcspec::cut(t, u, -INFINITY, INFINITY), 0.003);
    return top > 0 ? std::max(1, int(1 / (16 * top * dt))) : 1;
}

} // namespace

ArcProfile arcProfile(const Sensor &s, double amplitude)
{
    ArcProfile a;
    const std::size_t n = s.places.size();
    if (s.kind != Kind::Arc || s.t.size() < 4 || s.column.size() != n)
        return a;
    for (std::size_t i = 0; i < n; ++i)
        a.index.push_back(int(i));
    std::sort(a.index.begin(), a.index.end(), [&s](int i, int k) { return s.places[i].angle < s.places[k].angle; });
    double most = 0;
    int strongest = 0;
    for (const int i : a.index) {
        double w = 0;
        for (const double v : s.column[i])
            w += v * v;
        w *= std::sqrt(std::max(1e-12, s.places[i].medium.dEps));
        if (w > most) {
            most = w;
            strongest = i;
            a.best = int(a.angle.size());
        }
        a.angle.push_back(s.places[i].angle);
    }
    const double g = s.scale * amplitude;
    const int k = most > 0 ? thinning(s.t, s.column[strongest], s.dt) : 1;
    const Values t = every(s.t, k), reference = every(s.column[strongest], k);
    const double dt = s.dt * k;
    for (const int i : a.index) {
        const Values u = every(s.column[i], k);
        const Pulse p = pulse(t, u, dt);
        const int m = largest(s.column[i]);
        const Match q = match(t[0], u, t[0], reference, dt);
        a.peak.push_back(m < 0 ? 0 : std::fabs(s.column[i][m]) * g);
        a.energy.push_back(std::isnan(p.energy) ? 0
                               : p.energy * g * g * std::sqrt(std::max(1e-12, s.places[i].medium.dEps)) / TMC_SENSOR_Z0);
        a.width.push_back(p.width);
        a.arrival.push_back(p.arrival);
        a.centre.push_back(p.centre);
        a.fidelity.push_back(q.fidelity);
    }
    return a;
}

Centre phaseCentre(const Sensor &s, const ArcProfile &a, const std::vector<Complex> &field, double freq, double levelDb)
{
    Centre c;
    if (field.size() != a.index.size() || field.size() < 5 || !(freq > 0))
        return c;
    std::size_t top = 0;
    for (std::size_t i = 0; i < field.size(); ++i)
        if (std::abs(field[i]) > std::abs(field[top]))
            top = i;
    const double floor = std::abs(field[top]) * std::pow(10.0, levelDb / 20), light = 299792458.0;
    if (!(floor > 0))
        return c;
    // Лишний путь волны относительно максимума: фаза продолжается от него в обе стороны без скачков.
    std::vector<int> use{int(top)};
    Values path(field.size(), 0);
    for (const int step : {-1, 1}) {
        for (int i = int(top) + step; i >= 0 && i < int(field.size()) && std::abs(field[i]) >= floor; i += step) {
            path[i] = path[i - step] - std::arg(field[i] * std::conj(field[i - step])) * light / (2 * kPi * freq);
            use.push_back(i);
        }
    }
    if (use.size() < 5)
        return c;
    double x = s.arc[0], y = s.arc[1], r0 = s.arc[2];
    // Гаусс — Ньютон: |P_i - p| = r0 + path_i; неизвестны p и r0.
    for (int step = 0; step < 30; ++step) {
        double m[3][4] = {};
        double sum = 0;
        for (const int i : use) {
            const Place &p = s.places[a.index[i]];
            const double dx = p.x - x, dy = p.y - y, d = std::hypot(dx, dy);
            if (!(d > 0))
                return c;
            const double row[3] = {-dx / d, -dy / d, -1}, e = r0 + path[i] - d;
            sum += e * e;
            for (int k = 0; k < 3; ++k) {
                for (int l = 0; l < 3; ++l)
                    m[k][l] += row[k] * row[l];
                m[k][3] += row[k] * e;
            }
        }
        c.error = std::sqrt(sum / double(use.size()));
        for (int k = 0; k < 3; ++k) {
            int pivot = k;
            for (int l = k + 1; l < 3; ++l)
                if (std::fabs(m[l][k]) > std::fabs(m[pivot][k]))
                    pivot = l;
            std::swap(m[k], m[pivot]);
            if (std::fabs(m[k][k]) < 1e-9 * double(use.size()))
                return c;   // дуга слишком коротка
            for (int l = 0; l < 3; ++l)
                if (l != k)
                    for (int q = 3; q >= k; --q)
                        m[l][q] -= m[k][q] * m[l][k] / m[k][k];
        }
        const double ax = m[0][3] / m[0][0], ay = m[1][3] / m[1][1];
        x += ax;
        y += ay;
        r0 += m[2][3] / m[2][2];
        if (std::hypot(ax, ay) < 1e-9) {
            // Решение за пределами дуги смысла не имеет.
            c.found = std::hypot(x - s.arc[0], y - s.arc[1]) < s.arc[2];
            break;
        }
    }
    c.x = x;
    c.y = y;
    return c;
}

Grid timeAngle(const Sensor &s, const ArcProfile &a, double amplitude, Show show, double from, double to, int rows)
{
    Grid g;
    const std::size_t first = std::size_t(std::lower_bound(s.t.begin(), s.t.end(), from) - s.t.begin());
    const std::size_t last = std::size_t(std::upper_bound(s.t.begin(), s.t.end(), to) - s.t.begin());
    if (a.angle.size() < 2 || last < first + 2 || rows < 2)
        return g;
    const std::size_t pool = (last - first + std::size_t(rows) - 1) / std::size_t(rows);
    g.nx = int(a.angle.size());
    g.ny = int((last - first) / pool);
    if (g.ny < 2)
        return Grid();
    g.x0 = a.angle.front();
    g.dx = (a.angle.back() - a.angle.front()) / (g.nx - 1);
    g.dy = s.dt * double(pool);
    g.y0 = s.t[first] + 0.5 * s.dt * double(pool - 1);
    g.v.assign(std::size_t(g.nx) * std::size_t(g.ny), 0);
    const double k = s.scale * amplitude;
    double most = 0;
    for (int i = 0; i < g.nx; ++i) {
        const Values &raw = s.column[a.index[i]];
        const Values u = show == Show::Signed ? raw : envelope(raw);
        for (int j = 0; j < g.ny; ++j) {
            double best = 0;
            for (std::size_t q = 0; q < pool; ++q) {
                const double v = u[first + std::size_t(j) * pool + q];
                best = std::fabs(v) > std::fabs(best) ? v : best;
            }
            g.v[std::size_t(j) * std::size_t(g.nx) + std::size_t(i)] = float(best * k);
            most = std::max(most, std::fabs(best * k));
        }
    }
    if (show == Show::Decibels)
        for (float &v : g.v)
            v = most > 0 && v > 0 ? float(20 * std::log10(v / most)) : -INFINITY;
    return g;
}

Grid frequencyAngle(const Sensor &s, const ArcProfile &a, double fMax, int rows)
{
    Grid g;
    if (a.angle.size() < 2 || !(fMax > 0) || rows < 2)
        return g;
    g.nx = int(a.angle.size());
    g.ny = rows;
    g.x0 = a.angle.front();
    g.dx = (a.angle.back() - a.angle.front()) / (g.nx - 1);
    g.dy = fMax / (rows - 1);
    g.v.assign(std::size_t(g.nx) * std::size_t(rows), 0);
    const int k = std::max(1, int(1 / (8 * fMax * s.dt)));
    double most = 0;
    for (int i = 0; i < g.nx; ++i) {
        const Spectrum q = spectrum(s.t[0], every(s.column[a.index[i]], k), s.dt * k, fMax, rows);
        for (int j = 0; j < rows && j < int(q.value.size()); ++j) {
            const double v = std::abs(q.value[j]);
            g.v[std::size_t(j) * std::size_t(g.nx) + std::size_t(i)] = float(v);
            most = std::max(most, double(float(v)));
        }
    }
    for (float &v : g.v)
        v = most > 0 && v > 0 ? float(20 * std::log10(v / most)) : -INFINITY;
    return g;
}

std::vector<Complex> patternAt(const Sensor &s, const ArcProfile &a, double freq)
{
    std::vector<Complex> v;
    for (const int i : a.index) {
        const Values &u = s.column[i];
        // Сумма с поворотом на постоянный угол; поворот пересчитывается, чтобы ошибка не копилась.
        const double w = 2 * kPi * freq * s.dt;
        const Complex turn = std::polar(1.0, -w);
        Complex sum = 0, z = 1;
        for (std::size_t k = 0; k < u.size(); ++k) {
            if (k % 256 == 0)
                z = std::polar(1.0, -std::fmod(w * double(k), 2 * kPi));
            sum += u[k] * z;
            z *= turn;
        }
        v.push_back(sum * s.dt * s.scale * std::polar(1.0, -std::fmod(2 * kPi * freq * s.t[0], 2 * kPi)));
    }
    return v;
}

Grid shrink(const Grid &g, int nx, int ny, bool levels)
{
    if (g.nx < 2 || g.ny < 2)
        return g;
    const int kx = (g.nx + nx - 1) / nx, ky = (g.ny + ny - 1) / ny;
    if (kx <= 1 && ky <= 1)
        return g;
    Grid r;
    r.nx = std::max(2, g.nx / kx);
    r.ny = std::max(2, g.ny / ky);
    r.dx = g.dx * kx;
    r.dy = g.dy * ky;
    r.x0 = g.x0 + 0.5 * g.dx * (kx - 1);
    r.y0 = g.y0 + 0.5 * g.dy * (ky - 1);
    r.v.resize(std::size_t(r.nx) * std::size_t(r.ny));
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i) {
            float best = g.at(std::min(i * kx, g.nx - 1), std::min(j * ky, g.ny - 1));
            for (int q = j * ky; q < std::min((j + 1) * ky, g.ny); ++q)
                for (int p = i * kx; p < std::min((i + 1) * kx, g.nx); ++p) {
                    const float v = g.at(p, q);
                    const bool more = levels ? v > best : std::fabs(v) > std::fabs(best);
                    best = more ? v : best;
                }
            r.v[std::size_t(j) * std::size_t(r.nx) + std::size_t(i)] = best;
        }
    return r;
}

} // namespace tmcsens

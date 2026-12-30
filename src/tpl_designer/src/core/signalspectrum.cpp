/// @file signalspectrum.cpp
/// @brief Реализация полосы сигнала и поля внутри волновода.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#signal-spectrum
#include "signalspectrum.h"

#include "emitter.h"
#include "expr.h"
#include "physics.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace tpl {

namespace {

constexpr double kPi = 3.14159265358979323846;

/// БПФ по основанию 2 на месте; обратное — без множителя 1/N.
void fft(QVector<double> *reIn, QVector<double> *imIn, bool inverse)
{
    double *re = reIn->data(), *im = imIn->data();
    const int n = int(reIn->size());
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const double ang = (inverse ? 2 : -2) * kPi / len;
        const double wr = std::cos(ang), wi = std::sin(ang);
        for (int i = 0; i < n; i += len) {
            double cr = 1.0, ci = 0.0;
            for (int k = 0; k < len / 2; ++k) {
                const int a = i + k, b = i + k + len / 2;
                const double tr = re[b] * cr - im[b] * ci;
                const double ti = re[b] * ci + im[b] * cr;
                re[b] = re[a] - tr;
                im[b] = im[a] - ti;
                re[a] += tr;
                im[a] += ti;
                const double ncr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = ncr;
            }
        }
    }
}

/// Полоса f -+ half с нижним краем не ниже нуля.
Band around(double f, double half)
{
    Band b;
    b.lo = std::max(0.0, f - half);
    b.hi = f + half;
    b.known = true;
    return b;
}

} // namespace

void signalSpectrum(const QVector<double> &a, QVector<double> *re, QVector<double> *im)
{
    *re = a;
    re->resize(2 * a.size());
    im->fill(0.0, 2 * a.size());
    fft(re, im, false);
}

Band signalBand(const Signal &s, double fGHz, double timeMax)
{
    if (s.source == SignalSource::File)
        return waveBand(s.wave);
    if (!(fGHz > 0.0))
        return {};
    // Вид полосы у трёх форм известен: уровень 0.1 спектра огибающей.
    switch (s.shape) {
    case SignalShape::Continuous:
        return around(fGHz, 0.0);
    case SignalShape::Gaussian:
        return s.duration > 0.0 ? around(fGHz, 1.517 / (kPi * s.duration)) : Band();
    case SignalShape::Smooth:
        return s.duration > 0.0 ? around(fGHz, 1.65 / s.duration) : Band();
    case SignalShape::Rectangular:
        return s.duration > 0.0 ? around(fGHz, 10.0 / kPi / s.duration) : Band();
    case SignalShape::Expression:
        break;
    }
    const ExprProgram prog = ExprProgram::compile(s.ampExpr);
    if (!prog.valid() || !(timeMax > 0.0))
        return {};
    int n = 1024;
    while (n < 16384 && n < timeMax * fGHz * 8.0)
        n *= 2;
    QVector<double> a(n), re, im;
    const double dt = timeMax / n;
    for (int i = 0; i < n; ++i)
        a[i] = signalValue(s, fGHz, i * dt, &prog);
    signalSpectrum(a, &re, &im);
    double top = 0.0;
    for (int k = 0; k < n; ++k)
        top = std::max(top, std::hypot(re.at(k), im.at(k)));
    if (!(top > 0.0) || !std::isfinite(top))
        return {};
    int lo = n, hi = 0;
    for (int k = 0; k < n; ++k) {
        if (std::hypot(re.at(k), im.at(k)) >= 0.1 * top) {
            lo = std::min(lo, k);
            hi = k;
        }
    }
    Band b;
    b.lo = lo / (2.0 * timeMax);
    b.hi = hi / (2.0 * timeMax);
    b.known = true;
    return b;
}

Band pulseBand(const Project &p)
{
    Band all;
    for (const Port &port : p.ports) {
        if (!port.active && !p.exciters.contains(port.id))
            continue;
        const bool file = port.signal.source == SignalSource::File;
        if (!file && port.signal.shape == SignalShape::Continuous)
            continue;
        for (double f : p.freqs) {
            const Band b = signalBand(port.signal, f, p.timeMax);
            if (!b.known)
                continue;
            all.lo = all.known ? std::min(all.lo, b.lo) : b.lo;
            all.hi = all.known ? std::max(all.hi, b.hi) : b.hi;
            all.known = true;
            if (file)
                break; // от частоты шага не зависит
        }
    }
    return all;
}

GuideWave guideWave(const QVector<double> &a, double dt, double fMatch, double fc, double zMm, double eps, bool tones)
{
    GuideWave w;
    if (a.isEmpty() || !(dt > 0.0) || !(fc > 0.0) || !(eps > 0.0))
        return w;
    QVector<double> re, im;
    signalSpectrum(a, &re, &im);
    const int n = int(re.size());
    const double df = 1.0 / (n * dt);
    double all = 0.0;
    for (int k = 0; k <= n / 2; ++k) {
        const double e = re.at(k) * re.at(k) + im.at(k) * im.at(k), f = k * df;
        all += e;
        if (f < fc)
            w.below += e;
        else if (f > 2.0 * fc)
            w.above += e;
    }
    if (all > 0.0) {
        w.below /= all;
        w.above /= all;
    }
    if (!(fMatch > fc))
        return w;
    const double y0 = std::sqrt(1.0 - fc * fc / fMatch / fMatch);
    const double k1 = 2.0 * kPi * std::sqrt(eps) / kLightSpeed;    // волновое число на 1 ГГц, 1/мм
    using cplx = std::complex<double>;
    for (int k = 0; k <= n / 2; ++k) {
        const double f = k * df;
        cplx t(0.0);
        if (k > 0) {
            const double q = 1.0 - fc * fc / f / f;
            const cplx y = q >= 0.0 ? cplx(std::sqrt(q), 0.0) : cplx(0.0, -std::sqrt(-q));
            t = (tones ? cplx(1.0) : 2.0 * y0 / (y0 + y)) * std::exp(cplx(0.0, -k1 * f * zMm) * y);
        }
        const cplx v = cplx(re.at(k), im.at(k)) * t;
        re[k] = v.real();
        im[k] = v.imag();
        if (k > 0 && k < n / 2) {
            re[n - k] = v.real();
            im[n - k] = -v.imag();
        }
    }
    im[n / 2] = 0.0;
    fft(&re, &im, true);
    w.samples.resize(a.size());
    for (int i = 0; i < a.size(); ++i) {
        w.samples[i] = re.at(i) / n;
        w.peak = std::max(w.peak, std::fabs(w.samples.at(i)));
    }
    return w;
}

} // namespace tpl

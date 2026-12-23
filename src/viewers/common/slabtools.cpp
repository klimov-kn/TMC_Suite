// Слоистый слой поперёк волновода — описание в slabtools.h.
/// @file slabtools.cpp
/// @brief Отражение и прохождение стопки слоёв: рекурсия от последнего слоя к первому.
///
/// Рекурсия по коэффициентам отражения, а не произведение матриц: в толстом запредельном слое
/// растущая экспонента переполнила бы матрицу, здесь её нет вовсе.
#include "slabtools.h"

#include "../../tpl_designer/src/core/physics.h"

#include <cmath>
#include <limits>

namespace tmcslab {

Complex layerEps(const Layer &l, double fGHz)
{
    Complex e(l.eps, -l.eps * l.tanD);
    if (l.n > 0)
        e += tpl::xModeEpsilon(tpl::plasmaFreqGHz(l.n), tpl::cyclotronFreqGHz(l.b), l.nu, fGHz) - 1.0;
    if (l.sigma != 0)
        e -= Complex(0, l.sigma / (tpl::kTwoPi * fGHz * 1e9 * tpl::kEps0));
    return e;
}

bool slabExact(const Slab &s)
{
    for (const Layer &l : s.layers)
        if (s.width > 0 && l.n > 0 && l.b != 0)
            return false;
    return true;
}

Response slabResponse(const Slab &s, double fGHz)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const Response bad{Complex(nan, nan), Complex(nan, nan)};
    if (!(fGHz > 0))
        return bad;
    const double k0 = tpl::kTwoPi * fGHz / kC;
    const double kx = s.width > 0 ? tpl::kTwoPi / 2.0 / s.width : 0.0;
    if (!(k0 > kx))
        return bad;

    // Продольное число: ветвь с Im <= 0 — волна вдоль +x затухает.
    const auto beta = [&](Complex eps) {
        Complex b = std::sqrt(k0 * k0 * eps - kx * kx);
        return b.imag() > 0 || (b.imag() == 0 && b.real() < 0) ? -b : b;
    };

    const size_t count = s.layers.size();
    std::vector<Complex> b(count + 2);
    std::vector<double> d(count + 2, 0.0);
    b[0] = b[count + 1] = beta(1.0);
    for (size_t i = 0; i < count; ++i) {
        b[i + 1] = beta(layerEps(s.layers[i], fGHz));
        d[i + 1] = s.layers[i].thickness;
    }

    // r — отражение от всего, что правее границы; t — прохождение через всё это.
    Complex r = 0, t = 1;
    for (size_t i = count + 1; i-- > 0;) {
        const Complex rho = (b[i] - b[i + 1]) / (b[i] + b[i + 1]);
        const Complex tau = 2.0 * b[i] / (b[i] + b[i + 1]);
        const Complex phase = std::exp(Complex(0, -1) * b[i + 1] * d[i + 1]);
        const Complex back = r * phase * phase;
        const Complex den = 1.0 + rho * back;
        t = tau * phase * t / den;
        r = (rho + back) / den;
    }
    const Complex in = std::exp(Complex(0, -1) * b[0] * s.before);
    const Complex out = std::exp(Complex(0, -1) * b[0] * s.after);
    return {r * in * in, t * in * out};
}

} // namespace tmcslab

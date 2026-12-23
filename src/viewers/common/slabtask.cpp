// Слоистый слой из задания — описание в slabtask.h.
/// @file slabtask.cpp
/// @brief Реализация `slabtask.h`.
#include "slabtask.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "expr.h"
#include "i18n/tmci18n.h"

using tmcslab::Layer;

namespace {

/// Фигура с разобранными формулами.
struct Item
{
    const tpl::Shape *shape;
    tpl::ExprProgram eps, n, b, sigma;
    double value = 1;       ///< eps на заданной частоте
};

tpl::ExprProgram program(bool on, const QString &formula)
{
    return on && !formula.trimmed().isEmpty() ? tpl::ExprProgram::compile(formula) : tpl::ExprProgram();
}

double at(const tpl::ExprProgram &p, double number, const QPointF &local)
{
    return p.valid() ? p.evalEps(local.x(), local.y()).value_or(NAN) : number;
}

/// Среда в точке; `false` — проводник или поглотитель.
bool medium(const std::vector<Item> &items, const QPointF &pt, double delta, Layer *out)
{
    *out = Layer();
    for (const Item &i : items) {
        const tpl::Shape &s = *i.shape;
        const bool line = s.kind == tpl::ShapeKind::Polyline;
        if (!tpl::shapeCovers(s, pt, line ? delta / 2 : 0))
            continue;
        if (s.material != tpl::Material::Dielectric && !s.plasma.any())
            return false;
        if (s.plasma.any()) {
            const QPointF local = pt - tpl::plasmaOrigin(s);
            if (s.plasma.hasN) {
                out->n = std::max(0.0, at(i.n, s.plasma.n, local));
                out->nu = s.plasma.collides() ? s.plasma.nu : 0;
            }
            if (s.plasma.hasB)
                out->b = at(i.b, s.plasma.b, local);
            if (s.plasma.hasS)
                out->sigma = at(i.sigma, s.plasma.s, local);
        } else {
            out->eps = at(i.eps, i.value, pt - s.epsOrigin());
            out->tanD = tpl::hasLossTangent(s) ? s.tanD : 0;
        }
    }
    return true;
}

bool same(const Layer &a, const Layer &b)
{
    const auto close = [](double x, double y) { return std::fabs(x - y) <= 1e-6 * std::max(std::fabs(x), std::fabs(y)); };
    return close(a.eps, b.eps) && close(a.sigma, b.sigma) && close(a.n, b.n) && close(a.nu, b.nu) && close(a.tanD, b.tanD)
           && (close(a.b, b.b) || (a.n <= 0 && b.n <= 0));
}

/// Поле B без плазмы на волну не действует.
bool empty(const Layer &l)
{
    return l.eps == 1 && l.sigma == 0 && l.n <= 0 && l.tanD == 0;
}

} // namespace

SlabTask slabFromTask(const tpl::Project &p, int variant, double fGHz)
{
    SlabTask r;
    const auto fail = [&r](const char *ru, const char *en) {
        r.error = tmci18n::tr(ru, en);
        return r;
    };
    if (p.ports.size() != 2)
        return fail("в задании не два входа", "the task does not have two ports");
    const tpl::Port &a = p.ports[0], &b = p.ports[1];
    const bool alongX = tpl::portAlongY(a.side);    // апертура вдоль Y — волна вдоль X
    if (alongX != tpl::portAlongY(b.side) || std::fabs(a.from - b.from) > 1e-6 || std::fabs(a.to - b.to) > 1e-6)
        return fail("входы стоят не друг против друга", "the ports do not face each other");
    if (a.mode != b.mode)
        return fail("у входов разные волны", "the ports have different modes");
    if (p.sweep.active())
        return fail("в задании есть поворот фигур", "the task rotates shapes");
    const tpl::Variant *v = variant >= 0 && variant < p.variants.size() ? &p.variants[variant] : nullptr;
    if (std::fabs(tpl::portEps(p, a, v) - 1) > 1e-9 || std::fabs(tpl::portEps(p, b, v) - 1) > 1e-9)
        return fail("вход стоит в диэлектрике", "a port stands in a dielectric");

    const double from = tpl::portPlane(a, p.box), to = tpl::portPlane(b, p.box);
    const double lo = std::min(from, to), hi = std::max(from, to), cell = p.delta / 2;
    if (!(hi > lo) || !(cell > 0))
        return fail("между входами нет расстояния", "there is no distance between the ports");

    std::vector<Item> items;
    std::vector<double> cuts{lo, hi};
    for (const tpl::Shape &s : p.shapes) {
        if (v && !v->isEnabled(s.id))
            continue;
        if (s.isMoving())
            return fail("в задании есть движущаяся фигура", "the task has a moving shape");
        double x0, x1, y0, y1;
        s.bounds(&x0, &x1, &y0, &y1);
        const double s0 = alongX ? x0 : y0, s1 = alongX ? x1 : y1, w0 = alongX ? y0 : x0, w1 = alongX ? y1 : x1;
        if (s1 <= lo || s0 >= hi || w1 <= a.from || w0 >= a.to)
            continue;
        if ((s.hasEpsProfile() && s.epsProfile.fromFile) || s.plasma.hasFile())
            return fail("среда слоя задана файлом", "the medium of the layer comes from a file");
        if (s.plasma.hasY)
            r.note = tmci18n::tr("Блок Y задания в точном решении не учтён.", "The Y block of the task is not included in the exact solution.");
        Item i{&s, program(s.hasEpsProfile(), s.epsProfile.formula), program(s.plasma.hasN, s.plasma.nFormula),
               program(s.plasma.hasB, s.plasma.bFormula), program(s.plasma.hasS, s.plasma.sFormula), tpl::valueAtFreq(s.epsTable, s.eps, fGHz)};
        cuts.push_back(std::clamp(s0, lo, hi));
        cuts.push_back(std::clamp(s1, lo, hi));
        // Наклонная граница и формула режутся на полушаги сетки.
        if (s.kind != tpl::ShapeKind::Rectangle || i.eps.valid() || i.n.valid() || i.b.valid() || i.sigma.valid())
            for (double x = std::max(s0, lo) + cell; x < std::min(s1, hi); x += cell)
                cuts.push_back(x);
        items.push_back(std::move(i));
    }
    std::sort(cuts.begin(), cuts.end());

    std::vector<Layer> all;
    for (size_t k = 1; k < cuts.size(); ++k) {
        const double x0 = cuts[k - 1], x1 = cuts[k];
        if (x1 - x0 < 1e-9)
            continue;
        Layer first;
        for (int j = 0; j < 5; ++j) {
            const double x = (x0 + x1) / 2, w = a.from + (a.to - a.from) * (0.1 + 0.2 * j);
            Layer l;
            if (!medium(items, alongX ? QPointF(x, w) : QPointF(w, x), p.delta, &l))
                return fail("в тракте между входами стоит проводник или поглотитель", "there is a conductor or an absorber between the ports");
            if (!std::isfinite(l.eps) || !std::isfinite(l.n) || !std::isfinite(l.b) || !std::isfinite(l.sigma))
                return fail("формула среды не вычисляется", "the formula of the medium cannot be evaluated");
            if (j == 0)
                first = l;
            else if (!same(first, l))
                return fail("среда неоднородна поперёк тракта", "the medium is not uniform across the guide");
        }
        first.thickness = x1 - x0;
        if (!all.empty() && same(all.back(), first))
            all.back().thickness += first.thickness;
        else
            all.push_back(first);
    }
    if (from > to)
        std::reverse(all.begin(), all.end());

    r.slab.width = a.mode == tpl::PortMode::H10 ? a.to - a.from : 0;
    if (!all.empty() && empty(all.front())) {
        r.slab.before = all.front().thickness;
        all.erase(all.begin());
    }
    if (!all.empty() && empty(all.back())) {
        r.slab.after = all.back().thickness;
        all.pop_back();
    }
    r.slab.layers = std::move(all);
    return r;
}

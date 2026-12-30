/// @file modeswitch.cpp
/// @brief Перевод задания между ядрами H и X (см. modeswitch.h).
#include "modeswitch.h"

#include "emitter.h"
#include "lang.h"
#include "physics.h"
#include "sigfile.h"

#include <QSet>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace tpl {
namespace {

constexpr double kSame = 2e-3; ///< с такой точностью eps слоя считается одной и той же

/// Отрезок контура: a — вдоль волны, t — поперёк.
struct Seg { double a0, t0, a1, t1; };

/// Канал между двумя входами: ось волны и сечение.
struct Channel {
    bool alongX = true;            ///< волна идёт по x (входы INPUT_X)
    double from = 0.0, to = 0.0;   ///< сечение, мм
    double a0 = 0.0, a1 = 0.0;     ///< от первого входа до последнего, мм
    double tol = 0.0;              ///< допуск совпадения краёв, мм

    double a(const QPointF &q) const { return alongX ? q.x() : q.y(); }
    double t(const QPointF &q) const { return alongX ? q.y() : q.x(); }
};

bool isAlongX(PortSide s) { return s == PortSide::Left || s == PortSide::Right; }

QString titleOf(const Shape &s) { return s.name.isEmpty() ? tpl::tr("фигура %1", "shape %1").arg(s.id) : s.name; }

QString mm(double v) { return formatCompact(std::round(v * 1e6) / 1e6); }

/// Габарит фигуры в осях канала.
void extent(const Channel &c, const Shape &s, double *aLo, double *aHi, double *tLo, double *tHi)
{
    double x0, x1, y0, y1;
    s.bounds(&x0, &x1, &y0, &y1);
    *aLo = c.alongX ? x0 : y0;
    *aHi = c.alongX ? x1 : y1;
    *tLo = c.alongX ? y0 : x0;
    *tHi = c.alongX ? y1 : x1;
}

/// Стороны контура отрезками; у круга — пусто (он разбирается по габариту).
QVector<Seg> segments(const Channel &c, const Shape &s)
{
    QVector<Seg> out;
    const auto add = [&](const QPointF &p, const QPointF &q) { out << Seg{c.a(p), c.t(p), c.a(q), c.t(q)}; };
    if (s.kind == ShapeKind::Rectangle) {
        for (int e = 0; e < 4; ++e) {
            if (s.edges[size_t(e)].present)
                add(s.edgeFrom(e), s.edgeTo(e));
        }
    } else if (s.kind != ShapeKind::Circle) {
        for (int i = 0; i + 1 < s.points.size(); ++i)
            add(s.points[i], s.points[i + 1]);
        if (s.kind == ShapeKind::Polygon && s.points.size() > 2)
            add(s.points.last(), s.points.first());
    }
    return out;
}

/// Прямоугольник во всё сечение канала: слой или пластина поперёк волны.
bool fillsSection(const Channel &c, const Shape &s)
{
    if (s.kind != ShapeKind::Rectangle)
        return false;
    double a0, a1, t0, t1;
    extent(c, s, &a0, &a1, &t0, &t1);
    return t0 <= c.from + c.tol && t1 >= c.to - c.tol;
}

/// Пластина поперёк волны: стороны, стоящие поперёк, на месте. Канал, нарисованный одним прямоугольником
/// с открытыми торцами, пластиной не считается.
bool isPlate(const Channel &c, const Shape &s)
{
    if (!s.isContour() || !fillsSection(c, s))
        return false;
    for (const Seg &g : segments(c, s)) {
        if (std::min(g.t0, g.t1) <= c.from + c.tol && std::max(g.t0, g.t1) >= c.to - c.tol)
            return true;
    }
    return false;
}

/// Заходит ли контур внутрь канала.
bool enters(const Channel &c, const Shape &s)
{
    double a0, a1, t0, t1;
    extent(c, s, &a0, &a1, &t0, &t1);
    if (t1 <= c.from + c.tol || t0 >= c.to - c.tol || a1 <= c.a0 || a0 >= c.a1)
        return false;
    if (s.kind == ShapeKind::Circle)
        return true;
    for (const Seg &g : segments(c, s)) {
        if (std::max(g.t0, g.t1) > c.from + c.tol && std::min(g.t0, g.t1) < c.to - c.tol
            && std::max(g.a0, g.a1) > c.a0 && std::min(g.a0, g.a1) < c.a1)
            return true;
    }
    return false;
}

/// Стоит ли вдоль края t = edge сплошная стенка от первого входа до последнего.
bool walled(const Channel &c, const Project &p, Material wall, double edge)
{
    QVector<QPair<double, double>> on;
    for (const Shape &s : p.shapes) {
        if (!s.isContour() || s.material != wall || s.isMoving())
            continue;
        for (const Seg &g : segments(c, s)) {
            if (std::fabs(g.t0 - edge) <= c.tol && std::fabs(g.t1 - edge) <= c.tol)
                on << qMakePair(std::min(g.a0, g.a1), std::max(g.a0, g.a1));
        }
    }
    std::sort(on.begin(), on.end());
    double reached = c.a0 + c.tol;
    for (const auto &r : on) {
        if (r.first <= reached + c.tol)
            reached = std::max(reached, r.second);
    }
    return !on.isEmpty() && reached >= c.a1 - c.tol;
}

/// @brief Находит общий канал всех входов.
/// @return false — входы смотрят в разные стороны, у них разная апертура или вход один.
bool findChannel(const Project &p, Channel *c)
{
    if (p.ports.isEmpty())
        return false;
    const Port &q = p.ports.first();
    c->alongX = isAlongX(q.side);
    c->from = std::min(q.from, q.to);
    c->to = std::max(q.from, q.to);
    c->tol = 1.01 * p.delta;
    c->a0 = c->a1 = portPlane(q, p.box);
    for (const Port &r : p.ports) {
        if (isAlongX(r.side) != c->alongX || std::fabs(std::min(r.from, r.to) - c->from) > p.delta / 2
            || std::fabs(std::max(r.from, r.to) - c->to) > p.delta / 2)
            return false;
        c->a0 = std::min(c->a0, portPlane(r, p.box));
        c->a1 = std::max(c->a1, portPlane(r, p.box));
    }
    if (p.ports.size() == 1) { // один вход: до пластины или до края области
        const bool low = q.side == PortSide::Left || q.side == PortSide::Bottom;
        const double lo = c->alongX ? p.box.xMin : p.box.yMin, hi = c->alongX ? p.box.xMax : p.box.yMax;
        double end = low ? hi : lo;
        for (const Shape &s : p.shapes) {
            if (!isPlate(*c, s))
                continue;
            double a0, a1, t0, t1;
            extent(*c, s, &a0, &a1, &t0, &t1);
            end = low ? std::min(end, a0) : std::max(end, a1);
        }
        (low ? c->a1 : c->a0) = end;
    }
    return c->a1 - c->a0 > 2 * p.delta;
}

bool hasNOnly(const Plasma &pl)
{
    return pl.hasN && !pl.hasB && !pl.hasY && !pl.hasS && !pl.collides() && !pl.hasFormula() && !pl.hasFile();
}

/// Среда, которую можно растянуть на другое сечение: число, без движения и профиля.
bool plainMedium(const Shape &s)
{
    return !s.isMoving() && !s.epsProfile.active();
}

/// Прямоугольник канала: a — вдоль волны, t — поперёк.
Shape block(const Channel &c, int id, const QString &name, Material m, double a0, double a1, double t0, double t1)
{
    Shape s;
    s.id = id;
    s.name = name;
    s.material = m;
    s.xMin = c.alongX ? a0 : t0;
    s.xMax = c.alongX ? a1 : t1;
    s.yMin = c.alongX ? t0 : a0;
    s.yMax = c.alongX ? t1 : a1;
    return s;
}

/// Новое сечение: стенки по восемь шагов, вход выше нижней стенки на шаг, запас до края области.
struct Section {
    double wall0, wall1, from, to, top, fill0, fill1, box1;
    Section(double t0, double size, double d)
        : wall0(t0 + 4 * d), wall1(t0 + 12 * d), from(t0 + 13 * d), to(from + size), top(to + 8 * d),
          fill0(from - 4 * d), fill1(to + 4 * d), box1(to + 12 * d) {}
};

/// Общая часть перевода волновода: область, стенки, входы, датчики, что выводить.
void rebuild(const Project &p, const Channel &c, double size, Material wall, PortMode mode, const Section &k, ModeSwitch *out)
{
    Project &n = out->project;
    (c.alongX ? n.box.yMax : n.box.xMax) = k.box1;
    const double lo = c.alongX ? p.box.xMin : p.box.yMin, hi = c.alongX ? p.box.xMax : p.box.yMax;
    // Блок MAGNETIC ядро наращивает на шаг только вверх, поэтому на шаг ниже входа кончается лишь нижняя стенка
    // (см. seatWalls); левая у вертикального канала стоит вплотную.
    const double low = wall == Material::Magnetic && c.alongX ? k.wall1 : k.from;
    const int id = n.nextFreeId();
    n.shapes << block(c, id, c.alongX ? tpl::tr("нижняя стенка", "lower wall") : tpl::tr("левая стенка", "left wall"), wall, lo, hi, k.wall0, low)
             << block(c, id + 1, c.alongX ? tpl::tr("верхняя стенка", "upper wall") : tpl::tr("правая стенка", "right wall"), wall, lo, hi, k.to, k.top);
    for (Port &q : n.ports) {
        q.from = k.from;
        q.to = k.to;
        q.mode = mode;
    }

    QStringList lost;
    QVector<Sensor> keep;
    for (Sensor s : p.sensors) {
        const auto put = [&](QPointF *q, double t) { (c.alongX ? q->ry() : q->rx()) = t; };
        const double t0 = std::min(c.t(s.a), c.t(s.b)), t1 = std::max(c.t(s.a), c.t(s.b));
        if (s.kind == Sensor::Kind::Point && c.t(s.a) > c.from && c.t(s.a) < c.to) {
            put(&s.a, k.from + std::round(size / 2 / p.delta) * p.delta);
        } else if (s.kind == Sensor::Kind::Line && t0 <= c.from + c.tol && t1 >= c.to - c.tol) {
            put(&s.a, k.from);
            put(&s.b, k.to);
        } else {
            lost << s.name;
            continue;
        }
        keep << s;
    }
    n.sensors = keep;
    if (!lost.isEmpty())
        out->notes << tpl::tr("датчики убраны, в другом сечении им нет места: %1", "sensors removed, they have no place in the other section: %1")
                          .arg(lost.join(QStringLiteral(", ")));
    else if (!keep.isEmpty())
        out->changes << tpl::tr("датчики перенесены на середину канала", "sensors moved to the middle of the channel");
}

ModeSwitch refuse(ModeSwitch r, ModeScene scene, const QString &why)
{
    r.ok = false;
    r.scene = scene;
    r.refusal = why;
    r.changes.clear();
    r.notes.clear();
    return r;
}

/// Почему антенну программа не переводит сама.
QString antennaText()
{
    return tpl::tr("это антенна: волновод выходит в свободное пространство. В H-моде чертёж — её сечение по широкой стенке, "
                   "в X-моде — по узкой, и второго сечения по первому не построить. К тому же ширину a в X-моде заменяет плазма, "
                   "а в пространстве её нет: на раскрыве появилась бы граница, которой у антенны нет. Нарисуйте сечение по узкой "
                   "стенке отдельным заданием",
                   "this is an antenna: the waveguide opens into free space. In the H-mode the drawing is its section along the wide "
                   "wall, in the X-mode along the narrow one, and the second section cannot be built from the first. Besides, in the "
                   "X-mode the width a is replaced by plasma, and there is none in space: the aperture would get a boundary that the "
                   "antenna does not have. Draw the section along the narrow wall as a separate task");
}

QString acrossText(const Shape &s)
{
    return tpl::tr("«%1» занимает не всё сечение волновода. На чертеже другой моды — другое сечение, и такая неоднородность в нём "
                   "не видна. Перевести можно только прямой волновод со слоями и пластинами от стенки до стенки",
                   "'%1' does not fill the whole waveguide section. The drawing of the other mode is another section, and such an "
                   "obstacle is not visible in it. Only a straight waveguide with layers and plates from wall to wall can be converted")
        .arg(titleOf(s));
}

/// H -> X: стенки METAL -> MAGNETIC, сечение a -> b, ширину a заменяет плазма.
ModeSwitch waveguideToX(const Project &p, const Channel &c, double narrow, ModeSwitch r)
{
    const double a = c.to - c.from, fc = cutoffH10(a);
    double b = narrow > 0.0 ? narrow : a * 10.0 / 23.0;
    b = std::max(4.0, std::round(b / p.delta)) * p.delta;
    r.cutoff = fc;
    r.wide = a;
    r.narrow = b;
    for (double f : p.freqs) {
        if (f <= fc)
            return refuse(r, ModeScene::Waveguide, tpl::tr("частота %1 ГГц ниже критической %2 ГГц: волна в волноводе шириной %3 мм не идёт",
                                                           "frequency %1 GHz is below the cutoff %2 GHz: no wave propagates in a %3 mm wide waveguide")
                                                       .arg(formatFreq(f), QString::number(fc, 'f', 3), mm(a)));
    }

    const Section k(c.alongX ? p.box.yMin : p.box.xMin, b, p.delta);
    const double lo = c.alongX ? p.box.xMin : p.box.yMin, hi = c.alongX ? p.box.xMax : p.box.yMax;
    Project &n = r.project;
    n.kernel = Kernel::X;
    n.shapes.clear();
    int id = p.nextFreeId();
    const QString empty = tpl::tr("пустой волновод a = %1 мм", "empty waveguide a = %1 mm").arg(mm(a));
    QVector<double> cuts{lo, hi};
    QVector<const Shape *> layers;
    for (const Shape &s : p.shapes) {
        double a0, a1, t0, t1;
        extent(c, s, &a0, &a1, &t0, &t1);
        if (s.isContour() || t1 <= c.from + c.tol || t0 >= c.to - c.tol)
            continue;
        layers << &s;
        cuts << std::clamp(a0, lo, hi) << std::clamp(a1, lo, hi);
    }
    if (layers.isEmpty()) {
        // Настоящая плазма: дисперсию ядро считает само, верно на всех частотах сразу.
        Shape fill = block(c, id++, empty, Material::Dielectric, lo, hi, k.fill0, k.fill1);
        fill.plasma.hasN = true;
        fill.plasma.n = concentrationForFreqGHz(fc);
        n.shapes << fill;
    } else {
        // Плазма и диэлектрик в одном узле в ядре X расходятся (29.12.2026), поэтому среда — числом на каждой
        // частоте, а блоки стоят встык: в нахлёсте ядро складывает добавки eps.
        std::sort(cuts.begin(), cuts.end());
        QSet<int> used;
        for (int i = 0; i + 1 < cuts.size(); ++i) {
            if (cuts[i + 1] - cuts[i] < p.delta / 2)
                continue;
            const double at = (cuts[i] + cuts[i + 1]) / 2;
            const Shape *top = nullptr;
            for (const Shape *s : layers) {
                double a0, a1, t0, t1;
                extent(c, *s, &a0, &a1, &t0, &t1);
                if (at > a0 && at < a1)
                    top = s;
            }
            const bool own = top && !used.contains(top->id);
            Shape s = block(c, own ? top->id : id++, top ? top->name : empty, Material::Dielectric, cuts[i], cuts[i + 1], k.fill0, k.fill1);
            if (top)
                used << top->id;
            QVector<QPointF> table;
            for (double f : p.freqs)
                table << QPointF(f, (top ? (hasEpsTable(*top) ? valueAtFreq(top->epsTable, top->eps, f) : top->eps) : 1.0) - std::pow(fc / f, 2));
            s.eps = table.first().y();
            if (table.size() > 1)
                s.epsTable = table;
            n.shapes << s;
        }
    }
    for (Shape s : p.shapes) {
        if (!isPlate(c, s))
            continue;
        double a0, a1, t0, t1;
        extent(c, s, &a0, &a1, &t0, &t1);
        const Shape g = block(c, s.id, s.name, s.material, a0, a1, k.fill0, k.fill1);
        s.xMin = g.xMin, s.xMax = g.xMax, s.yMin = g.yMin, s.yMax = g.yMax;
        n.shapes << s;
    }
    rebuild(p, c, b, Material::Magnetic, PortMode::Plane, k, &r);
    for (int i = 0; i < n.ports.size(); ++i) {
        QVector<QPointF> table;
        for (double f : p.freqs)
            table << QPointF(f, portEps(projectAtFreq(p, f), projectAtFreq(p, f).ports[i]) - std::pow(fc / f, 2));
        n.ports[i].epsAuto = false;
        n.ports[i].eps = table.isEmpty() ? 1.0 : table.first().y();
        n.ports[i].epsTable = table.size() > 1 ? table : QVector<QPointF>();
        if (!table.isEmpty() && std::any_of(table.begin(), table.end(), [](const QPointF &q) { return q.y() <= 0.0; }))
            return refuse(r, ModeScene::Waveguide, tpl::tr("во входе «%1» волна не идёт: проницаемость меньше нуля",
                                                           "no wave propagates in port '%1': the permittivity is below zero").arg(n.ports[i].name));
    }

    r.changes.prepend(tpl::tr("чертёж: сечение по широкой стенке a = %1 мм -> по узкой b = %2 мм", "drawing: section along the wide wall a = %1 mm -> along the narrow one b = %2 mm").arg(mm(a), mm(b)));
    r.changes.insert(1, tpl::tr("стенки волновода: METAL -> MAGNETIC (в ядре X это и есть металл)", "waveguide walls: METAL -> MAGNETIC (this is what metal is in the X kernel)"));
    r.changes.insert(2, (layers.isEmpty() ? tpl::tr("пустой волновод: добавлена плазма с частотой %1 ГГц, равной критической", "empty waveguide: plasma added with the frequency %1 GHz equal to the cutoff")
                                          : tpl::tr("пустой волновод: добавлена среда с eps = 1 - (fкр/f)², fкр = %1 ГГц, своя на каждой частоте", "empty waveguide: a medium with eps = 1 - (fc/f)² added, fc = %1 GHz, its own at every frequency"))
                            .arg(QString::number(fc, 'f', 4)));
    r.changes.insert(3, tpl::tr("входы: H10 -> MAGNETIC, проницаемость входа 1 - (fкр/f)²", "ports: H10 -> MAGNETIC, port permittivity 1 - (fc/f)²"));
    if (!layers.isEmpty()) {
        r.changes.insert(4, tpl::tr("слои растянуты на всё новое сечение, из их eps вычтено (fкр/f)²", "layers stretched over the whole new section, (fc/f)² subtracted from their eps"));
        if (std::any_of(p.ports.begin(), p.ports.end(), [](const Port &q) { return q.active && q.signal.source == SignalSource::Formula
                        && (q.signal.shape == SignalShape::Gaussian || q.signal.shape == SignalShape::Smooth || q.signal.shape == SignalShape::Rectangular); }))
            r.notes << tpl::tr("сигнал — импульс, а eps слоёв верна только на частоте шага: для точного ответа возьмите непрерывный сигнал",
                               "the signal is a pulse, while the layer eps is right only at the step frequency: use a continuous signal for an exact answer");
    }
    return r;
}

/// X -> H: плазму, заменявшую ширину a, убираем, eps слоёв восстанавливаем.
ModeSwitch waveguideToH(const Project &p, const Channel &c, ModeSwitch r)
{
    QVector<double> cuts{c.a0, c.a1};
    for (const Shape &s : p.shapes) {
        if (s.isContour())
            continue;
        double a0, a1, t0, t1;
        extent(c, s, &a0, &a1, &t0, &t1);
        for (double v : {a0, a1}) {
            if (v > c.a0 && v < c.a1)
                cuts << v;
        }
    }
    std::sort(cuts.begin(), cuts.end());

    // Сама eps слоя: последняя нарисованная среда минус плазма.
    const auto total = [&](const Project &q, double at, double f, const Shape **top) {
        double eps = 1.0, fp = 0.0;
        for (const Shape &s : q.shapes) {
            if (s.isContour())
                continue;
            double a0, a1, t0, t1;
            extent(c, s, &a0, &a1, &t0, &t1);
            if (at < a0 || at > a1 || t1 <= c.from || t0 >= c.to)
                continue;
            if (s.plasma.hasN)
                fp = plasmaFreqGHz(s.plasma.n);
            if (!s.plasma.hasN || s.eps != 1.0) {
                eps = s.eps;
                if (top)
                    *top = &s;
            }
        }
        return eps - std::pow(fp / f, 2);
    };

    // Критическая частота — по среде у первого входа: там пустой волновод.
    QVector<double> list;
    const bool low = p.ports.first().side == PortSide::Left || p.ports.first().side == PortSide::Bottom;
    const double at0 = low ? c.a0 + p.delta / 2 : c.a1 - p.delta / 2;
    for (double f : p.freqs)
        list << f * std::sqrt(std::max(0.0, 1.0 - total(projectAtFreq(p, f), at0, f, nullptr)));
    const auto [least, most] = std::minmax_element(list.begin(), list.end());
    if (*least <= 0.0 || *most - *least > 0.01 * *most)
        return refuse(r, ModeScene::Complex, tpl::tr("у входа не пустой волновод: критическая частота по среде у входа выходит разной на разных частотах",
                                                     "there is no empty waveguide at the port: the cutoff found from the medium at the port differs between frequencies"));
    const double fc = std::accumulate(list.begin(), list.end(), 0.0) / list.size();
    const double exact = cutoffH10(1.0) / fc;
    const double a = std::max(4.0, std::round(exact / p.delta)) * p.delta;
    r.cutoff = fc;
    r.wide = a;
    r.narrow = c.to - c.from;

    const Section k(c.alongX ? p.box.yMin : p.box.xMin, a, p.delta);
    Project &n = r.project;
    n.kernel = Kernel::H;
    n.shapes.clear();
    double prev = 1.0;
    QStringList layers;
    for (int i = 0; i + 1 < cuts.size(); ++i) {
        if (cuts[i + 1] - cuts[i] < p.delta / 2)
            continue;
        const Shape *top = nullptr;
        double lo = 1e30, hi = -1e30;
        const double at = (cuts[i] + cuts[i + 1]) / 2;
        for (double f : p.freqs) {
            const double e = total(projectAtFreq(p, f), at, f, nullptr) + std::pow(fc / f, 2);
            lo = std::min(lo, e);
            hi = std::max(hi, e);
        }
        total(p, at, p.freqs.first(), &top);
        const double e = std::round((lo + hi) / 2 * 1e4) / 1e4;
        if (hi - lo > kSame * std::max(1.0, std::fabs(e)) || e < 1.0 - kSame)
            return refuse(r, ModeScene::Complex, tpl::tr("среда на участке %1...%2 мм — плазма или диэлектрик с дисперсией. В ядре H плазмы нет",
                                                         "the medium at %1...%2 mm is plasma or a dispersive dielectric. The H kernel has no plasma")
                                                     .arg(mm(cuts[i]), mm(cuts[i + 1])));
        if (std::fabs(e - 1.0) > kSame) {
            if (std::fabs(e - prev) < 1e-9 && !n.shapes.isEmpty()) {
                (c.alongX ? n.shapes.last().xMax : n.shapes.last().yMax) = cuts[i + 1];
            } else {
                Shape s = block(c, n.nextFreeId(), top ? top->name : tpl::tr("слой", "layer"), Material::Dielectric, cuts[i], cuts[i + 1], k.from, k.to);
                s.eps = e;
                n.shapes << s;
                layers << formatCompact(e);
            }
        }
        prev = e;
    }
    for (const Shape &s : p.shapes) {
        if (!isPlate(c, s))
            continue;
        double a0, a1, t0, t1;
        extent(c, s, &a0, &a1, &t0, &t1);
        n.shapes << block(c, n.nextFreeId(), s.name, s.material, a0, a1, k.from, k.to);
    }
    rebuild(p, c, a, Material::Metal, PortMode::H10, k, &r);
    for (Port &q : n.ports) {
        q.eps = 1.0;
        q.epsTable.clear();
        q.epsAuto = true;
    }

    r.changes.prepend(tpl::tr("чертёж: сечение по узкой стенке b = %1 мм -> по широкой a = %2 мм", "drawing: section along the narrow wall b = %1 mm -> along the wide one a = %2 mm").arg(mm(r.narrow), mm(a)));
    r.changes.insert(1, tpl::tr("стенки волновода: MAGNETIC -> METAL", "waveguide walls: MAGNETIC -> METAL"));
    r.changes.insert(2, tpl::tr("плазма %1 ГГц, заменявшая широкую стенку, убрана", "the %1 GHz plasma that replaced the wide wall is removed").arg(QString::number(fc, 'f', 4)));
    r.changes.insert(3, tpl::tr("входы: MAGNETIC -> H10", "ports: MAGNETIC -> H10"));
    if (!layers.isEmpty())
        r.changes.insert(4, tpl::tr("слои: eps = %1", "layers: eps = %1").arg(layers.join(QStringLiteral("; "))));
    if (std::fabs(a - exact) > 1e-3 * exact)
        r.notes << tpl::tr("широкая стенка по критической частоте %1 мм, на сетке получилось %2 мм: возьмите шаг DELTA, которому она кратна",
                           "the wide wall from the cutoff is %1 mm, the grid gives %2 mm: choose a DELTA that divides it")
                       .arg(QString::number(exact, 'f', 3), mm(a));
    return r;
}

/// Плоская волна: металл тел в ядре X — MAGNETIC, в ядре H — METAL. Стенки канала волны не меняются.
ModeSwitch planeWave(const Project &p, const Channel *c, ModeSwitch r)
{
    r.scene = ModeScene::PlaneWave;
    const bool toX = p.kernel == Kernel::H;
    for (const Shape &s : p.shapes) {
        if (!toX && s.plasma.any())
            return refuse(r, ModeScene::PlaneWave, tpl::tr("«%1» — плазма или среда с потерями. В ядре H таких блоков нет",
                                                           "'%1' is plasma or a lossy medium. The H kernel has no such blocks").arg(titleOf(s)));
    }
    r.project.kernel = toX ? Kernel::X : Kernel::H;
    // Закрытый канал со слоями и пластинами: ответ от ядра не зависит, менять нечего.
    bool layered = c && walled(*c, p, Material::Magnetic, c->from) && walled(*c, p, Material::Magnetic, c->to);
    for (const Shape &s : p.shapes)
        layered = layered && (s.isContour() ? isPlate(*c, s) || !enters(*c, s) : fillsSection(*c, s));
    if (layered) {
        r.ok = true;
        r.notes << tpl::tr("канал с плоской волной и слоями во всё сечение оба ядра считают одинаково: меняется только ядро",
                           "a plane-wave channel with full-section layers is computed identically by both kernels: only the kernel changes");
        return r;
    }

    QStringList bodies;
    bool circle = false, partial = false;
    for (Shape &s : r.project.shapes) {
        if (!s.isContour()) {
            partial |= s.material == Material::Dielectric;
            continue;
        }
        if (s.material != Material::Metal && s.material != Material::Magnetic)
            continue;
        // Стенка у края апертуры плоской волны — не тело, а граница пучка.
        bool guide = false;
        for (const Port &q : p.ports) {
            Channel g;
            g.alongX = isAlongX(q.side);
            g.from = std::min(q.from, q.to);
            g.to = std::max(q.from, q.to);
            const double plane = portPlane(q, p.box);
            double a0, a1, t0, t1;
            extent(g, s, &a0, &a1, &t0, &t1);
            const double near = 3.01 * p.delta;
            guide |= s.material == Material::Magnetic && plane >= a0 - near && plane <= a1 + near
                     && ((t1 <= g.from + p.delta && t1 >= g.from - near) || (t0 >= g.to - p.delta && t0 <= g.to + near));
        }
        if (guide)
            continue;
        s.material = s.material == Material::Metal ? Material::Magnetic : Material::Metal;
        for (EdgeSpec &e : s.edges) {
            if (e.material == Material::Metal || e.material == Material::Magnetic)
                e.material = e.material == Material::Metal ? Material::Magnetic : Material::Metal;
        }
        bodies << QStringLiteral("«%1»").arg(titleOf(s));
        circle |= s.kind == ShapeKind::Circle;
    }
    r.ok = true;
    if (!bodies.isEmpty())
        r.changes << (toX ? tpl::tr("металлические тела: METAL -> MAGNETIC (в ядре X это и есть металл): %1", "metal bodies: METAL -> MAGNETIC (this is what metal is in the X kernel): %1")
                          : tpl::tr("металлические тела: MAGNETIC -> METAL: %1", "metal bodies: MAGNETIC -> METAL: %1"))
                         .arg(bodies.join(QStringLiteral(", ")));
    r.notes << (toX ? tpl::tr("это другая задача: поле E теперь лежит в плоскости чертежа, раньше было поперёк. Ответ и должен стать другим",
                              "this is another problem: the E field now lies in the drawing plane, before it was across it. The answer is expected to change")
                    : tpl::tr("это другая задача: поле E теперь поперёк чертежа, раньше лежало в его плоскости. Ответ и должен стать другим",
                              "this is another problem: the E field is now across the drawing, before it lay in its plane. The answer is expected to change"));
    if (toX && circle)
        r.notes << tpl::tr("металлический круг в ядре X при некоторых радиусах считается неверно (AN-9). Сдвиньте радиус на сотые доли миллиметра "
                           "и сравните: ответ не должен заметно измениться",
                           "a metal circle in the X kernel is computed wrongly at some radii (AN-9). Shift the radius by hundredths of a millimetre "
                           "and compare: the answer must not change noticeably");
    if (toX && partial)
        r.notes << tpl::tr("диэлектрик, который не перекрывает всю волну, ядро X считает неверно (AN-5)",
                           "a dielectric that does not span the whole wave is computed wrongly by the X kernel (AN-5)");
    return r;
}

} // namespace

ModeSwitch switchMode(const Project &p, double narrow)
{
    ModeSwitch r;
    r.project = p;
    const bool toX = p.kernel == Kernel::H;
    if (p.ports.isEmpty() && p.shapes.isEmpty()) {
        r.project.kernel = toX ? Kernel::X : Kernel::H;
        r.ok = true;
        return r;
    }
    if (p.freqs.isEmpty() || !(p.delta > 0.0))
        return refuse(r, ModeScene::Complex, tpl::tr("сначала задайте частоты и шаг сетки", "set the frequencies and the grid step first"));

    Channel c;
    const bool channel = findChannel(p, &c);
    const bool h10 = std::any_of(p.ports.begin(), p.ports.end(), [](const Port &q) { return q.mode == PortMode::H10; });
    // В X-моде волновод виден по среде: у входа eps меньше единицы.
    bool filled = false;
    if (!toX && !h10 && channel) {
        for (const Shape &s : p.shapes) {
            double a0, a1, t0, t1;
            extent(c, s, &a0, &a1, &t0, &t1);
            const bool atPort = (a0 <= c.a0 + c.tol || a1 >= c.a1 - c.tol) && fillsSection(c, s) && !s.isContour();
            filled |= atPort && (hasNOnly(s.plasma) || projectAtFreq(p, p.freqs.first()).shapes[int(&s - p.shapes.constData())].eps < 1.0 - kSame);
        }
    }
    if (!h10 && !filled)
        return planeWave(p, channel ? &c : nullptr, r);
    if (!toX && h10) {
        for (const Shape &s : p.shapes) {
            if (s.plasma.any())
                return refuse(r, ModeScene::Complex, tpl::tr("«%1» — плазма или среда с потерями. В ядре H таких блоков нет",
                                                             "'%1' is plasma or a lossy medium. The H kernel has no such blocks").arg(titleOf(s)));
        }
        r.scene = ModeScene::Waveguide;
        r.project.kernel = Kernel::H;
        r.ok = true;
        r.notes << tpl::tr("задание уже нарисовано по правилам H-моды (стенки METAL, входы H10): меняется только ядро",
                           "the task is already drawn by the H-mode rules (METAL walls, H10 ports): only the kernel changes");
        return r;
    }

    const bool open = p.output.directionalPattern
                      || std::any_of(p.shapes.begin(), p.shapes.end(), [](const Shape &s) { return isAbsorber(s.material) && s.isContour(); });
    if (open)
        return refuse(r, ModeScene::Antenna, antennaText());
    if (p.sweep.active())
        return refuse(r, ModeScene::Complex, tpl::tr("в задании поворот фигур по шагам: в другом сечении его не повторить",
                                                     "the task rotates shapes over the steps: this cannot be repeated in the other section"));
    if (!channel)
        return refuse(r, ModeScene::Complex, tpl::tr("входы стоят в разных сечениях волновода. Перевести можно только прямой волновод одной ширины",
                                                     "the ports stand in different waveguide sections. Only a straight waveguide of one width can be converted"));
    const Material wall = toX ? Material::Metal : Material::Magnetic;
    for (const Shape &s : p.shapes) {
        if (s.isContour() ? enters(c, s) && !isPlate(c, s) : !fillsSection(c, s)) {
            double a0, a1, t0, t1;
            extent(c, s, &a0, &a1, &t0, &t1);
            if (t1 > c.from + c.tol && t0 < c.to - c.tol)
                return refuse(r, ModeScene::Complex, acrossText(s));
        }
        if (!s.isContour() && (!plainMedium(s) || (toX ? s.plasma.any() : s.plasma.any() && !hasNOnly(s.plasma)) || s.tanD > 0.0))
            return refuse(r, ModeScene::Complex, tpl::tr("«%1»: среда с профилем, движением, потерями или магнитным полем сама не переводится",
                                                         "'%1': a medium with a profile, motion, losses or a magnetic field is not converted automatically").arg(titleOf(s)));
    }
    if (toX && std::any_of(p.shapes.begin(), p.shapes.end(), [](const Shape &s) { return !s.isContour(); })
        && std::any_of(p.ports.begin(), p.ports.end(), [&](const Port &q) { return portUsesSignalFile(p, q); }))
        return refuse(r, ModeScene::Complex, tpl::tr("в волноводе диэлектрик, а сигнал подаёт все частоты сразу. В X-моде среда у такого волновода своя на каждой "
                                                     "частоте, поэтому считать надо по одной: задайте сигнал формулой",
                                                     "there is a dielectric in the waveguide and the signal carries all frequencies at once. In the X-mode the medium of such "
                                                     "a waveguide differs at every frequency, so compute them one by one: set the signal by a formula"));
    if (!walled(c, p, wall, c.from) || !walled(c, p, wall, c.to))
        return refuse(r, ModeScene::Antenna, tpl::tr("стенки волновода идут не по всей длине от входа до входа: канал открыт. ",
                                                     "the waveguide walls do not run all the way from port to port: the channel is open. ")
                                                 + antennaText());
    if (!p.variants.isEmpty())
        return refuse(r, ModeScene::Complex, tpl::tr("в задании есть варианты геометрии: переведите каждый отдельно",
                                                     "the task has geometry variants: convert each one separately"));

    r.scene = ModeScene::Waveguide;
    r.ok = true;
    r = toX ? waveguideToX(p, c, narrow, r) : waveguideToH(p, c, r);
    if (!r.ok)
        return r;
    const QString mark = toX ? tpl::tr("Переведено из H-моды: стенки MAGNETIC — металл, плазма заменяет широкую стенку a = %1 мм", "Converted from the H-mode: MAGNETIC walls are metal, plasma replaces the wide wall a = %1 mm").arg(mm(r.wide))
                             : tpl::tr("Переведено из X-моды: плазма заменена широкой стенкой a = %1 мм", "Converted from the X-mode: plasma replaced by the wide wall a = %1 mm").arg(mm(r.wide));
    r.project.description = p.description.isEmpty() ? mark : p.description + QStringLiteral(". ") + mark;
    r.notes << tpl::tr("устройство то же самое: S-матрица должна совпасть с прежней", "the device is the same: the S-matrix must match the previous one");
    return r;
}

} // namespace tpl

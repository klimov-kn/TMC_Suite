/// @file placement.cpp
/// @brief Реализация проверок размещения (`checkPlacement`) и вспомогательной геометрии.
///
/// Описание — в placement.h.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#placement
#include "placement.h"
#include "lang.h"

#include "expr.h"
#include "physics.h"
#include "sigfile.h"

#include <QMap>
#include <QPoint>
#include <QRectF>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace tpl {
namespace {

constexpr double kC = 299.792458; ///< скорость света, мм/нс

/// @brief Возвращает имя фигуры для текста замечания.
/// @param[in] s  фигура.
/// @return Имя или «фигура N».
QString titleOf(const Shape &s)
{
    return s.name.isEmpty() ? tpl::tr("фигура %1", "shape %1").arg(s.id) : s.name;
}

/// @brief Возвращает габарит фигуры.
/// @param[in] s  фигура.
/// @return Габаритный прямоугольник, мм.
RectMm boundsOf(const Shape &s)
{
    RectMm r;
    s.bounds(&r.xLo, &r.xHi, &r.yLo, &r.yHi);
    return r;
}

/// Пересекаются ли прямоугольники ПЛОЩАДЬЮ (касание по стороне — не пересечение).
/// @param[in] a    первый прямоугольник, мм.
/// @param[in] b    второй прямоугольник, мм.
/// @param[in] tol  допуск, мм.
/// @return true — общая площадь есть.
bool overlaps(const RectMm &a, const RectMm &b, double tol = 1e-9)
{
    return a.xLo < b.xHi - tol && b.xLo < a.xHi - tol && a.yLo < b.yHi - tol
           && b.yLo < a.yHi - tol;
}

/// Есть ли в фигуре концентрация электронов (числом, формулой или из файла).
/// @param[in] s  фигура.
/// @return true — задана N (не ноль, формула или файл).
bool hasConcentration(const Shape &s)
{
    const Plasma &pl = s.plasma;
    return pl.hasN && (pl.n != 0.0 || !pl.nFile.trimmed().isEmpty()
                       || !pl.nFormula.trimmed().isEmpty());
}

/// Диэлектрик с ПОЛОЖИТЕЛЬНОЙ добавкой eps (eps > 1) — то, что ядро X не совмещает с
/// плазмой в одном узле. Профиль формулой считаем положительным, если он даёт eps > 1
/// хоть в одной проверенной точке.
/// @param[in] s  фигура.
/// @return true — диэлектрик без плазмы с eps > 1 (у профиля — хоть в одной точке выборки).
bool hasPositiveEpsAdd(const Shape &s)
{
    if (s.plasma.any() || s.material != Material::Dielectric || s.isMoving())
        return false;
    if (!s.hasEpsProfile())
        return s.eps > 1.0;
    if (s.epsProfile.fromFile)
        return false; // что в файле — неизвестно, гадать не будем
    const ExprProgram prog = ExprProgram::compile(s.epsProfile.formula);
    for (const QPointF &pt : epsSamplePoints(s)) {
        const auto v = prog.evalEps(pt.x(), pt.y());
        if (v && *v > 1.0)
            return true;
    }
    return false;
}

/// Сетка точек внутри площади фигуры с шагом не мельче `step` (не больше 60x60 точек).
/// @param[in] s     фигура.
/// @param[in] step  желаемый шаг выборки, мм.
/// @return Точки габаритной сетки, попавшие в площадь фигуры, мм.
QVector<QPointF> areaPoints(const Shape &s, double step)
{
    QVector<QPointF> out;
    const RectMm r = boundsOf(s);
    const int nx = std::clamp(int(std::ceil((r.xHi - r.xLo) / step)), 1, 60);
    const int ny = std::clamp(int(std::ceil((r.yHi - r.yLo) / step)), 1, 60);
    for (int i = 0; i <= nx; ++i) {
        for (int j = 0; j <= ny; ++j) {
            const QPointF pt(r.xLo + (r.xHi - r.xLo) * i / nx, r.yLo + (r.yHi - r.yLo) * j / ny);
            if (shapeCovers(s, pt))
                out << pt;
        }
    }
    return out;
}

/// Отрезок контура с его материалом.
struct Segment {
    ///@{
    /// Начало и конец отрезка, мм.
    QPointF a, b;
    ///@}
    /// Материал стенки на отрезке.
    Material material = Material::Metal;
};

/// Контур фигуры отрезками — то, что ядро рисует у стенки (металл, магнитная стенка,
/// поглотитель). У прямоугольника — только существующие стороны и каждая со своим
/// материалом; у круга — дуги и радиальные стороны сектора.
/// @param[in] s  фигура.
/// @return Отрезки контура (круг — 64 хорды на дугу).
QVector<Segment> outline(const Shape &s)
{
    QVector<Segment> out;
    switch (s.kind) {
    case ShapeKind::Rectangle:
        for (int e = 0; e < 4; ++e) {
            if (s.edges[size_t(e)].present)
                out << Segment{s.edgeFrom(e), s.edgeTo(e), s.edgeMaterial(e)};
        }
        break;
    case ShapeKind::Circle: {
        constexpr double kTwoPi = 2.0 * 3.14159265358979323846;
        const bool full = (s.fiMax - s.fiMin) >= kTwoPi - 1e-9;
        const int n = 64;
        const auto at = [&](double r, double a) {
            return QPointF(s.center.x() + r * std::cos(a), s.center.y() + r * std::sin(a));
        };
        for (double r : {s.rMax, s.rMin}) {
            if (r <= 0.0)
                continue;
            for (int i = 0; i < n; ++i) {
                const double a0 = s.fiMin + (s.fiMax - s.fiMin) * i / n;
                const double a1 = s.fiMin + (s.fiMax - s.fiMin) * (i + 1) / n;
                out << Segment{at(r, a0), at(r, a1), s.material};
            }
        }
        if (!full) {
            out << Segment{at(s.rMin, s.fiMin), at(s.rMax, s.fiMin), s.material};
            out << Segment{at(s.rMin, s.fiMax), at(s.rMax, s.fiMax), s.material};
        }
        break;
    }
    case ShapeKind::Polygon:
    case ShapeKind::Polyline:
        for (int i = 1; i < s.points.size(); ++i)
            out << Segment{s.points.at(i - 1), s.points.at(i), s.material};
        if (s.kind == ShapeKind::Polygon && s.points.size() >= 3)
            out << Segment{s.points.last(), s.points.first(), s.material};
        break;
    }
    return out;
}

/// Точки по отрезкам контура заданного материала, с шагом не крупнее `step`.
/// @param[in] s     фигура (не контурная — пустой результат).
/// @param[in] m     материал отрезков, которые нужны.
/// @param[in] step  наибольший шаг между точками, мм.
/// @return Точки вдоль отрезков материала `m`, мм.
QVector<QPointF> outlinePoints(const Shape &s, Material m, double step)
{
    QVector<QPointF> out;
    if (!s.isContour())
        return out;
    for (const Segment &seg : outline(s)) {
        if (seg.material != m)
            continue;
        const double len = std::hypot(seg.b.x() - seg.a.x(), seg.b.y() - seg.a.y());
        const int n = std::clamp(int(std::ceil(len / step)), 1, 2000);
        for (int i = 0; i <= n; ++i)
            out << seg.a + (seg.b - seg.a) * (double(i) / n);
    }
    return out;
}

/// @brief Проверяет, лежит ли линия внутри области, а не на её краю.
/// @param[in] b         область расчёта.
/// @param[in] x         координата линии, мм.
/// @param[in] vertical  true — вертикальная линия (x = const), false — горизонтальная (y = const).
/// @return true — линия строго внутри области.
bool boxInterior(const Box &b, double x, bool vertical)
{
    // Сторона блока, лежащая на краю области, ничего не делит: за краем узлов нет.
    const double lo = vertical ? b.xMin : b.yMin;
    const double hi = vertical ? b.xMax : b.yMax;
    return x > lo + 1e-9 && x < hi - 1e-9;
}

} // namespace

void seatWalls(Project *p)
{
    const double d = p->delta;
    const auto isWall = [](const Shape &s) { return s.isContour() && s.material == Material::Magnetic && s.kind != ShapeKind::Circle; };
    if (std::none_of(p->ports.begin(), p->ports.end(), [](const Port &q) { return q.mode == PortMode::Plane; })
        || std::none_of(p->shapes.begin(), p->shapes.end(), isWall))
        return;

    // Ядро ставит вход и стенку по узлам, а мощность делит на заданную ширину входа: при ширине не в целое число
    // шагов |S21| между разными линиями ошибался на 2 % (четвертьволновый трансформатор: сумма мощностей 1,047).
    const auto onGrid = [d](double v, double from) { return from + std::round((v - from) / d) * d; };
    for (Port &q : p->ports) {
        const double from = portAlongY(q.side) ? p->box.yMin : p->box.xMin;
        q.from = onGrid(q.from, from);
        q.to = onGrid(q.to, from);
    }
    for (Shape &s : p->shapes) {
        if (!isWall(s))
            continue;
        for (QPointF &v : s.points)
            v = QPointF(onGrid(v.x(), p->box.xMin), onGrid(v.y(), p->box.yMin));
    }

    // Канал — это среды и, если вход стоит в пустоте, полоса напротив входа.
    QVector<QRectF> inside, media;
    for (const Shape &s : p->shapes) {
        if (!s.isContour() && s.kind == ShapeKind::Rectangle)
            media << QRectF(QPointF(s.xMin, s.yMin), QPointF(s.xMax, s.yMax));
    }
    inside = media;
    for (const Port &q : p->ports) {
        if (q.mode != PortMode::Plane)
            continue;
        const bool alongY = portAlongY(q.side);
        const double lo = std::min(q.from, q.to), hi = std::max(q.from, q.to), plane = portPlane(q, p->box);
        const QPointF mid = alongY ? QPointF(plane, (lo + hi) / 2) : QPointF((lo + hi) / 2, plane);
        if (std::none_of(media.begin(), media.end(), [&](const QRectF &r) { return r.adjusted(-d, -d, d, d).contains(mid); }))
            inside << (alongY ? QRectF(QPointF(p->box.xMin, lo), QPointF(p->box.xMax, hi)) : QRectF(QPointF(lo, p->box.yMin), QPointF(hi, p->box.yMax)));
    }
    const auto in = [&](const QPointF &q) { return std::any_of(inside.begin(), inside.end(), [&](const QRectF &r) { return r.contains(q); }); };
    const double probe = 1.5 * d;

    for (Shape &s : p->shapes) {
        if (!isWall(s))
            continue;
        if (s.kind == ShapeKind::Rectangle) {
            if (in(QPointF((s.xMin + s.xMax) / 2, s.yMax + probe)))
                s.yMax -= d;
            continue;
        }
        QVector<QPointF> pts = s.points;
        if (s.kind == ShapeKind::Polygon && !pts.isEmpty() && pts.first() != pts.last())
            pts << pts.first();
        // Каждая сторона сдвигается сама, вершина — пересечение соседних сторон.
        struct Line { QPointF a, b; };
        QVector<Line> lines;
        for (int i = 0; i + 1 < pts.size(); ++i) {
            const QPointF v = pts[i + 1] - pts[i];
            const double len = std::hypot(v.x(), v.y());
            if (len < d / 2)
                continue;
            QPointF n(-v.y() / len, v.x() / len);
            const QPointF mid = (pts[i] + pts[i + 1]) / 2;
            const bool plus = in(mid + n * probe), minus = in(mid - n * probe);
            if (minus && !plus)
                n = -n;
            QPointF shift;
            if (plus != minus)
                shift = QPointF(n.x() > 1e-9 ? -d : 0.0, n.y() > 1e-9 ? -d : 0.0);
            lines << Line{pts[i] + shift, pts[i + 1] + shift};
        }
        if (lines.isEmpty())
            continue;
        QVector<QPointF> out{lines.first().a};
        for (int i = 0; i + 1 < lines.size(); ++i) {
            const QPointF u = lines[i].b - lines[i].a, v = lines[i + 1].b - lines[i + 1].a, w = lines[i + 1].a - lines[i].a;
            const double cross = u.x() * v.y() - u.y() * v.x();
            if (std::fabs(cross) < 1e-9 * std::hypot(u.x(), u.y()) * std::hypot(v.x(), v.y())) {
                out << lines[i].b;
                if (lines[i].b != lines[i + 1].a)
                    out << lines[i + 1].a;
            } else {
                out << lines[i].a + u * ((w.x() * v.y() - w.y() * v.x()) / cross);
            }
        }
        out << lines.last().b;
        for (QPointF &v : out)
            v = QPointF(std::max(v.x(), p->box.xMin), std::max(v.y(), p->box.yMin));
        s.points = out;
    }

    for (Shape &s : p->shapes) {
        if (s.isContour() || s.kind != ShapeKind::Rectangle)
            continue;
        const QRectF r(QPointF(s.xMin, s.yMin), QPointF(s.xMax, s.yMax));
        // Сторона, за которой канала нигде нет, стоит у стенки.
        const auto free = [&](const QPointF &a, const QPointF &b, const QPointF &out) {
            for (int i = 1; i < 40; ++i) {
                if (in(a + (b - a) * (i / 40.0) + out * probe))
                    return false;
            }
            return true;
        };
        if (free(r.topLeft(), r.topRight(), QPointF(0, -1)))
            s.yMin = std::max(p->box.yMin, s.yMin - d);
        if (free(r.bottomLeft(), r.bottomRight(), QPointF(0, 1)))
            s.yMax = std::min(p->box.yMax, s.yMax + d);
        if (free(r.topLeft(), r.bottomLeft(), QPointF(-1, 0)))
            s.xMin = std::max(p->box.xMin, s.xMin - d);
        if (free(r.topRight(), r.bottomRight(), QPointF(1, 0)))
            s.xMax = std::min(p->box.xMax, s.xMax + d);
    }
}

bool patternWindowCloses(const Project &p, double tMin, double tMax)
{
    for (double f : p.freqs) {
        if (f <= 0.0 || tMax <= tMin)
            continue;
        const int periods = int((tMax - tMin) * f + 0.9999);
        if (tMin + periods / f >= p.timeMax - 1e-9)
            return false;
    }
    return true;
}

double patternWindowSafeEnd(const Project &p, double tMin, double want)
{
    if (patternWindowCloses(p, tMin, want))
        return want;
    double fMin = 0.0;
    for (double f : p.freqs) {
        if (f > 0.0)
            fMin = fMin > 0.0 ? std::min(fMin, f) : f;
    }
    if (fMin <= 0.0)
        return want;
    // На период самой низкой частоты раньше конца счёта — и вниз до сотых, чтобы в
    // задании стояло читаемое число.
    double end = std::floor((p.timeMax - 1.0 / fMin - 1e-3) * 100.0) / 100.0;
    end = std::min(end, want);
    for (int i = 0; i < 1000 && end > tMin && !patternWindowCloses(p, tMin, end); ++i)
        end -= 0.01;
    return end;
}

int idealDirection(const Box &b, const Shape &s, double delta)
{
    const double t = 1.5 * delta; // ядро прижимает к краю слой, не дошедший до него на шаг
    const bool l = s.xMin < b.xMin + t, r = s.xMax > b.xMax - t, d = s.yMin < b.yMin + t, u = s.yMax > b.yMax - t;
    const bool x = l != r, y = d != u;
    if (x && y) {
        const double w = s.xMax - s.xMin, h = s.yMax - s.yMin;
        return std::fabs(w - h) < 0.5 * delta ? 3 : (h > w ? 1 : 2);
    }
    return x ? 1 : (y ? 2 : 0);
}

QVector<Shape> idealFrame(const Project &p)
{
    QVector<Shape> out;
    const Box &b = p.box;
    const double t = kIdealGood * p.delta;
    if (p.delta <= 0.0 || b.xMax - b.xMin < 4.0 * t || b.yMax - b.yMin < 4.0 * t)
        return out;
    const char *names[4][2] = {{"поглотитель снизу", "absorber bottom"}, {"поглотитель справа", "absorber right"},
                               {"поглотитель сверху", "absorber top"}, {"поглотитель слева", "absorber left"}};
    for (int e = 0; e < 4; ++e) {
        const bool vert = e == 1 || e == 3; // край вдоль Y
        const double at = e == 0 ? b.yMin : e == 1 ? b.xMax : e == 2 ? b.yMax : b.xMin;
        const double lo = vert ? b.yMin : b.xMin, hi = vert ? b.yMax : b.xMax;
        bool closed = false;
        for (const Shape &s : p.shapes) {
            if (!s.isContour() || !isAbsorber(s.material) || s.kind != ShapeKind::Rectangle)
                continue;
            const double from = vert ? s.yMin : s.xMin, to = vert ? s.yMax : s.xMax;
            const double gap = e == 0 ? s.yMin - at : e == 1 ? at - s.xMax : e == 2 ? at - s.yMax : s.xMin - at;
            closed |= gap < 1.5 * p.delta && to - from > 0.3 * (hi - lo);
        }
        if (closed)
            continue;
        QVector<QPointF> busy; // входы у этого края
        for (const Port &q : p.ports)
            if (portAlongY(q.side) == vert && std::fabs(portPlane(q, b) - at) < t + 0.5 * p.delta)
                busy << QPointF(std::min(q.from, q.to), std::max(q.from, q.to));
        std::sort(busy.begin(), busy.end(), [](const QPointF &m, const QPointF &n) { return m.x() < n.x(); });
        busy << QPointF(hi, hi);
        double from = lo;
        for (const QPointF &q : busy) {
            const double to = std::min(q.x(), hi);
            if (to - from > t) {
                Shape s;
                s.kind = ShapeKind::Rectangle;
                s.material = Material::AbsorberIdeal;
                s.name = tpl::tr(names[e][0], names[e][1]);
                s.xMin = vert ? (e == 3 ? b.xMin : b.xMax - t) : from;
                s.xMax = vert ? (e == 3 ? b.xMin + t : b.xMax) : to;
                s.yMin = vert ? from : (e == 0 ? b.yMin : b.yMax - t);
                s.yMax = vert ? to : (e == 0 ? b.yMin + t : b.yMax);
                out << s;
            }
            from = std::max(from, q.y());
        }
    }
    return out;
}

double patternContourMargin(const Project &p)
{
    return 10.0 * p.delta;
}

Box patternContour(const Project &p)
{
    const Box &b = p.box;
    const double mg = patternContourMargin(p), t = 1.5 * p.delta;
    Box c{b.xMin + mg, b.xMax - mg, b.yMin + mg, b.yMax - mg};
    for (const Shape &s : p.shapes) {
        if (s.material != Material::AbsorberIdeal || s.kind != ShapeKind::Rectangle)
            continue;
        const int dir = idealDirection(b, s, p.delta);
        if (dir & 1) {
            if (s.xMin < b.xMin + t) c.xMin = std::max(c.xMin, s.xMax + 2 * p.delta);
            else c.xMax = std::min(c.xMax, s.xMin - 2 * p.delta);
        }
        if (dir & 2) {
            if (s.yMin < b.yMin + t) c.yMin = std::max(c.yMin, s.yMax + 2 * p.delta);
            else c.yMax = std::min(c.yMax, s.yMin - 2 * p.delta);
        }
    }
    return c;
}

RectMm plasmaBRect(const Project &p, const Shape &s, bool *widened)
{
    const RectMm base = boundsOf(s);
    RectMm r = base;
    if (widened)
        *widened = false;
    if (p.delta <= 0.0 || s.plasma.bExact)
        return r;

    const double m = kBMarginCells * p.delta;
    // Чужая плазма: блок B, которого раньше она не касалась, не должен на неё залезть —
    // у неё своё поле (или никакого), и наше её молча подмагнитило бы.
    QVector<RectMm> foreign;
    for (const Shape &o : p.shapes) {
        if (o.id == s.id || !hasConcentration(o))
            continue;
        const RectMm ob = boundsOf(o);
        if (!overlaps(base, ob))
            foreign << ob;
    }

    // Формулу B ядро посчитает и в новых узлах. Особенность вне фигуры (у токамака
    // `2*1480/(1480-x)`) дала бы там деление на ноль и ошибку шага — проверяем полосу.
    const QString formula = s.plasma.bFormula.trimmed();
    const ExprProgram prog = formula.isEmpty() ? ExprProgram() : ExprProgram::compile(formula);
    const QPointF o = s.plasma.customOrigin && s.kind != ShapeKind::Circle ? s.plasma.origin
                                                                            : QPointF(0.0, 0.0);
    const auto formulaOk = [&](const RectMm &strip) {
        if (formula.isEmpty())
            return true;
        if (!prog.valid())
            return false;
        for (int i = 0; i <= 8; ++i) {
            for (int j = 0; j <= 8; ++j) {
                const double x = strip.xLo + (strip.xHi - strip.xLo) * i / 8.0 - o.x();
                const double y = strip.yLo + (strip.yHi - strip.yLo) * j / 8.0 - o.y();
                const auto v = prog.evalEps(x, y);
                if (!v || !std::isfinite(*v))
                    return false;
            }
        }
        return true;
    };

    // Каждую сторону — отдельно: упёрлась одна, остальные расширяются всё равно.
    for (int side = 0; side < 4; ++side) {
        RectMm c = r;
        RectMm strip = r;
        switch (side) {
        case 0: c.xLo = std::max(p.box.xMin, r.xLo - m); strip.xHi = r.xLo; strip.xLo = c.xLo; break;
        case 1: c.xHi = std::min(p.box.xMax, r.xHi + m); strip.xLo = r.xHi; strip.xHi = c.xHi; break;
        case 2: c.yLo = std::max(p.box.yMin, r.yLo - m); strip.yHi = r.yLo; strip.yLo = c.yLo; break;
        case 3: c.yHi = std::min(p.box.yMax, r.yHi + m); strip.yLo = r.yHi; strip.yHi = c.yHi; break;
        }
        const bool grows = c.xLo < r.xLo - 1e-12 || c.xHi > r.xHi + 1e-12 || c.yLo < r.yLo - 1e-12
                           || c.yHi > r.yHi + 1e-12;
        if (!grows)
            continue;
        bool blocked = !formulaOk(strip);
        for (const RectMm &f : foreign)
            blocked |= overlaps(c, f);
        if (blocked)
            continue;
        r = c;
        if (widened)
            *widened = true;
    }
    return r;
}

void defaultRecordWindow(double t, double *lo, double *hi)
{
    *lo = std::max(0.0, t - std::max(3.0, t * 0.25));
    *hi = t;
}

void fitRecordWindow(double tOld, double t, double loOld, double hiOld, double *lo, double *hi)
{
    if (t <= 0.0)
        return;
    // Поля хранят три знака — точнее сравнивать нечего.
    const auto same = [](double a, double b) { return std::fabs(a - b) < 1.5e-3; };
    const bool typedLo = !same(*lo, loOld);
    const bool typedHi = !same(*hi, hiOld);

    if (!typedLo && !typedHi) {
        double ruleLo = 0.0, ruleHi = 0.0;
        defaultRecordWindow(tOld, &ruleLo, &ruleHi);
        const bool byRule = same(*lo, ruleLo) && same(*hi, ruleHi);
        if ((byRule && !same(tOld, t)) || *hi > t || *lo >= *hi)
            defaultRecordWindow(t, lo, hi);
        return;
    }
    if (*hi > t)
        *hi = t;
    if (*lo < *hi)
        return;
    if (typedHi && !typedLo) {
        *lo = std::max(0.0, *hi - std::max(hiOld - loOld, 1e-3));
        if (*lo < *hi)
            return;
    } else if (*lo < t) {
        *hi = t;
        return;
    }
    defaultRecordWindow(t, lo, hi);
}

WallThickness wallThickness(const Project &p, const Shape &s, bool *alongX)
{
    const bool magnetic = s.material == Material::Magnetic;
    if (s.kind != ShapeKind::Rectangle || s.plasma.any() || s.hasEpsProfile() || s.isMoving()
        || (!magnetic && s.material != Material::Absorber) || p.delta <= 0.0
        || !s.hasUniformEdges())
        return WallThickness::Ok; // стороны порознь пишутся ломаными — у них своей толщины нет

    const double d = p.delta;
    // Граница ровно посередине между узлами уходит вверх, как у ядра (сверено прогоном
    // 48 стенок в H и X); 1e-9 — шум деления.
    const double tol = 1e-4;
    const auto node = [&](double v, double lo) { return int((v - lo) / d + 0.5 + 1e-9); };

    const double xLo = std::max(s.xMin, p.box.xMin + d);
    const double xHi = std::min(s.xMax, p.box.xMax - (magnetic ? d : 2.0 * d));
    const int nx = node(xHi, p.box.xMin) - node(xLo, p.box.xMin);
    int ny = 2;
    if (!magnetic) {
        const double yLo = std::max(s.yMin, p.box.yMin + d);
        const double yHi = std::min(s.yMax, p.box.yMax - 2.0 * d);
        ny = node(yHi, p.box.yMin) - node(yLo, p.box.yMin);
    }
    const double w = s.xMax - s.xMin;
    const double t = s.yMax - s.yMin;
    if (nx < 2 || ny < 2) {
        if (alongX)
            *alongX = nx < 2;
        return WallThickness::Rejected;
    }
    if (std::min(w, t) < (kWallCells - tol) * d) {
        if (alongX)
            *alongX = w <= t;
        return WallThickness::Thin;
    }
    return WallThickness::Ok;
}

bool thickenWall(const Project &p, Shape *s)
{
    bool changed = false;
    for (int pass = 0; pass < 2; ++pass) { // тонкими могут быть обе стороны
        bool alongX = true;
        if (wallThickness(p, *s, &alongX) == WallThickness::Ok)
            break;
        double &lo = alongX ? s->xMin : s->yMin;
        double &hi = alongX ? s->xMax : s->yMax;
        // Область, в которой ядро стенку не подрезает: шаг от края, у поглотителя
        // справа и сверху — два.
        const double far = s->material == Material::Absorber ? 2.0 * p.delta : p.delta;
        const double bLo = (alongX ? p.box.xMin : p.box.yMin) + p.delta;
        const double bHi = (alongX ? p.box.xMax : p.box.yMax) - far;
        const double want = kWallCells * p.delta;
        const double mid = (bLo + bHi) / 2.0;
        if ((lo + hi) / 2.0 >= mid) { // верхняя/правая стенка: растём наружу, вверх
            lo = std::max(lo, bLo);
            hi = lo + want;
            if (hi > bHi) {
                hi = std::max(bHi, bLo + want);
                lo = hi - want;
            }
        } else {
            hi = std::min(hi, bHi);
            lo = hi - want;
            if (lo < bLo) {
                lo = bLo;
                hi = lo + want;
            }
        }
        changed = true;
    }
    return changed;
}

double steadyStateTime(const Project &p)
{
    // Возбуждение, которое вообще может выйти на установившийся режим, — непрерывная
    // несущая (формулой) или окно с несущей. Гаусс и сигнал из файла — это импульс
    // или многотон, у них своя обработка и своё предупреждение ядра (Б-22).
    double start = -1.0;
    for (const Port &q : p.ports) {
        const bool active = p.exciters.isEmpty() ? q.active : p.exciters.contains(q.id);
        if (!active || q.signal.source != SignalSource::Formula
            || q.signal.shape == SignalShape::Gaussian || q.signal.shape == SignalShape::Smooth)
            continue;
        Port on = q;
        on.active = true;
        start = std::max(start, portWindow(on, p.timeMax).tMin);
    }
    if (start < 0.0)
        return 0.0;

    // Самая «медленная» среда: волна в диэлектрике идёт в sqrt(eps) раз медленнее.
    double eps = 1.0;
    for (const Shape &s : p.shapes) {
        if (!s.plasma.any() && s.material == Material::Dielectric && !s.hasEpsProfile())
            eps = std::max(eps, s.eps);
    }
    const double diag = std::hypot(p.box.width(), p.box.height());
    // Один проход по диагонали — нижняя граница: раньше поле просто не дошло до всех
    // уголков области. В резонаторе установление дольше, но сколько — генератор не
    // знает, а пугать замечанием каждое рабочее задание нельзя.
    return start + diag * std::sqrt(eps) / kC;
}

namespace {

/// Расстояние от точки до отрезка, мм.
double segmentDistance(const QPointF &pt, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const double len = QPointF::dotProduct(ab, ab);
    const double t = len > 0.0 ? std::clamp(QPointF::dotProduct(pt - a, ab) / len, 0.0, 1.0) : 0.0;
    const QPointF d = pt - (a + ab * t);
    return std::hypot(d.x(), d.y());
}

/// Имя датчика годится для ядра и файла.
bool sensorNameOk(const QString &name)
{
    return !name.isEmpty() && name.size() <= 64
           && std::all_of(name.cbegin(), name.cend(), [](QChar c) {
                  const ushort u = c.unicode();
                  return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_' || u == '-';
              });
}

} // namespace

QVector<QPointF> sensorPoints(const Sensor &s, double step)
{
    QVector<QPointF> out;
    if (s.kind == Sensor::Kind::Point) {
        out << s.a;
    } else if (s.kind == Sensor::Kind::Arc) {
        if (!(s.r > 0.0) || !(s.fiStep > 0.0) || s.fiMax < s.fiMin || (s.fiMax - s.fiMin) / s.fiStep > 3600.0)
            return out;
        // Полный круг: последняя точка совпала бы с первой — ядро её тоже не ставит.
        const bool full = s.fiMax - s.fiMin >= 360.0 - 1e-9;
        for (int i = 0;; ++i) {
            const double fi = s.fiMin + i * s.fiStep;
            if (fi > s.fiMax + 1e-9 || (full && fi > s.fiMin + 360.0 - 1e-9))
                break;
            const double a = fi * 3.14159265358979323846 / 180.0;
            out << s.a + QPointF(s.r * std::cos(a), s.r * std::sin(a));
        }
    } else {
        const double len = std::hypot(s.b.x() - s.a.x(), s.b.y() - s.a.y());
        if (!(len > 0.0) || !(step > 0.0))
            return out;
        const int n = std::clamp(int(std::ceil(len / step)), 1, 20000);
        for (int i = 0; i <= n; ++i)
            out << s.a + (s.b - s.a) * (double(i) / n);
    }
    return out;
}

QPointF insideForSensor(const Project &p, const QPointF &pt)
{
    const double m = std::min({kSensorCells * p.delta, p.box.width() / 2.0, p.box.height() / 2.0});
    return QPointF(std::clamp(pt.x(), p.box.xMin + m, p.box.xMax - m), std::clamp(pt.y(), p.box.yMin + m, p.box.yMax - m));
}

QVector<SensorIssue> sensorIssues(const Project &p, const Sensor &s)
{
    QVector<SensorIssue> bad, note;
    const auto nice = [](double v) { return QString::number(v, 'g', 6); };
    if (!sensorNameOk(s.name)) {
        bad << SensorIssue{true, tpl::tr("имя датчика — 1…64 латинские буквы, цифры, «_» и «-»: оно входит в имя файла",
                                         "a sensor name is 1-64 Latin letters, digits, '_' and '-': it is a part of the file name")};
    }
    for (const Sensor &q : p.sensors) {
        if (q.id != s.id && q.name.compare(s.name, Qt::CaseInsensitive) == 0) {
            bad << SensorIssue{true, tpl::tr("датчик с таким именем уже есть: второй файл стёр бы первый",
                                             "a sensor with this name already exists: the second file would overwrite the first")};
            break;
        }
    }
    if (p.delta <= 0.0 || p.box.width() <= 0.0 || p.box.height() <= 0.0)
        return bad;
    const bool line = s.kind == Sensor::Kind::Line;
    const QVector<QPointF> pts = sensorPoints(s, p.delta);
    if (pts.isEmpty()) {
        bad << SensorIssue{true, line ? tpl::tr("концы отрезка совпадают", "the ends of the segment coincide")
                                      : tpl::tr("у дуги нужны R > 0, шаг угла > 0, начало не больше конца и не больше 3601 точки",
                                                "an arc needs R > 0, angle step > 0, start not above end and at most 3601 points")};
        return bad;
    }

    const double gap = kSensorCells * p.delta, tol = 1e-6 * p.delta;
    // Отрезок доходит до края области и стенок: ядру нужен только сам узел внутри сетки.
    const double edge = line ? 0.0 : gap;
    int outside = 0, atEdge = 0, atWall = 0, inAbsorber = 0, nearAbsorber = 0, nearPort = 0, inMedium = 0;
    QString wallName, absorberName, portName, mediumName;
    double nearest = 1e300;
    for (const QPointF &pt : pts) {
        const double in = std::min({pt.x() - p.box.xMin, p.box.xMax - pt.x(), pt.y() - p.box.yMin, p.box.yMax - pt.y()});
        outside += in < -tol;
        atEdge += in >= -tol && in < edge - tol;
        if (line || in < -tol)
            continue;
        bool wall = false, absorber = false, close = false;
        for (const Shape &shape : p.shapes) {
            if (shape.isContour()) {
                for (const Segment &g : outline(shape)) {
                    const double dist = segmentDistance(pt, g.a, g.b);
                    if (dist >= gap - tol)
                        continue;
                    if (isAbsorber(g.material)) {
                        close = true;
                        absorber |= dist < p.delta - tol;
                        absorberName = titleOf(shape);
                    } else {
                        wall = true;
                        wallName = titleOf(shape);
                    }
                }
            } else if (p.kernel == Kernel::X && shapeCovers(shape, pt)
                       && (shape.plasma.any() || shape.hasEpsProfile() || shape.eps != 1.0 || hasEpsTable(shape))) {
                ++inMedium;
                mediumName = titleOf(shape);
            }
        }
        atWall += wall;
        inAbsorber += absorber;
        nearAbsorber += close && !absorber;
        for (const Port &q : p.ports) {
            const bool alongY = portAlongY(q.side);
            const double plane = portPlane(q, p.box);
            const QPointF a = alongY ? QPointF(plane, q.from) : QPointF(q.from, plane);
            const QPointF b = alongY ? QPointF(plane, q.to) : QPointF(q.to, plane);
            const double dist = segmentDistance(pt, a, b);
            if (dist < gap - tol) {
                ++nearPort;
                portName = q.name;
            }
            if (q.active)
                nearest = std::min(nearest, dist);
        }
    }

    const auto count = [&](int n) {
        return s.kind == Sensor::Kind::Arc ? tpl::tr(" (точек дуги: %1 из %2)", " (arc points: %1 of %2)").arg(n).arg(pts.size()) : QString();
    };
    const QString steps = tpl::tr("%1 шага сетки = %2 мм", "%1 grid steps = %2 mm").arg(int(kSensorCells)).arg(nice(gap));
    if (outside)
        bad << SensorIssue{true, tpl::tr("датчик вне счётной области%1: поля там нет", "the sensor is outside the domain%1: there is no field there")
                                     .arg(count(outside))};
    if (atEdge)
        bad << SensorIssue{true, tpl::tr("датчик слишком близко к краю области%1: нужен отступ не меньше %2",
                                         "the sensor is too close to the domain edge%1: the offset must be at least %2")
                                     .arg(count(atEdge), steps)};
    if (atWall)
        bad << SensorIssue{true, tpl::tr("датчик вплотную к стенке «%1»%2: нужен отступ не меньше %3",
                                         "the sensor is right at the wall '%1'%2: the offset must be at least %3")
                                     .arg(wallName, count(atWall), steps)};
    if (inAbsorber)
        bad << SensorIssue{true, tpl::tr("датчик стоит на поглотителе «%1»%2: волна там уже ослаблена",
                                         "the sensor is on the absorber '%1'%2: the wave is already attenuated there")
                                     .arg(absorberName, count(inAbsorber))};
    if (nearAbsorber)
        note << SensorIssue{false, tpl::tr("датчик ближе %1 к поглотителю «%2»%3: видны отражения от него",
                                           "the sensor is closer than %1 to the absorber '%2'%3: its reflections are seen")
                                       .arg(steps, absorberName, count(nearAbsorber))};
    if (nearPort)
        note << SensorIssue{false, tpl::tr("датчик ближе %1 к входу «%2»%3: поле у входа ещё не сложилось в волну",
                                           "the sensor is closer than %1 to the port '%2'%3: the field has not formed a wave there yet")
                                       .arg(steps, portName, count(nearPort))};
    if (inMedium)
        note << SensorIssue{false, tpl::tr("датчик X-ядра стоит в среде «%1»%2: поток энергии верен, а E и H по отдельности — "
                                           "предварительные",
                                           "an X-kernel sensor is inside the medium '%1'%2: the energy flow is right, E and H taken "
                                           "separately are preliminary")
                                       .arg(mediumName, count(inMedium))};
    constexpr double kC = 299.792458; // мм/нс
    if (nearest < 1e299 && nearest / kC > p.timeMax)
        note << SensorIssue{false, tpl::tr("волна не дойдёт до датчика за время счёта: ей нужно не меньше %1 нс",
                                           "the wave will not reach the sensor within the computation time: it needs at least %1 ns")
                                       .arg(nice(nearest / kC))};
    return bad + note;
}

namespace {

/// @name Заполнение канала по высоте (ядро X)
///
/// Ядро X хранит среду в узле, а поле E, поперечное волне, — в связях между узлами. Пока границы
/// сред идут поперёк волны от стенки до стенки, это одно и то же. Если граница идёт вдоль волны
/// (вставка на часть высоты, круглый стержень), ответ неверен: при вставке на половину высоты ядро
/// дало |S11| = 0,297 вместо 0,016 (ISSUES.md, AN-5). Проверка ищет такие границы на сетке.
///@{

/// Влияет ли фигура на среду ядра X.
bool isMedium(const Shape &s)
{
    if (s.isContour() || s.isMoving())
        return false;
    if (s.plasma.any())
        return true;
    return s.material == Material::Dielectric
           && (s.eps != 1.0 || hasEpsTable(s) || s.hasEpsProfile() || hasLossTangent(s));
}

/// Меняется ли формула среды вдоль x или вдоль y.
/// @param[in] formula  формула от координат, отсчитанных от `origin`
/// @param[in] origin   анкер формулы, мм
/// @param[in] r        границы фигуры, мм
/// @param[in] alongX   true — вдоль x, false — вдоль y
bool formulaVaries(const QString &formula, const QPointF &origin, const RectMm &r, bool alongX)
{
    if (formula.trimmed().isEmpty())
        return false;
    const ExprProgram prog = ExprProgram::compile(formula);
    if (!prog.valid())
        return false; // о неверной формуле говорит validate()
    constexpr int kN = 12;
    double lo = 0.0, hi = 0.0, step = 0.0;
    bool any = false;
    for (int i = 0; i <= kN; ++i) {
        std::optional<double> first;
        for (int j = 0; j <= kN; ++j) {
            const double u = (alongX ? j : i) / double(kN), v = (alongX ? i : j) / double(kN);
            const auto val = prog.evalEps(r.xLo + (r.xHi - r.xLo) * u - origin.x(),
                                          r.yLo + (r.yHi - r.yLo) * v - origin.y());
            if (!val || !std::isfinite(*val))
                continue;
            lo = any ? std::min(lo, *val) : *val;
            hi = any ? std::max(hi, *val) : *val;
            any = true;
            if (!first)
                first = val;
            step = std::max(step, std::fabs(*val - *first));
        }
    }
    return step > 1e-6 * std::max(std::fabs(lo), std::fabs(hi));
}

/// Среда каждой клетки: числа складываются, как в ядре; формулы и файлы различаются текстом.
struct CellMedium {
    double add = 0.0, n = 0.0, b = 0.0, y = 0.0, s = 0.0;
    QString text;

    bool operator==(const CellMedium &o) const
    {
        const auto same = [](double u, double v) {
            return std::fabs(u - v) <= 1e-9 * std::max({1e-300, std::fabs(u), std::fabs(v)});
        };
        // Поле B без электронов на волну не действует.
        const bool gas = n != 0.0 || text.contains(QLatin1Char('N'));
        return std::fabs(add - o.add) <= 1e-9 && same(n, o.n) && same(y, o.y) && same(s, o.s)
               && text == o.text && (!gas || same(b, o.b));
    }
};

/// Предупреждает о средах, граница которых не идёт поперёк волны от стенки до стенки.
/// @param[in]     p        задание для ядра X
/// @param[in]     enabled  участвует ли фигура (варианты геометрии)
/// @param[in,out] seen     о каких фигурах уже сказано
/// @param[in,out] w        предупреждения
template <typename Enabled>
void checkFilling(const Project &p, Enabled enabled, QSet<int> *seen, QStringList *w)
{
    QVector<const Shape *> media;
    for (const Shape &s : p.shapes) {
        if (isMedium(s) && enabled(s) && !p.sweep.rotates(s.id))
            media << &s;
    }
    if (media.isEmpty() || p.ports.isEmpty())
        return;
    // Металл — METAL, входы — H10, поля B нет: поле E поперёк чертежа, и уравнение ядра точное при любой форме среды.
    const bool electric = std::all_of(p.ports.cbegin(), p.ports.cend(), [](const Port &q) { return q.mode == PortMode::H10; })
        && std::none_of(p.shapes.cbegin(), p.shapes.cend(),
                        [&](const Shape &s) { return enabled(s) && (s.material == Material::Magnetic || (isMedium(s) && s.plasma.hasB)); });
    if (electric)
        return;

    // Клетка — половина шага: зазор в один шаг занимает две клетки. Большая область — грубее.
    double h = p.delta / 2.0;
    while ((p.box.width() / h) * (p.box.height() / h) > 1.2e6)
        h *= 2.0;
    const int nx = int(std::lround(p.box.width() / h)), ny = int(std::lround(p.box.height() / h));
    if (nx < 2 || ny < 2)
        return;
    const auto at = [nx](int i, int j) { return size_t(j) * size_t(nx) + size_t(i); };
    const auto cx = [&](int i) { return p.box.xMin + (i + 0.5) * h; };
    const auto cy = [&](int j) { return p.box.yMin + (j + 0.5) * h; };
    // Прямоугольники ядро ставит по узлам сетки — так же и здесь.
    const auto snapped = [&](const Shape &s) {
        Shape r = s;
        if (s.kind == ShapeKind::Rectangle) {
            const auto node = [&](double v, double lo) { return lo + std::floor((v - lo) / p.delta + 0.5 + 1e-9) * p.delta; };
            r.xMin = node(s.xMin, p.box.xMin);
            r.xMax = node(s.xMax, p.box.xMin);
            r.yMin = node(s.yMin, p.box.yMin);
            r.yMax = node(s.yMax, p.box.yMin);
        }
        return r;
    };

    // Стенки: клетки, по которым проходит контур.
    std::vector<char> cell(size_t(nx) * size_t(ny), 0); // 0 — не канал, 1 — стенка, 2 — канал
    for (const Shape &s : p.shapes) {
        if (!s.isContour() || s.isMoving() || !enabled(s))
            continue;
        for (const Segment &g : outline(snapped(s))) {
            const double len = std::hypot(g.b.x() - g.a.x(), g.b.y() - g.a.y());
            const int n = std::min(200000, int(std::ceil(len / (h / 4.0))) + 1);
            for (int k = 0; k <= n; ++k) {
                const QPointF q = g.a + (g.b - g.a) * (double(k) / n);
                const int i = int(std::floor((q.x() - p.box.xMin) / h + 1e-6));
                const int j = int(std::floor((q.y() - p.box.yMin) / h + 1e-6));
                if (i >= 0 && i < nx && j >= 0 && j < ny)
                    cell[at(i, j)] = 1;
            }
        }
    }

    // Клетки у входов; от них заливкой — весь канал.
    struct Line { const Port *port; QVector<QPoint> cells; };
    QVector<Line> lines;
    std::vector<QPoint> queue;
    for (const Port &q : p.ports) {
        const bool alongY = portAlongY(q.side);
        const bool low = q.side == PortSide::Left || q.side == PortSide::Bottom;
        const double lo = alongY ? p.box.xMin : p.box.yMin, hi = alongY ? p.box.xMax : p.box.yMax;
        const double plane = q.plane.value_or(low ? lo : hi);
        const int nA = alongY ? nx : ny, nB = alongY ? ny : nx;
        const int k = std::clamp(int(std::floor((plane - lo) / h + 1e-6)) + (low ? 2 : -3), 0, nA - 1);
        const double from = std::min(q.from, q.to), to = std::max(q.from, q.to);
        Line line{&q, {}};
        for (int m = 0; m < nB; ++m) {
            const double c = alongY ? cy(m) : cx(m);
            const QPoint pt = alongY ? QPoint(k, m) : QPoint(m, k);
            if (c < from || c > to || cell[at(pt.x(), pt.y())] == 1)
                continue;
            line.cells << pt;
            if (cell[at(pt.x(), pt.y())] == 0) {
                cell[at(pt.x(), pt.y())] = 2;
                queue.push_back(pt);
            }
        }
        lines << line;
    }
    while (!queue.empty()) {
        const QPoint c = queue.back();
        queue.pop_back();
        for (const QPoint &d : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
            const int i = c.x() + d.x(), j = c.y() + d.y();
            if (i < 0 || i >= nx || j < 0 || j >= ny || cell[at(i, j)] != 0)
                continue;
            cell[at(i, j)] = 2;
            queue.push_back(QPoint(i, j));
        }
    }

    // Набор фигур в клетке -> номер среды; одинаковые по числам среды получают один номер.
    std::vector<int> med(cell.size(), 0);
    QVector<QVector<int>> sets{{}};
    QMap<QVector<int>, int> index{{QVector<int>(), 0}};
    for (int m = 0; m < media.size(); ++m) {
        const Shape s = snapped(*media.at(m));
        const RectMm r = boundsOf(s);
        const int i0 = std::clamp(int((r.xLo - p.box.xMin) / h) - 1, 0, nx - 1), i1 = std::clamp(int((r.xHi - p.box.xMin) / h) + 1, 0, nx - 1);
        const int j0 = std::clamp(int((r.yLo - p.box.yMin) / h) - 1, 0, ny - 1), j1 = std::clamp(int((r.yHi - p.box.yMin) / h) + 1, 0, ny - 1);
        QMap<int, int> next; // набор без этой фигуры -> набор с ней
        for (int j = j0; j <= j1; ++j) {
            for (int i = i0; i <= i1; ++i) {
                int &v = med[at(i, j)];
                if (cell[at(i, j)] != 2 || !shapeCovers(s, QPointF(cx(i), cy(j))))
                    continue;
                auto it = next.constFind(v);
                if (it == next.constEnd()) {
                    QVector<int> set = sets.at(v);
                    set << m;
                    if (!index.contains(set)) {
                        index.insert(set, int(sets.size()));
                        sets << set;
                    }
                    it = next.insert(v, index.value(set));
                }
                v = *it;
            }
        }
    }
    QVector<CellMedium> value;
    for (const QVector<int> &set : sets) {
        CellMedium c;
        for (int m : set) {
            const Shape &s = *media.at(m);
            const Plasma &pl = s.plasma;
            const auto put = [&c](double *sum, double v, const QString &formula, const QString &file, char tag) {
                if (formula.trimmed().isEmpty() && file.trimmed().isEmpty())
                    *sum += v;
                else
                    c.text += QLatin1Char(tag) + formula.trimmed() + QLatin1Char('|') + file.trimmed() + QLatin1Char(';');
            };
            if (pl.any()) {
                if (pl.hasN) put(&c.n, pl.n, pl.nFormula, pl.nFile, 'N');
                if (pl.hasB) put(&c.b, pl.b, pl.bFormula, pl.bFile, 'B');
                if (pl.hasY) put(&c.y, pl.y, pl.yFormula, pl.yFile, 'Y');
                if (pl.hasS) put(&c.s, pl.s, pl.sFormula, QString(), 'S');
                if (pl.collides()) c.s += pl.nu;
            } else if (s.hasEpsProfile()) {
                c.text += QStringLiteral("E%1|%2;").arg(s.epsProfile.formula).arg(s.epsProfile.fromFile ? s.id : 0);
            } else {
                c.add += s.eps - 1.0;
                c.s += s.tanD;
                for (const QPointF &q : s.epsTable)
                    c.text += QStringLiteral("T%1:%2;").arg(q.x()).arg(q.y());
            }
        }
        value << c;
    }
    QVector<int> cls(value.size());
    for (int a = 0; a < value.size(); ++a) {
        cls[a] = a;
        for (int b = 0; b < a; ++b) {
            if (value.at(a) == value.at(b)) {
                cls[a] = b;
                break;
            }
        }
    }

    QMap<int, QPointF> bad; // фигура -> место
    const auto blame = [&](const QPoint &a, const QPoint &b) {
        const QVector<int> sa = sets.at(med[at(a.x(), a.y())]), sb = sets.at(med[at(b.x(), b.y())]);
        for (int m = 0; m < media.size(); ++m) {
            if (sa.contains(m) != sb.contains(m) && !bad.contains(media.at(m)->id))
                bad.insert(media.at(m)->id, QPointF((cx(a.x()) + cx(b.x())) / 2.0, (cy(a.y()) + cy(b.y())) / 2.0));
        }
    };
    // Прямые куски границ: оба конца куска должны упираться в стенку или край области.
    const auto scan = [&](bool vertical) {
        const int nA = vertical ? nx : ny, nB = vertical ? ny : nx;
        const auto cellOf = [&](int a, int b) { return vertical ? QPoint(a, b) : QPoint(b, a); };
        for (int a = 0; a + 1 < nA; ++a) {
            bool in = false, startsAtWall = true; // край области — тоже конец
            for (int b = 0; b <= nB; ++b) {
                bool open = false, edge = false;
                if (b < nB) {
                    const QPoint u = cellOf(a, b), v = cellOf(a + 1, b);
                    open = cell[at(u.x(), u.y())] == 2 && cell[at(v.x(), v.y())] == 2;
                    edge = open && cls.at(med[at(u.x(), u.y())]) != cls.at(med[at(v.x(), v.y())]);
                }
                if (edge && !in && !startsAtWall)
                    blame(cellOf(a, b), cellOf(a + 1, b));
                if (in && !edge && open)
                    blame(cellOf(a, b - 1), cellOf(a + 1, b - 1));
                in = edge;
                startsAtWall = !open;
            }
        }
    };
    scan(true);
    scan(false);
    // Поперёк входа среда одна: пластина вдоль всего канала границ с концами не даёт.
    for (const Line &l : lines) {
        for (int k = 1; k < l.cells.size(); ++k) {
            const QPoint &a = l.cells.at(k - 1), &b = l.cells.at(k);
            if (cls.at(med[at(a.x(), a.y())]) != cls.at(med[at(b.x(), b.y())]))
                blame(a, b);
        }
    }

    // Формула, меняющаяся поперёк волны, — та же граница, только размытая.
    bool allX = true, allY = true;
    for (const Port &q : p.ports)
        (portAlongY(q.side) ? allY : allX) = false;
    QVector<int> profile;
    if (allX || allY) {
        for (const Shape *s : media) {
            const RectMm r = boundsOf(*s);
            const Plasma &pl = s->plasma;
            const QPointF o = plasmaOrigin(*s);
            const bool varies = pl.any()
                ? (pl.hasN && formulaVaries(pl.nFormula, o, r, allY)) || (pl.hasN && pl.hasB && formulaVaries(pl.bFormula, o, r, allY))
                      || (pl.hasS && formulaVaries(pl.sFormula, o, r, allY))
                : s->hasEpsProfile() && !s->epsProfile.fromFile && formulaVaries(s->epsProfile.formula, s->epsOrigin(), r, allY);
            if (varies && !bad.contains(s->id))
                profile << s->id;
        }
    }

    const auto mm = [](double v) { return QString::number(std::round(v * 1000.0) / 1000.0, 'g', 6); };
    for (const Shape *s : media) {
        if (seen->contains(s->id))
            continue;
        if (bad.contains(s->id)) {
            const QPointF q = bad.value(s->id);
            *w << tpl::tr("среда «%1» занимает не всё сечение от стенки до стенки (у точки x = %2, y = %3 мм). Ядро X верно "
                          "считает только слои поперёк волны на всю высоту канала; здесь S-матрица и поле могут быть "
                          "неверными. Проверьте размеры фигуры",
                          "medium '%1' does not fill the whole section from wall to wall (near x = %2, y = %3 mm). The X kernel "
                          "is correct only for layers across the wave over the full height of the channel; here the S-matrix "
                          "and the field may be wrong. Check the dimensions of the shape")
                      .arg(titleOf(*s), mm(q.x()), mm(q.y()));
            seen->insert(s->id);
        } else if (profile.contains(s->id)) {
            *w << tpl::tr("«%1»: формула среды меняется поперёк волны. Ядро X верно считает среду, которая меняется только "
                          "вдоль волны; здесь S-матрица может быть неверной",
                          "'%1': the medium formula varies across the wave. The X kernel is correct for a medium that varies "
                          "only along the wave; here the S-matrix may be wrong")
                      .arg(titleOf(*s));
            seen->insert(s->id);
        }
    }
}
///@}

} // namespace

void checkPlacement(const Project &p, Diagnostics *d)
{
    for (const Sensor &s : p.sensors) {
        for (const SensorIssue &i : sensorIssues(p, s))
            (i.error ? d->errors : d->warnings) << tpl::tr("датчик «%1»: %2", "sensor '%1': %2").arg(s.name, i.text);
    }

    QStringList &e = d->errors;
    QStringList &w = d->warnings;
    if (p.delta <= 0.0 || p.box.width() <= 0.0 || p.box.height() <= 0.0)
        return;
    const double half = p.delta / 2.0;
    const auto nice = [](double v) { return QString::number(v, 'g', 6); };

    // --- фигуры за границей области (Б-16) ---
    //
    // С 26.10.2026 ядро не прижимает вылезшие точки к краю, а отбрасывает часть блока,
    // лежащую дальше полушага за границей. Целиком вне области — отдельное замечание
    // в validate(); здесь — только частично.
    for (const Shape &s : p.shapes) {
        const RectMm r = boundsOf(s);
        const bool outside = r.xHi < p.box.xMin || r.xLo > p.box.xMax || r.yHi < p.box.yMin
                             || r.yLo > p.box.yMax;
        if (outside || p.sweep.rotates(s.id))
            continue;
        if (r.xLo < p.box.xMin - half || r.xHi > p.box.xMax + half || r.yLo < p.box.yMin - half
            || r.yHi > p.box.yMax + half) {
            w << tpl::tr("часть «%1» выходит за счётную область — ядро отбросит её: "
                         "точки дальше полушага за границей в расчёт не попадают",
                         "part of '%1' lies outside the computational domain - the kernel will "
                         "discard it: points more than half a step beyond the boundary do not "
                         "enter the computation")
                     .arg(titleOf(s));
        }
    }

    // --- толщина магнитной стенки и поглотителя у круга и контура (Б-26, Б-4) ---
    //
    // У прямоугольника это проверяет validate(). Стенка обязана иметь толщину в ячейку
    // (2x2 узла): тип узла ядро выводит из числа и расположения соседей.
    for (const Shape &s : p.shapes) {
        if (!s.isContour()
            || (s.material != Material::Magnetic && s.material != Material::Absorber))
            continue;
        const RectMm r = boundsOf(s);
        bool thin = false;
        if (s.kind == ShapeKind::Circle)
            thin = 2.0 * s.rMax <= 2.0 * p.delta;
        else if (s.kind == ShapeKind::Polygon)
            thin = (r.xHi - r.xLo) <= 2.0 * p.delta && (r.yHi - r.yLo) <= 2.0 * p.delta;
        if (thin) {
            w << tpl::tr("«%1» меньше ячейки сетки: у магнитной стенки и поглотителя "
                         "размер должен быть больше 2*DELTA (%2 мм), иначе ядро не "
                         "соберёт из узлов сплошную стенку",
                         "'%1' is smaller than a grid cell: a magnetic wall or absorber must be "
                         "larger than 2*DELTA (%2 mm), otherwise the kernel cannot assemble a "
                         "continuous wall from the nodes")
                     .arg(titleOf(s), nice(2.0 * p.delta));
        }
    }

    // --- заполнение канала по высоте (AN-5) ---
    if (p.kernel == Kernel::X) {
        QSet<int> seen;
        if (p.variants.isEmpty()) {
            checkFilling(p, [](const Shape &) { return true; }, &seen, &w);
        } else {
            for (const Variant &v : p.variants)
                checkFilling(p, [&v](const Shape &s) { return v.isEnabled(s.id); }, &seen, &w);
        }
    }

    // --- плазма ---
    if (p.kernel == Kernel::X) {
        // Краевой слой плазмы. В узлах на границе блока ядро ополовинивает N (в углу
        // делит на четыре), а B там — полное у широкого блока и половинное у
        // совпадающего. У такого слоя своя верхнегибридная частота, и если она в полосе
        // расчёта, тонкий слой резонирует: в образце «Подмагниченная плазма» (fp = 3,
        // fce = 1.5 ГГц, широкий B) это 2.598 ГГц, и на 2.6 ГГц прогон дал
        // |S11|^2 + |S21|^2 = 1.13 — энергию из ниоткуда.
        double fLo = 0.0, fHi = 0.0;
        for (double f : p.freqs) {
            fLo = fLo > 0.0 ? std::min(fLo, f) : f;
            fHi = std::max(fHi, f);
        }
        const auto inBand = [&](double f) {
            return fHi > 0.0 && f >= fLo * 0.98 && f <= fHi * 1.02;
        };
        /// Частоты краевого слоя для N и B числами: {широкий B, ровный B}; {0, 0} — не число.
        const auto edgeFreqs = [](const Plasma &pl) {
            if (!pl.hasN || !pl.hasB || !pl.nFormula.trimmed().isEmpty()
                || !pl.bFormula.trimmed().isEmpty() || pl.hasFile() || pl.n <= 0.0)
                return std::pair<double, double>(0.0, 0.0);
            const double fp2 = std::pow(plasmaFreqGHz(pl.n), 2);
            const double fce2 = std::pow(cyclotronFreqGHz(pl.b), 2);
            return std::pair<double, double>(std::sqrt(fp2 / 2.0 + fce2),
                                             std::sqrt(fp2 / 2.0 + fce2 / 4.0));
        };

        for (const Shape &s : p.shapes) {
            if (!s.plasma.hasB || !s.plasma.bFile.trimmed().isEmpty())
                continue;
            // Граница блока B, проходящая по плазме, даёт там B/2 (Б-21). Свою плазму
            // эмиттер обходит сам, расширяя блок; сюда попадает то, что расширить не
            // вышло (упёрлось в чужую плазму или в особенность формулы), и чужая
            // плазма, которую режет отдельно нарисованный блок B.
            const RectMm b = plasmaBRect(p, s);
            for (const Shape &o : p.shapes) {
                if (!hasConcentration(o))
                    continue;
                const RectMm n = boundsOf(o);
                if (!overlaps(b, n))
                    continue;
                const auto cuts = [&](double x, bool vertical) {
                    if (!boxInterior(p.box, x, vertical))
                        return false;
                    return vertical ? (x >= n.xLo - half && x <= n.xHi + half)
                                    : (x >= n.yLo - half && x <= n.yHi + half);
                };
                if (cuts(b.xLo, true) || cuts(b.xHi, true) || cuts(b.yLo, false)
                    || cuts(b.yHi, false)) {
                    // Своя плазма с B ровно по ней и широким вариантом хуже: так и говорим,
                    // а не советуем то, что испортит расчёт.
                    const auto [fWide, fExact] = edgeFreqs(s.plasma);
                    if (o.id == s.id && s.plasma.bExact && fWide > 0.0 && inBand(fWide)
                        && !inBand(fExact)) {
                        w << tpl::tr("блок B у «%1» задан ровно по плазме: на её краю ядро "
                                     "ополовинивает и N, и B. Здесь это оправдано — при B "
                                     "шире плазмы краевой слой резонировал бы на %2 ГГц, "
                                     "внутри полосы расчёта, а так он на %3 ГГц, вне её",
                                     "the B block of '%1' is set exactly over the plasma: at its "
                                     "edge the kernel halves both N and B. Here this is justified "
                                     "- with B wider than the plasma the edge layer would "
                                     "resonate at %2 GHz, inside the computation band, whereas "
                                     "now it is at %3 GHz, outside it")
                                 .arg(titleOf(s), nice(fWide), nice(fExact));
                        break;
                    }
                    w << tpl::tr("граница подмагничивания B у «%1» совпадает с границей "
                                 "плазмы «%2» или проходит по ней. На границе блока ядро "
                                 "ополовинивает B, и на краю плазмы получится ложный "
                                 "резонансный слой. Задайте B шире плазмы — вне плазмы "
                                 "оно ни на что не влияет",
                                 "the boundary of the magnetization B of '%1' coincides with the "
                                 "boundary of plasma '%2' or runs along it. At a block boundary "
                                 "the kernel halves B, and a false resonant layer appears at the "
                                 "plasma edge. Make B wider than the plasma - outside the plasma "
                                 "it has no effect")
                             .arg(titleOf(s), titleOf(o));
                    break;
                }
            }
        }

        // Ядро такое задание считает, поэтому — предупреждение с числами и тем, что поможет.
        for (const Shape &s : p.shapes) {
            const auto [fWide, fExact] = edgeFreqs(s.plasma);
            if (fWide <= 0.0)
                continue;
            bool wide = false;
            plasmaBRect(p, s, &wide);
            const double fEdge = wide ? fWide : fExact;
            const double fOther = wide ? fExact : fWide;
            if (!inBand(fEdge))
                continue;
            QString cure = wide ? tpl::tr("отметьте «B ровно по плазме»",
                                          "check \"B exactly over the plasma\"")
                                : tpl::tr("снимите «B ровно по плазме»",
                                          "uncheck \"B exactly over the plasma\"");
            cure = inBand(fOther)
                       ? tpl::tr("сдвиньте полосу или сгладьте край плазмы профилем N",
                                 "shift the band or smooth the plasma edge with an N profile")
                       : tpl::tr("%1 — краевой слой уйдёт на %2 ГГц, вне полосы",
                                 "%1 - the edge layer will move to %2 GHz, outside the band")
                             .arg(cure, nice(fOther));
            w << tpl::tr("у «%1» краевые узлы плазмы (на границе блока ядро "
                         "ополовинивает N) с %2 B резонируют на %3 ГГц — это внутри "
                         "полосы расчёта %4...%5 ГГц. На частотах около резонанса счёт "
                         "может дать |S| > 1. Что поможет: %6",
                         "the edge plasma nodes of '%1' (at a block boundary the kernel halves N) "
                         "resonate with %2 B at %3 GHz - this is inside the computation band "
                         "%4...%5 GHz. At frequencies near the resonance the computation may give "
                         "|S| > 1. What helps: %6")
                     .arg(titleOf(s),
                          wide ? tpl::tr("полным", "full") : tpl::tr("половинным", "half"),
                          nice(fEdge), nice(fLo), nice(fHi), cure);
        }

        // Б-6: в узле либо положительная eps, либо плазма. Совмещение верно только на
        // FREQ, а при добавке больше плазменной части расчёт этих узлов расходится.
        // B в диэлектрике без плазмы ядро не использует. Ядро говорит то же самое при
        // счёте, но узнать это до прогона дешевле.
        for (const Shape &dsh : p.shapes) {
            if (!hasPositiveEpsAdd(dsh))
                continue;
            const QVector<QPointF> pts = areaPoints(dsh, p.delta);
            for (const Shape &o : p.shapes) {
                if (o.id == dsh.id || !o.plasma.any())
                    continue;
                bool withN = false, withB = false;
                for (const QPointF &pt : pts) {
                    if (!shapeCovers(o, pt))
                        continue;
                    if (hasConcentration(o))
                        withN = true;
                    else if (o.plasma.hasB)
                        withB = true;
                }
                if (withN) {
                    w << tpl::tr("плазма «%1» и диэлектрик «%2» (eps = %3) перекрываются. "
                                 "В одном узле ядро X держит либо положительную eps, "
                                 "либо плазму: добавка eps там верна только на частоте "
                                 "FREQ, а если она больше плазменной части, расчёт этих "
                                 "узлов расходится. Разнесите их по разным областям",
                                 "plasma '%1' and dielectric '%2' (eps = %3) overlap. In one node "
                                 "kernel X holds either a positive eps or plasma: the eps "
                                 "increment there is correct only at frequency FREQ, and if it "
                                 "exceeds the plasma part, the computation of these nodes "
                                 "diverges. Separate them into different regions")
                             .arg(titleOf(o), titleOf(dsh), nice(dsh.eps));
                } else if (withB) {
                    w << tpl::tr("подмагничивание «%1» заходит в диэлектрик «%2» без "
                                 "плазмы — в узлах с положительной eps ядро поле B не "
                                 "использует",
                                 "magnetization '%1' extends into dielectric '%2' without plasma "
                                 "- in nodes with positive eps the kernel does not use the B "
                                 "field")
                             .arg(titleOf(o), titleOf(dsh));
                }
            }
        }

        // Подмагниченная плазма у MAGNETIC и любая плазма в поглотителе (диссертация
        // К. Н. Климова 2007). Узел X-схемы — это H_z, схема дуальна физической (3.29),
        // поэтому MAGNETIC в X-ядре физически металл для волн E, и для плазмы в поле B
        // на нём нужно особое граничное условие (3.33), которого в ядре нет. Поглощающий
        // узел соответствует (7.53)-(7.55) только без шлейфов плазмы.
        // Б-8.2 (29.10.2026): если все входы — плоская волна, условие (3.33) не нужно
        // (поле вдоль стенки однородно), и замечание о стенке не пишем.
        bool planeWaveOnly = !p.ports.isEmpty();
        for (const Port &q : p.ports)
            planeWaveOnly &= (q.mode == PortMode::Plane);
        for (const Shape &pl : p.shapes) {
            if (!hasConcentration(pl))
                continue;
            bool magnetized = pl.plasma.hasB;
            for (const Shape &o : p.shapes) {
                if (o.id != pl.id && o.plasma.hasB && overlaps(boundsOf(o), boundsOf(pl)))
                    magnetized = true;
            }
            for (const Shape &wall : p.shapes) {
                if (wall.id == pl.id || !wall.isContour())
                    continue;
                if (magnetized && !planeWaveOnly) {
                    bool touch = false;
                    for (const QPointF &pt : outlinePoints(wall, Material::Magnetic, half))
                        touch |= shapeCovers(pl, pt, p.delta);
                    if (touch) {
                        // С ядер 29.10.2026 узлы стенки в подмагниченной плазме считаются по
                        // (7.55) с шлейфами y6, y7 (Б-8.2): плоская волна вдоль стенки — точно.
                        // Особого условия (3.33) для поля, меняющегося поперёк стенки, в ядре
                        // по-прежнему нет — предупреждение остаётся, мягче.
                        w << tpl::tr("подмагниченная плазма «%1» касается магнитной стенки "
                                     "«%2». В X-ядре MAGNETIC для волн E — это металл; для "
                                     "плазмы в поле B на нём нужно особое граничное условие "
                                     "(3.33 диссертации), которого в ядре нет: плоская волна "
                                     "вдоль стенки считается верно, а поле, меняющееся поперёк "
                                     "стенки, — неточно. Если это не плоская волна, отодвиньте "
                                     "плазму хотя бы на шаг сетки",
                                     "magnetized plasma '%1' touches magnetic wall '%2'. In the X "
                                     "kernel MAGNETIC is metal for E waves; plasma in a B field "
                                     "needs a special boundary condition there (3.33 of the "
                                     "dissertation) that the kernel lacks: a plane wave along the "
                                     "wall is computed correctly, a field varying across the wall is "
                                     "not. Unless it is a plane wave, move the plasma at least one "
                                     "grid step away")
                                 .arg(titleOf(pl), titleOf(wall));
                    }
                }
                // Р-1, Б-8.2 (ответы автора 29.10.2026): с ядер 29.10 нагрузка поглотителя
                // считается по среде каждого его узла — диэлектрик, плазма, подмагниченная
                // плазма ((7.54), (7.55)). Не согласовать её ядро может только там, где волна
                // вообще не распространяется: плотная плазма, eps < 0 на частоте FREQ. Там
                // узел остаётся с вакуумной нагрузкой (ядро пишет WARNING) — об этом и говорим.
                // N формулой или из файла здесь не оцениваем — молчим (ядро скажет само).
                bool inAbsorber = false;
                for (const QPointF &pt : outlinePoints(wall, Material::Absorber, half))
                    inAbsorber |= shapeCovers(pl, pt, half);
                if (inAbsorber && pl.plasma.hasN && pl.plasma.n > 0.0 && pl.plasma.nFile.trimmed().isEmpty()
                    && pl.plasma.nFormula.trimmed().isEmpty() && !p.freqs.isEmpty()) {
                    double fMin = p.freqs.first();
                    for (double f : p.freqs)
                        fMin = std::min(fMin, f);
                    const double epsPl = 1.0 - std::pow(plasmaFreqGHz(pl.plasma.n) / fMin, 2);
                    if (epsPl < 0.0) {
                        w << tpl::tr("поглотитель «%2» стоит в плотной плазме «%1» (eps = %3 "
                                     "на %4 ГГц): волна в ней не распространяется, и согласовать "
                                     "поглотитель нечем — ядро оставит в этих узлах нагрузку "
                                     "вакуума, и там он не поглощает. Вынесите поглотитель из "
                                     "плотной плазмы",
                                     "absorber '%2' lies in the dense plasma '%1' (eps = %3 at %4 "
                                     "GHz): no wave propagates there, so the absorber cannot be "
                                     "matched - the kernel keeps the vacuum load in these nodes and "
                                     "they do not absorb. Move the absorber out of the dense plasma")
                                 .arg(titleOf(pl), titleOf(wall), nice(epsPl), nice(fMin));
                    }
                }
            }
        }

        // Добавку eps, отличающуюся от 4 меньше чем на 0.004, ядро X сдвигает до 3.996
        // или 4.004 — так задумано, без этого алгоритм расходится (tpl-guide 5.1).
        for (const Shape &s : p.shapes) {
            if (s.plasma.any() || s.material != Material::Dielectric || s.hasEpsProfile())
                continue;
            const double add = s.eps - 1.0;
            if (std::fabs(add - 4.0) < 0.004 && std::fabs(add - 4.0) > 0.0) {
                w << tpl::tr("«%1»: добавку eps-1 = %2 ядро X сдвинет до %3 — около 4 "
                             "алгоритм иначе расходится",
                             "'%1': kernel X will shift the eps-1 increment = %2 to %3 - near 4 "
                             "the algorithm otherwise diverges")
                         .arg(titleOf(s), nice(add), add < 4.0 ? QStringLiteral("3.996")
                                                               : QStringLiteral("4.004"));
            } else if (add == 4.0) {
                w << tpl::tr("«%1»: eps = 5 (добавка 4) ядро X считает как добавку 3.996 "
                             "или 4.004 — ровно 4 алгоритм не держит",
                             "'%1': kernel X treats eps = 5 (increment 4) as increment 3.996 or "
                             "4.004 - the algorithm cannot handle exactly 4")
                         .arg(titleOf(s));
            }
        }
    }

    // --- окна съёма ---
    const double settle = steadyStateTime(p);
    const bool anyWide = hasFileSignal(p);

    // Б-22: в одночастотном режиме окно SMATRIX — с установившегося режима.
    if (p.output.sMatrix && !anyWide && settle > 0.0 && p.output.sMatrixTMin < settle) {
        w << tpl::tr("окно S-матрицы начинается на %1 нс, а поле в области "
                     "устанавливается не раньше %2 нс (волна проходит область по диагонали): "
                     "в окно попадёт переходный процесс. Начните окно позже",
                     "the S-matrix window starts at %1 ns, but the field in the domain settles no "
                     "earlier than %2 ns (the wave crosses the domain along the diagonal): the "
                     "transient will fall into the window. Start the window later")
                 .arg(nice(p.output.sMatrixTMin), nice(settle));
    }

    if (p.output.directionalPattern) {
        const double t0 = p.output.patternTMin, t1 = p.output.patternTMax;
        // Б-13: ядро округляет окно ДН вверх до целого числа периодов,
        // (int)((Tmax-Tmin)*f + 0.9999). Окно, кончающееся не раньше TIME, ядро не
        // закрывает — файлов ДН нет, код 2. Ошибка: такой расчёт ничего не даст.
        for (double f : p.freqs) {
            if (f <= 0.0 || t1 <= t0)
                continue;
            const int periods = int((t1 - t0) * f + 0.9999);
            const double end = t0 + periods / f;
            if (end >= p.timeMax - 1e-9) {
                const double safe = patternWindowSafeEnd(p, t0, t1);
                e << tpl::tr("окно диаграммы направленности %1...%2 нс ядро дотягивает до "
                             "целого числа периодов частоты %3 ГГц — до %4 нс, а счёт "
                             "кончается на %5 нс. Такое окно не закроется, и файлов ДН "
                             "не будет. Кончите окно на %6 нс или раньше, либо "
                             "увеличьте время счёта",
                             "the kernel extends the radiation pattern window %1...%2 ns to a "
                             "whole number of periods of frequency %3 GHz - up to %4 ns, but the "
                             "run ends at %5 ns. Such a window will not close, and there will be "
                             "no radiation pattern files. End the window at %6 ns or earlier, or "
                             "increase the run time")
                         .arg(nice(t0), nice(t1), nice(f), nice(end), nice(p.timeMax),
                              nice(safe));
                break;
            }
        }
        if (settle > 0.0 && t0 < settle) {
            w << tpl::tr("окно диаграммы направленности начинается на %1 нс, а поле "
                         "устанавливается не раньше %2 нс: в накопление попадёт "
                         "переходный процесс. ДН снимают в установившемся режиме — "
                         "начните окно позже",
                         "the radiation pattern window starts at %1 ns, but the field settles no "
                         "earlier than %2 ns: the transient will enter the accumulation. The "
                         "radiation pattern is taken in the steady state - start the window later")
                     .arg(nice(t0), nice(settle));
        }

        // Б-14: контур ДН стоит ровно в 10 шагах от края области, и снаружи него должно
        // быть свободное пространство. Поглотитель — снаружи контура (тоньше отступа),
        // плазма — внутри, вход контур не пересекает.
        const double mg = patternContourMargin(p);
        const Box pc = patternContour(p);
        const RectMm c{pc.xMin, pc.xMax, pc.yMin, pc.yMax};
        if (c.xHi > c.xLo && c.yHi > c.yLo) {
            const auto inside = [&](const QPointF &pt) {
                return pt.x() > c.xLo + half && pt.x() < c.xHi - half && pt.y() > c.yLo + half
                       && pt.y() < c.yHi - half;
            };
            const auto outside = [&](const QPointF &pt) {
                return pt.x() < c.xLo - half || pt.x() > c.xHi + half || pt.y() < c.yLo - half
                       || pt.y() > c.yHi + half;
            };
            for (const Shape &s : p.shapes) {
                if (s.isContour() && s.material == Material::Absorber) {
                    bool in = false, out = false;
                    for (const QPointF &pt : outlinePoints(s, s.material, half)) {
                        in |= inside(pt);
                        out |= outside(pt);
                    }
                    if (in && out) {
                        w << tpl::tr("поглотитель «%1» пересекает контур диаграммы "
                                     "направленности (%2 мм = 10 шагов сетки от края "
                                     "области). Снаружи контура должно быть свободное "
                                     "пространство: поглотитель делают тоньше отступа",
                                     "absorber '%1' crosses the radiation pattern contour (%2 mm "
                                     "= 10 grid steps from the domain edge). Outside the contour "
                                     "there must be free space: make the absorber thinner than "
                                     "the margin")
                                 .arg(titleOf(s), nice(mg));
                    }
                }
                if (hasConcentration(s)) {
                    const RectMm r = boundsOf(s);
                    if (r.xLo < c.xLo || r.xHi > c.xHi || r.yLo < c.yLo || r.yHi > c.yHi) {
                        w << tpl::tr("плазма «%1» ближе %2 мм (10 шагов сетки) к краю "
                                     "области — заходит за контур диаграммы "
                                     "направленности, и ДН посчитается неверно. "
                                     "Отодвиньте плазму от края или увеличьте область",
                                     "plasma '%1' is closer than %2 mm (10 grid steps) to the "
                                     "domain edge - it extends beyond the radiation pattern "
                                     "contour, and the pattern will be computed incorrectly. Move "
                                     "the plasma away from the edge or enlarge the domain")
                                 .arg(titleOf(s), nice(mg));
                    }
                }
            }
            for (const Port &q : p.ports) {
                const double plane = portPlane(q, p.box);
                const bool alongY = portAlongY(q.side);
                bool in = false, out = false;
                for (int i = 0; i <= 40; ++i) {
                    const double t = q.from + (q.to - q.from) * i / 40.0;
                    const QPointF pt = alongY ? QPointF(plane, t) : QPointF(t, plane);
                    in |= inside(pt);
                    out |= outside(pt);
                }
                // Вход, лежащий вдоль самой линии контура, режет его по всей апертуре.
                const bool along = alongY ? (std::fabs(plane - c.xLo) <= half
                                             || std::fabs(plane - c.xHi) <= half)
                                          : (std::fabs(plane - c.yLo) <= half
                                             || std::fabs(plane - c.yHi) <= half);
                const double aLo = alongY ? c.yLo : c.xLo, aHi = alongY ? c.yHi : c.xHi;
                const bool onLine = along && q.to > aLo && q.from < aHi;
                if ((in && out) || onLine) {
                    w << tpl::tr("вход «%1» пересекает контур диаграммы направленности "
                                 "(%2 мм от края области): поле входа попадёт в ДН как "
                                 "излучение. Поставьте вход целиком внутри контура или "
                                 "целиком снаружи",
                                 "port '%1' crosses the radiation pattern contour (%2 mm from the "
                                 "domain edge): the port field will enter the pattern as "
                                 "radiation. Place the port entirely inside the contour or "
                                 "entirely outside")
                             .arg(q.name, nice(mg));
                }
            }
        }
    }

    // --- магнитная стенка на апертуре входа плоской волны (Б-1, ответ автора 29.10.2026) ---
    //
    // Вход плоской волны согласован (|S11| пустого канала около 1e-7 в H и X), когда
    // стенки MAGNETIC стоят по образцу TEST025: верхняя от a/2 до a/2+DELTA, нижняя от
    // -a/2-2*DELTA до -a/2-DELTA. Стенка, заходящая внутрь апертуры у плоскости входа,
    // закрывает часть входа и рассогласует его.
    for (const Port &q : p.ports) {
        if (q.mode != PortMode::Plane)
            continue;
        const double plane = portPlane(q, p.box);
        const bool alongY = portAlongY(q.side);
        const double lo = std::min(q.from, q.to), hi = std::max(q.from, q.to);
        for (const Shape &wall : p.shapes) {
            bool on = false;
            for (const QPointF &pt : outlinePoints(wall, Material::Magnetic, half)) {
                const double across = alongY ? pt.x() : pt.y();
                const double t = alongY ? pt.y() : pt.x();
                on |= std::fabs(across - plane) <= p.delta && t > lo + half && t < hi - half;
            }
            if (on) {
                w << tpl::tr("магнитная стенка «%2» заходит на апертуру входа плоской волны "
                             "«%1» (%3...%4 мм) и закрывает часть входа. Стенки канала ставят "
                             "у краёв апертуры, не заходя на неё (пример TEST025: верхняя от "
                             "a/2 до a/2+DELTA, нижняя от -a/2-2*DELTA до -a/2-DELTA) — тогда "
                             "вход согласован",
                             "magnetic wall '%2' extends onto the aperture of plane-wave port "
                             "'%1' (%3...%4 mm) and covers part of the port. Channel walls go at "
                             "the aperture edges without entering it (example TEST025: upper from "
                             "a/2 to a/2+DELTA, lower from -a/2-2*DELTA to -a/2-DELTA) - then the "
                             "port is matched")
                         .arg(q.name, titleOf(wall), nice(lo), nice(hi));
            }
        }
    }

    // --- плоские волны на входах разной ширины: нормировка ядра (29.12.2026) ---
    {
        const auto steps = [&p](const Port &q) { return std::max(1.0, std::round(std::fabs(q.to - q.from) / p.delta)); };
        const Port *a = nullptr, *b = nullptr;
        for (const Port &q : p.ports) {
            if (q.mode != PortMode::Plane)
                continue;
            if (!a || steps(q) < steps(*a))
                a = &q;
            if (!b || steps(q) > steps(*b))
                b = &q;
        }
        const double error = a ? std::sqrt((1.0 + 1.0 / steps(*a)) / (1.0 + 1.0 / steps(*b))) - 1.0 : 0.0;
        if (error > 0.01) {
            w << tpl::tr("входы плоской волны «%1» и «%2» разной ширины (%3 и %4 шагов сетки): |S| между ними ядро даёт с ошибкой до "
                         "%5 %, |S11| верен. Чем больше шагов на узком входе, тем ошибка меньше",
                         "plane-wave ports '%1' and '%2' have different widths (%3 and %4 grid steps): the kernel gives |S| between them "
                         "with an error of up to %5 %, |S11| is correct. More steps on the narrow port make the error smaller")
                     .arg(a->name, b->name, nice(steps(*a)), nice(steps(*b)), QString::number(error * 100, 'f', 1));
        }
    }

    // --- стенка канала не на своём месте (29.12.2026, шаблоны библиотеки теряли до 15 % энергии) ---
    for (const Port &q : p.ports) {
        if (q.mode != PortMode::Plane)
            continue;
        const double plane = portPlane(q, p.box);
        const bool alongY = portAlongY(q.side);
        const double lo = std::min(q.from, q.to), hi = std::max(q.from, q.to);
        for (const Shape &wall : p.shapes) {
            if (!wall.isContour() || wall.kind == ShapeKind::Circle || wall.isMoving())
                continue;
            const bool block = wall.kind == ShapeKind::Rectangle;
            double at = 0.0, want = 0.0, gap = 3.01 * p.delta;
            bool found = false;
            for (const Segment &g : outline(wall)) {
                if (g.material != Material::Magnetic)
                    continue;
                const double t0 = alongY ? g.a.y() : g.a.x(), t1 = alongY ? g.b.y() : g.b.x();
                const double a0 = alongY ? g.a.x() : g.a.y(), a1 = alongY ? g.b.x() : g.b.y();
                if (std::fabs(t0 - t1) > half / 10 || plane < std::min(a0, a1) - 2.01 * p.delta || plane > std::max(a0, a1) + 2.01 * p.delta)
                    continue;
                for (const bool low : {true, false}) {
                    // Грань прямоугольника, обращённая к каналу: у нижней стенки — верхняя, у верхней — нижняя.
                    const RectMm r = boundsOf(wall);
                    if (block && std::fabs(t0 - (low ? (alongY ? r.yHi : r.xHi) : (alongY ? r.yLo : r.xLo))) > half / 10)
                        continue;
                    const double should = !low ? hi : (block && !alongY ? lo : lo - p.delta);
                    const double off = std::fabs(t0 - should);
                    if ((low ? t0 < lo + half : t0 > hi - half) && off < gap) {
                        gap = off;
                        at = t0;
                        want = should;
                        found = true;
                    }
                }
            }
            if (found && gap > 0.4 * p.delta) {
                w << tpl::tr("магнитная стенка «%1» у входа «%2» стоит на %3 мм, а нужно на %4 мм. Лист стенки ядро кладёт на "
                             "полшага дальше её координаты, и сейчас ширина канала не равна ширине входа: пустой канал сам отражает "
                             "часть волны, энергия не сходится",
                             "magnetic wall '%1' at port '%2' stands at %3 mm, it must be at %4 mm. The kernel places the wall sheet half "
                             "a step beyond its coordinate, so now the channel width differs from the port width: an empty channel "
                             "reflects part of the wave and the energy balance fails")
                         .arg(titleOf(wall), q.name, nice(at), nice(want));
            } else if (found && !block && !alongY && plane < (p.box.yMin + p.box.yMax) / 2) {
                w << tpl::tr("стенка «%1» у входа «%2» — ломаная, и она начинается у нижнего края области. Конец такой "
                             "ломаной ядро считает неверно: вход отражает. Нарисуйте стенку у входа прямоугольником",
                             "wall '%1' at port '%2' is a polyline that starts at the lower edge of the domain. The kernel computes "
                             "such an end wrongly: the port reflects. Draw the wall at the port as a rectangle")
                         .arg(titleOf(wall), q.name);
            }
        }
    }

    // --- стенка перекрывает вход (наблюдение #26, «Фрегат», 17.12.2026) ---
    //
    // Вход должен быть свободен: металл и магнитная стенка не подходят к апертуре ближе
    // двух шагов ни с одной стороны, с учётом округления наклонных стенок до узлов. В
    // задании «Фрегата» конец входа лежал на кромке корпуса, а в одном и двух шагах от
    // него проходили пластины, — поле росло до 1e16; сдвиг корпуса или входа на шаг
    // давал устойчивый счёт. Стенки канала у концов апертуры (поперёк входа, как у
    // волновода) — норма: их узлы лежат на краю апертуры, а не внутри неё.
    // Магнитную стенку у входа плоской волны уже разобрало правило выше.
    for (const Port &q : p.ports) {
        const double plane = portPlane(q, p.box);
        const bool alongY = portAlongY(q.side);
        const double lo = std::min(q.from, q.to), hi = std::max(q.from, q.to);
        if (!(hi - lo > p.delta))
            continue;
        for (const Shape &wall : p.shapes) {
            if (!wall.isContour()
                || (wall.material != Material::Metal && wall.material != Material::Magnetic))
                continue;
            if (q.mode == PortMode::Plane && wall.material == Material::Magnetic)
                continue;
            double nearest = std::numeric_limits<double>::infinity();
            for (const QPointF &pt : outlinePoints(wall, wall.material, half)) {
                const double across = std::fabs((alongY ? pt.x() : pt.y()) - plane);
                const double t = alongY ? pt.y() : pt.x();
                if (across <= 2.0 * p.delta + 1e-9 && t > lo + half && t < hi - half)
                    nearest = std::min(nearest, across);
            }
            // Сплошной металл, накрывающий апертуру целиком, контуром у входа не виден.
            for (int i = 1; i < 40 && !std::isfinite(nearest); ++i) {
                const double t = lo + (hi - lo) * i / 40.0;
                if (shapeCovers(wall, alongY ? QPointF(plane, t) : QPointF(t, plane), 0.0))
                    nearest = 0.0;
            }
            if (!std::isfinite(nearest))
                continue;
            const QString what = wall.material == Material::Metal
                                     ? tpl::tr("металл", "metal")
                                     : tpl::tr("магнитная стенка", "magnetic wall");
            w << tpl::tr("%2 «%3» подходит к входу «%1» внутри его апертуры (%4...%5 мм) на "
                         "%6 шага сетки: вход перекрыт. Так поле у входа может расти без "
                         "предела. Отодвиньте стенку или вход хотя бы на два шага — "
                         "свободны должны быть обе стороны входа и его концы",
                         "%2 '%3' comes within %6 grid steps of port '%1' inside its aperture "
                         "(%4...%5 mm): the port is blocked. The field at the port may then grow "
                         "without limit. Move the wall or the port by at least two steps - both "
                         "sides of the port and its ends must be free")
                     .arg(q.name, what, titleOf(wall), nice(lo), nice(hi),
                          nice(nearest / p.delta));
        }
    }

    // --- многочастотный режим: порты разной ширины (Б-22, ответ автора 29.10.2026) ---
    //
    // Поправка на рассогласование порта при сигнале из файла выведена для одинаковых
    // портов и симметричного устройства. Порты разной ширины (или разной моды) —
    // ответ приближённый; точный — свипом по частотам.
    bool wideband = false;
    for (const Port &q : p.ports)
        wideband |= portUsesSignalFile(p, q);
    if (wideband && p.ports.size() >= 2) {
        const Port &a = p.ports.first();
        const double wa = std::fabs(a.to - a.from);
        for (int i = 1; i < p.ports.size(); ++i) {
            const Port &b = p.ports.at(i);
            const double wb = std::fabs(b.to - b.from);
            if (std::fabs(wa - wb) > half || a.mode != b.mode) {
                w << tpl::tr("многочастотный расчёт: входы «%1» (%2 мм) и «%3» (%4 мм) "
                             "разные. Поправка порта в этом режиме верна для одинаковых входов "
                             "и симметричного устройства — здесь ответ приближённый; для "
                             "точного считайте свипом по частотам",
                             "wideband computation: ports '%1' (%2 mm) and '%3' (%4 mm) differ. "
                             "The port correction in this mode holds for identical ports and a "
                             "symmetric device - here the answer is approximate; for an exact "
                             "one use a frequency sweep")
                         .arg(a.name, nice(wa), b.name, nice(wb));
                break;
            }
        }
    }
}

} // namespace tpl

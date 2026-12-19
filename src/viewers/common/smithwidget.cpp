// Круговая диаграмма — описание в smithwidget.h.
/// @file smithwidget.cpp
/// @brief Рисование диаграммы Смита, маркеры, масштаб.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `smithwidget.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#include "smithwidget.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "theme.h"

using tmcsmith::Complex;

namespace {

/// Наибольшее увеличение: дальше шаг точек `.s` заведомо крупнее экрана.
constexpr double kMaxZoom = 50;
/// Расстояние до кривой или маркера, с которого щелчок засчитывается, точки экрана.
constexpr double kCatch = 12;

/// @brief Линии сетки для данного радиуса диаграммы: чем крупнее, тем гуще.
/// @param[in] radius  радиус единичной окружности, точки экрана
/// @return Значения r (и x обоих знаков), больше нуля.
std::vector<double> gridValues(double radius)
{
    std::vector<double> v = {0.2, 0.5, 1, 2, 5};
    if (radius > 220)
        v.insert(v.end(), {0.1, 0.3, 0.7, 1.5, 3, 10});
    if (radius > 900)
        v.insert(v.end(), {0.05, 0.15, 0.4, 0.6, 0.8, 0.9, 1.2, 1.7, 2.5, 4, 7, 20, 50});
    if (radius > 4000)
        for (int k = 1; k <= 30; ++k)
            v.push_back(0.1 * k);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end(), [](double a, double b) { return std::fabs(a - b) < 1e-9; }), v.end());
    return v;
}

/// @brief Проверяет, что у точки есть значение.
/// @param[in] g  коэффициент отражения
/// @return true — обе части конечны.
bool valid(Complex g)
{
    return std::isfinite(g.real()) && std::isfinite(g.imag());
}

/// @brief Находит точку кривой, ближайшую по частоте; точки без значения пропускаются.
/// @param[in] c     кривая
/// @param[in] freq  частота, ГГц
/// @return Номер точки; -1 — значений нет.
int nearestFrequency(const SmithCurve &c, double freq)
{
    int best = -1;
    for (size_t i = 0; i < std::min(c.freq.size(), c.gamma.size()); ++i)
        if (valid(c.gamma[i]) && (best < 0 || std::fabs(c.freq[i] - freq) < std::fabs(c.freq[size_t(best)] - freq)))
            best = int(i);
    return best;
}

} // namespace

SmithWidget::SmithWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
}

void SmithWidget::setCurves(const QList<SmithCurve> &curves)
{
    m_curves = curves;
    update();
}

void SmithWidget::setGrid(SmithGrid grid)
{
    m_grid = grid;
    update();
}

void SmithWidget::setVswr(double vswr)
{
    m_vswr = vswr;
    update();
}

void SmithWidget::addMarker(int curve, double freq)
{
    SmithMarker m{curve, freq};
    const SmithCurve *c = nullptr;
    const int i = pointOf(m, &c);
    if (i < 0)
        return;
    m.freq = c->freq[size_t(i)];
    m_markers << m;
    m_selected = int(m_markers.size()) - 1;
    update();
    emit markersChanged();
}

void SmithWidget::clearMarkers()
{
    m_markers.clear();
    m_selected = -1;
    m_dragMarker = false;
    update();
    emit markersChanged();
}

int SmithWidget::pointOf(const SmithMarker &marker, const SmithCurve **curve) const
{
    for (const SmithCurve &c : m_curves) {
        if (c.id != marker.curve)
            continue;
        if (curve)
            *curve = &c;
        return nearestFrequency(c, marker.freq);
    }
    return -1;
}

QFont SmithWidget::chartFont() const
{
    QFont f = font();
    f.setPixelSize(std::max(11, fontInfo().pixelSize()));
    return f;
}

SmithWidget::Layout SmithWidget::layout(const QRectF &area, const QFontMetricsF &fm) const
{
    Layout out;
    double nameWidth = 0;
    for (const SmithCurve &c : m_curves)
        nameWidth = std::max(nameWidth, fm.horizontalAdvance(c.name));
    const double line = fm.height(), gap = 8;
    const double left = m_curves.isEmpty() ? 0 : std::min(nameWidth + 38, 0.35 * area.width());
    const double top = std::min(double(m_curves.size()) * line + gap, 0.35 * area.height());
    const double sideLeft = std::min(area.width() - left, area.height());
    const double sideTop = std::min(area.width(), area.height() - top);
    out.chart = out.legend = area;
    if (sideLeft >= sideTop) {
        out.legend.setWidth(left);
        out.chart.setLeft(area.left() + left);
    } else {
        out.legend.setHeight(top);
        out.chart.setTop(area.top() + top);
    }
    out.center = out.chart.center();
    // Снаружи окружности — место для подписей x.
    out.radius = std::max(10.0, std::min(out.chart.width() / 2 - fm.horizontalAdvance(QStringLiteral("-0.15")) - 4,
                                         out.chart.height() / 2 - line - 4));
    return out;
}

QPointF SmithWidget::toScreen(Complex gamma) const
{
    const Layout l = layout(rect(), QFontMetricsF(chartFont()));
    const Complex d = (gamma - m_middle) * l.radius * m_zoom;
    return l.center + QPointF(d.real(), -d.imag());
}

Complex SmithWidget::toGamma(const QPointF &p) const
{
    const Layout l = layout(rect(), QFontMetricsF(chartFont()));
    const QPointF d = (p - l.center) / (l.radius * m_zoom);
    return m_middle + Complex(d.x(), -d.y());
}

void SmithWidget::resetView()
{
    m_zoom = 1;
    m_middle = 0;
    update();
}

void SmithWidget::paintOnPaper(QPainter &p, const QRectF &area) const
{
    QFont f = font();
    f.setPixelSize(12);
    p.setFont(f);
    paintAll(p, area, true);
}

void SmithWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), theme::surface());
    p.setFont(chartFont());
    paintAll(p, rect(), false);
}

void SmithWidget::paintAll(QPainter &p, const QRectF &area, bool paper) const
{
    const QFontMetricsF fm(p.font(), p.device());
    const Layout l = layout(area, fm);
    const double radius = paper ? l.radius : l.radius * m_zoom;
    const Complex middle = paper ? Complex(0) : m_middle;
    const double line = fm.height();
    const QColor ink = paper ? QColor(Qt::black) : theme::text(), dim = paper ? QColor(70, 70, 70) : theme::textDim();
    const QColor gridZ = paper ? QColor(185, 185, 185) : QColor(0x3a, 0x4a, 0x66);
    const QColor gridY = paper ? QColor(150, 190, 165) : QColor(0x2f, 0x62, 0x57);
    const QColor labelY = paper ? QColor(60, 120, 85) : QColor(0x6f, 0xb8, 0xa4);
    const auto at = [&](Complex g) {
        const Complex d = (g - middle) * radius;
        return l.center + QPointF(d.real(), -d.imag());
    };

    p.save();
    p.setClipRect(l.chart);
    p.setRenderHint(QPainter::Antialiasing);

    // Сетка. Линии проводимости — те же, повёрнутые на пол-оборота.
    const std::vector<double> values = gridValues(radius);
    const int parts = std::max(60, int(3.1416 * std::sqrt(2 * radius)));   // ломаная отходит от окружности не больше 1/4 точки
    const auto draw = [&](const std::vector<Complex> &points, double sign) {
        QPolygonF poly;
        for (const Complex &g : points)
            poly << at(sign * g);
        p.drawPolyline(poly);
    };
    for (const bool admittance : {true, false}) {
        if (m_grid == (admittance ? SMITH_GRID_Z : SMITH_GRID_Y))
            continue;
        const double sign = admittance ? -1 : 1;
        p.setPen(QPen(admittance ? gridY : gridZ, 1));
        for (const double v : values) {
            draw(tmcsmith::resistanceLine(v, parts), sign);
            draw(tmcsmith::reactanceLine(v, parts), sign);
            draw(tmcsmith::reactanceLine(-v, parts), sign);
        }
    }
    p.setPen(QPen(dim, 1.2));
    p.drawLine(at(-1), at(1));
    p.drawEllipse(at(0), radius, radius);

    // Подписи: r и g — вдоль диаметра, по разные стороны; x — снаружи окружности, b — внутри.
    for (const bool admittance : {true, false}) {
        if (m_grid == (admittance ? SMITH_GRID_Z : SMITH_GRID_Y))
            continue;
        p.setPen(admittance ? labelY : dim);
        const bool inside = admittance && m_grid == SMITH_GRID_ZY;
        double taken = admittance ? INFINITY : -INFINITY;   // край последней подписи на диаметре
        Complex lastRim(-2, 0);
        for (const double v : values) {
            const QString text = QString::number(v, 'g', 3);
            const double w = fm.horizontalAdvance(text), sign = admittance ? -1 : 1;
            const QPointF a = at(sign * tmcsmith::reflection(v));
            const bool room = admittance ? a.x() + w + 8 < taken : a.x() > taken;
            if (room) {
                p.drawText(QPointF(a.x() + 3, inside ? a.y() - 3 : a.y() + fm.ascent() + 1), text);
                taken = admittance ? a.x() : a.x() + w + 8;
            }
            const Complex rim = sign * tmcsmith::reflection(Complex(0, v));
            if (std::abs(rim - lastRim) * radius < 1.6 * line)
                continue;
            lastRim = rim;
            for (const bool negative : {false, true}) {
                const Complex g = negative ? std::conj(rim) : rim;
                const QString t = (negative ? QStringLiteral("-") : QString()) + text;
                const double tw = fm.horizontalAdvance(t), side = inside ? -1 : 1;
                const QPointF c = at(g) + side * QPointF(g.real() * (tw / 2 + 3), -g.imag() * (line / 2 + 1));
                p.drawText(QRectF(c.x() - tw / 2 - 1, c.y() - line / 2, tw + 2, line), Qt::AlignCenter, t);
            }
        }
    }

    if (m_vswr > 1) {
        const double r = tmcsmith::magnitudeOfVswr(m_vswr) * radius;
        p.setPen(QPen(paper ? theme::warn().darker(140) : theme::warn(), 1.4, Qt::DashLine));
        p.drawEllipse(at(0), r, r);
    }

    // Кривые. Первая по порядку точка — пустой кружок, последняя — сплошной: видно, куда растёт частота.
    for (const SmithCurve &c : m_curves) {
        const QColor color = paper ? c.color.darker(150) : c.color;
        p.setPen(QPen(color, 1.8));
        QPolygonF run, all;
        double length = 0;
        const auto flush = [&]() {
            if (run.size() > 1)
                p.drawPolyline(run);
            run.clear();
        };
        for (const Complex &g : c.gamma) {
            if (!valid(g)) {
                flush();
                continue;
            }
            // Очень далёкие точки прижимаются к краю: рисовать их незачем, а координаты переполнились бы.
            const QPointF raw = at(g);
            const QPointF q(std::clamp(raw.x(), -1e6, 1e6), std::clamp(raw.y(), -1e6, 1e6));
            if (!run.isEmpty())
                length += std::hypot(q.x() - run.last().x(), q.y() - run.last().y());
            run << q;
            all << q;
        }
        flush();
        if (all.isEmpty())
            continue;
        p.setBrush(color);
        if (length > 9.0 * all.size())   // точки не сливаются
            for (const QPointF &q : all)
                p.drawEllipse(q, 2, 2);
        p.setBrush(paper ? QColor(Qt::white) : theme::surface());
        if (all.size() > 1)
            p.drawEllipse(all.first(), 4, 4);
        p.setBrush(color);
        p.drawEllipse(all.last(), 4, 4);
        p.setBrush(Qt::NoBrush);
    }

    for (int k = 0; k < m_markers.size(); ++k) {
        const SmithCurve *c = nullptr;
        const int i = pointOf(m_markers[k], &c);
        if (i < 0)
            continue;
        const QPointF q = at(c->gamma[size_t(i)]);
        p.setPen(QPen(ink, !paper && k == m_selected ? 2.4 : 1.4));
        p.drawEllipse(q, 6, 6);
        p.drawText(q + QPointF(8, -6), QString::number(k + 1));
    }
    p.restore();

    // Легенда. Длинное имя сокращается, лишние строки заменяет их число.
    const int room = std::max(1, int(l.legend.height() / line));
    double y = l.legend.top() + 4;
    for (int k = 0; k < m_curves.size(); ++k) {
        const QRectF row(l.legend.left() + 30, y, l.legend.width() - 34, line);
        p.setPen(ink);
        if (k + 1 == room && m_curves.size() > room) {
            p.drawText(row, Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("... +%1").arg(m_curves.size() - k));
            break;
        }
        p.drawText(row, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(m_curves[k].name, Qt::ElideMiddle, row.width()));
        p.setPen(QPen(paper ? m_curves[k].color.darker(150) : m_curves[k].color, 3));
        p.drawLine(QPointF(l.legend.left() + 8, y + line / 2), QPointF(l.legend.left() + 24, y + line / 2));
        y += line;
    }
}

int SmithWidget::markerAt(const QPointF &p) const
{
    for (int k = int(m_markers.size()) - 1; k >= 0; --k) {
        const SmithCurve *c = nullptr;
        const int i = pointOf(m_markers[k], &c);
        if (i >= 0 && QLineF(toScreen(c->gamma[size_t(i)]), p).length() <= kCatch)
            return k;
    }
    return -1;
}

void SmithWidget::mousePressEvent(QMouseEvent *e)
{
    const int hit = markerAt(e->position());
    m_justAdded = false;
    if (e->button() == Qt::RightButton) {
        if (hit >= 0) {
            m_markers.removeAt(hit);
            m_selected = std::min(m_selected, int(m_markers.size()) - 1);
            update();
            emit markersChanged();
        }
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (hit >= 0) {
        m_selected = hit;
        m_dragMarker = true;
        update();
        return;
    }
    // Ближайшая к указателю точка среди всех кривых.
    const Complex g = toGamma(e->position());
    const SmithCurve *found = nullptr;
    int point = -1;
    double least = kCatch;
    for (const SmithCurve &c : m_curves) {
        const int i = tmcsmith::nearestPoint(c.gamma, g);
        const double d = i < 0 ? INFINITY : QLineF(toScreen(c.gamma[size_t(i)]), e->position()).length();
        if (d <= least) {
            least = d;
            found = &c;
            point = i;
        }
    }
    if (found) {
        addMarker(found->id, found->freq[size_t(point)]);
        m_dragMarker = m_justAdded = true;
    } else {
        m_pan = true;
        m_last = e->position();
    }
}

void SmithWidget::mouseMoveEvent(QMouseEvent *e)
{
    const Complex g = toGamma(e->position());
    emit cursorMoved(g.real(), g.imag());
    if (m_dragMarker && m_selected >= 0 && m_selected < m_markers.size()) {
        const SmithCurve *c = nullptr;
        if (pointOf(m_markers[m_selected], &c) < 0)
            return;
        const double freq = c->freq[size_t(tmcsmith::nearestPoint(c->gamma, g))];
        if (freq != m_markers[m_selected].freq) {
            m_markers[m_selected].freq = freq;
            update();
            emit markersChanged();
        }
    } else if (m_pan) {
        m_middle += toGamma(m_last) - g;
        m_last = e->position();
        update();
    }
}

void SmithWidget::mouseReleaseEvent(QMouseEvent *)
{
    m_dragMarker = m_pan = false;
}

void SmithWidget::mouseDoubleClickEvent(QMouseEvent *)
{
    // Первый щелчок двойного мог попасть в кривую: поставленный им маркер не нужен.
    if (m_justAdded && !m_markers.isEmpty()) {
        m_markers.removeLast();
        m_selected = int(m_markers.size()) - 1;
        emit markersChanged();
    }
    m_justAdded = false;
    resetView();
}

void SmithWidget::wheelEvent(QWheelEvent *e)
{
    const QPoint d = e->angleDelta();
    const double turn = d.y() ? d.y() : d.x();
    const Complex under = toGamma(e->position());
    const double zoom = std::clamp(m_zoom * std::pow(1.25, turn / 120.0), 1.0, kMaxZoom);
    m_middle = zoom > 1 ? under + (m_middle - under) * (m_zoom / zoom) : Complex(0);
    m_zoom = zoom;
    e->accept();
    update();
}

void SmithWidget::keyPressEvent(QKeyEvent *e)
{
    const bool arrow = e->key() == Qt::Key_Left || e->key() == Qt::Key_Right;
    if (m_selected < 0 || m_selected >= m_markers.size() || (!arrow && e->key() != Qt::Key_Delete)) {
        QWidget::keyPressEvent(e);
        return;
    }
    if (arrow) {
        const SmithCurve *c = nullptr;
        int i = pointOf(m_markers[m_selected], &c);
        const int step = e->key() == Qt::Key_Right ? 1 : -1;
        if (i < 0)
            return;
        do {
            i += step;
        } while (i >= 0 && i < int(c->gamma.size()) && !valid(c->gamma[size_t(i)]));
        if (i < 0 || i >= int(c->gamma.size()))
            return;
        m_markers[m_selected].freq = c->freq[size_t(i)];
    } else {
        m_markers.removeAt(m_selected);
        m_selected = int(m_markers.size()) - 1;
    }
    update();
    emit markersChanged();
}

// Основа круглых диаграмм — описание в roundwidget.h.
/// @file roundwidget.cpp
/// @brief Размещение, легенда, кривые, маркеры, масштаб круглой диаграммы.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `roundwidget.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#round
#include "roundwidget.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "smithtools.h"
#include "skin/tmcskin.h"

using Complex = RoundWidget::Complex;

namespace {

/// Наибольшее увеличение: дальше шаг точек данных заведомо крупнее экрана.
constexpr double kMaxZoom = 50;
/// Расстояние до кривой или маркера, с которого щелчок засчитывается, точки экрана.
constexpr double kCatch = 12;

/// @brief Проверяет, что у точки есть значение.
/// @param[in] g  точка плоскости
/// @return true — обе части конечны.
bool valid(Complex g)
{
    return std::isfinite(g.real()) && std::isfinite(g.imag());
}

/// @brief Находит точку кривой, ближайшую по параметру; точки без значения пропускаются.
/// @param[in] c      кривая
/// @param[in] param  параметр
/// @return Номер точки; -1 — значений нет.
int nearestParam(const RoundCurve &c, double param)
{
    int best = -1;
    for (size_t i = 0; i < std::min(c.param.size(), c.point.size()); ++i)
        if (valid(c.point[i]) && (best < 0 || std::fabs(c.param[i] - param) < std::fabs(c.param[size_t(best)] - param)))
            best = int(i);
    return best;
}

} // namespace

RoundWidget::RoundWidget(QWidget *parent)
    : ChartWidget(parent)
{
}

QStringList RoundWidget::curveNames() const
{
    QStringList names;
    for (const RoundCurve &c : m_curves)
        names << c.name;
    return names;
}

void RoundWidget::setCurves(const QList<RoundCurve> &curves)
{
    m_curves = curves;
    dataChanged();
}

void RoundWidget::addMarker(int curve, double param)
{
    RoundMarker m{curve, param};
    const RoundCurve *c = nullptr;
    const int i = pointOf(m, &c);
    if (i < 0)
        return;
    m.param = c->param[size_t(i)];
    m_markers << m;
    m_selected = int(m_markers.size()) - 1;
    update();
    emit markersChanged();
}

void RoundWidget::clearMarkers()
{
    m_markers.clear();
    m_selected = -1;
    m_dragMarker = false;
    update();
    emit markersChanged();
}

int RoundWidget::pointOf(const RoundMarker &marker, const RoundCurve **curve) const
{
    for (const RoundCurve &c : m_curves) {
        if (c.id != marker.curve)
            continue;
        if (curve)
            *curve = &c;
        return nearestParam(c, marker.param);
    }
    return -1;
}

QFont RoundWidget::chartFont() const
{
    QFont f = font();
    f.setPixelSize(std::max(11, fontInfo().pixelSize()));
    return f;
}

RoundWidget::Layout RoundWidget::layout(const QRectF &area, const QFontMetricsF &fm) const
{
    Layout out;
    double nameWidth = 0;
    for (const RoundCurve &c : m_curves)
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
    // Снаружи окружности — место для подписей.
    out.radius = std::max(10.0, std::min(out.chart.width() / 2 - fm.horizontalAdvance(rimLabel()) - 4,
                                         out.chart.height() / 2 - line - 4));
    return out;
}

QPointF RoundWidget::toScreen(Complex z) const
{
    const Layout l = layout(rect(), QFontMetricsF(chartFont()));
    const Complex d = (z - m_middle) * l.radius * m_zoom;
    return l.center + QPointF(d.real(), -d.imag());
}

Complex RoundWidget::toPlane(const QPointF &p) const
{
    const Layout l = layout(rect(), QFontMetricsF(chartFont()));
    const QPointF d = (p - l.center) / (l.radius * m_zoom);
    return m_middle + Complex(d.x(), -d.y());
}

void RoundWidget::resetView()
{
    m_zoom = 1;
    m_middle = 0;
    update();
}

void RoundWidget::paintOnPaper(QPainter &p, const QRectF &area) const
{
    QFont f = font();
    f.setPixelSize(12);
    p.setFont(f);
    paintAll(p, area, true);
}

void RoundWidget::paintPaper(QPainter &p)
{
    p.fillRect(rect(), Qt::white);
    paintOnPaper(p, rect());
}

void RoundWidget::paintChart(QPainter &p)
{
    p.fillRect(rect(), chartLook().back);
    p.setFont(chartFont());
    paintAll(p, rect(), false);
}

void RoundWidget::paintAll(QPainter &p, const QRectF &area, bool paper) const
{
    const QFontMetricsF fm(p.font(), p.device());
    const Layout l = layout(area, fm);
    const double line = fm.height();
    const QColor ink = paper ? QColor(Qt::black) : chartLook().text;
    const Canvas canvas{l.center, paper ? l.radius : l.radius * m_zoom, paper ? Complex(0) : m_middle, paper, ink,
                        paper ? QColor(70, 70, 70) : chartLook().axes};
    p.save();
    p.setClipRect(l.chart);
    p.setRenderHint(QPainter::Antialiasing);
    paintGrid(p, canvas);
    paintCurves(p, canvas);
    paintOver(p, canvas);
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
        p.setPen(QPen(paper ? tmcskin::origin(shownColor(k)).darker(150) : shownColor(k), 3));
        p.drawLine(QPointF(l.legend.left() + 8, y + line / 2), QPointF(l.legend.left() + 24, y + line / 2));
        y += line;
    }
}

void RoundWidget::paintCurves(QPainter &p, const Canvas &canvas) const
{
    // Кривые. Первая по порядку точка — пустой кружок, последняя — сплошной: видно, куда растёт частота.
    for (int k = 0; k < m_curves.size(); ++k) {
        const RoundCurve &c = m_curves[k];
        if (curveHidden(k))
            continue;
        const QColor color = canvas.paper ? tmcskin::origin(shownColor(k)).darker(150) : shownColor(k);
        p.setPen(QPen(color, chartLook().width + 0.2));
        QPolygonF run, all;
        double length = 0;
        const auto flush = [&]() {
            if (run.size() > 1)
                p.drawPolyline(run);
            run.clear();
        };
        for (const Complex &g : c.point) {
            if (!valid(g)) {
                flush();
                continue;
            }
            // Очень далёкие точки прижимаются к краю: рисовать их незачем, а координаты переполнились бы.
            const QPointF raw = canvas.at(g);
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
        if (showsEnds()) {
            p.setBrush(canvas.paper ? QColor(Qt::white) : chartLook().back);
            if (all.size() > 1)
                p.drawEllipse(all.first(), 4, 4);
            p.setBrush(color);
            p.drawEllipse(all.last(), 4, 4);
        }
        p.setBrush(Qt::NoBrush);
    }

    for (int k = 0; k < m_markers.size(); ++k) {
        const RoundCurve *c = nullptr;
        const int i = pointOf(m_markers[k], &c);
        if (i < 0)
            continue;
        const QPointF q = canvas.at(c->point[size_t(i)]);
        p.setPen(QPen(canvas.ink, !canvas.paper && k == m_selected ? 2.4 : 1.4));
        p.drawEllipse(q, 6, 6);
        p.drawText(q + QPointF(8, -6), QString::number(k + 1));
    }
}

int RoundWidget::markerAt(const QPointF &p) const
{
    for (int k = int(m_markers.size()) - 1; k >= 0; --k) {
        const RoundCurve *c = nullptr;
        const int i = pointOf(m_markers[k], &c);
        if (i >= 0 && QLineF(toScreen(c->point[size_t(i)]), p).length() <= kCatch)
            return k;
    }
    return -1;
}

void RoundWidget::mousePressEvent(QMouseEvent *e)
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
    const Complex g = toPlane(e->position());
    const RoundCurve *found = nullptr;
    int point = -1;
    double least = kCatch;
    for (const RoundCurve &c : m_curves) {
        const int i = tmcsmith::nearestPoint(c.point, g);
        const double d = i < 0 ? INFINITY : QLineF(toScreen(c.point[size_t(i)]), e->position()).length();
        if (d <= least) {
            least = d;
            found = &c;
            point = i;
        }
    }
    if (found) {
        addMarker(found->id, found->param[size_t(point)]);
        m_dragMarker = m_justAdded = true;
    } else {
        m_pan = true;
        m_last = e->position();
    }
}

void RoundWidget::mouseMoveEvent(QMouseEvent *e)
{
    const Complex g = toPlane(e->position());
    emit cursorMoved(g.real(), g.imag());
    if (m_dragMarker && m_selected >= 0 && m_selected < m_markers.size()) {
        const RoundCurve *c = nullptr;
        if (pointOf(m_markers[m_selected], &c) < 0)
            return;
        const double param = c->param[size_t(tmcsmith::nearestPoint(c->point, g))];
        if (param != m_markers[m_selected].param) {
            m_markers[m_selected].param = param;
            update();
            emit markersChanged();
        }
    } else if (m_pan) {
        m_middle += toPlane(m_last) - g;
        m_last = e->position();
        update();
    }
}

void RoundWidget::mouseReleaseEvent(QMouseEvent *)
{
    m_dragMarker = m_pan = false;
}

void RoundWidget::mouseDoubleClickEvent(QMouseEvent *)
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

void RoundWidget::wheelEvent(QWheelEvent *e)
{
    const QPoint d = e->angleDelta();
    const double turn = d.y() ? d.y() : d.x();
    const Complex under = toPlane(e->position());
    const double zoom = std::clamp(m_zoom * std::pow(1.25, turn / 120.0), 1.0, kMaxZoom);
    m_middle = zoom > 1 ? under + (m_middle - under) * (m_zoom / zoom) : Complex(0);
    m_zoom = zoom;
    e->accept();
    update();
}

void RoundWidget::keyPressEvent(QKeyEvent *e)
{
    const bool arrow = e->key() == Qt::Key_Left || e->key() == Qt::Key_Right;
    if (m_selected < 0 || m_selected >= m_markers.size() || (!arrow && e->key() != Qt::Key_Delete)) {
        QWidget::keyPressEvent(e);
        return;
    }
    if (arrow) {
        const RoundCurve *c = nullptr;
        int i = pointOf(m_markers[m_selected], &c);
        const int step = e->key() == Qt::Key_Right ? 1 : -1;
        if (i < 0)
            return;
        do {
            i += step;
        } while (i >= 0 && i < int(c->point.size()) && !valid(c->point[size_t(i)]));
        if (i < 0 || i >= int(c->point.size()))
            return;
        m_markers[m_selected].param = c->param[size_t(i)];
    } else {
        m_markers.removeAt(m_selected);
        m_selected = int(m_markers.size()) - 1;
    }
    update();
    emit markersChanged();
}

// Картина и поверхность — описание в mapwidget.h.
/// @file mapwidget.cpp
/// @brief Реализация `mapwidget.h`.
#include "mapwidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"
#include "spectrogramwindow.h"
#include "theme.h"

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kHeight = 0.55;    ///< полувысота ящика поверхности при полуширине 1

/// Круглый шаг делений: 1, 2 или 5 на степень десяти.
double tickStep(double span, int count)
{
    if (!(span > 0) || !std::isfinite(span))
        return 0;
    const double raw = span / std::max(1, count), power = std::pow(10.0, std::floor(std::log10(raw))), m = raw / power;
    return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * power;
}

/// Деления оси внутри [lo, hi].
std::vector<double> ticks(double lo, double hi, int count)
{
    std::vector<double> t;
    const double step = tickStep(hi - lo, count);
    if (step > 0)
        for (double k = std::ceil(lo / step - 1e-9); k * step <= hi + 1e-9 * step; ++k)
            t.push_back(k * step);
    return t;
}

QString tickText(double v)
{
    return QString::number(std::fabs(v) < 1e-300 ? 0.0 : v, 'g', 5);
}

/// Шкала со знаком: синий — серый — оранжевый; ноль светлее фона, чтобы поверхность была видна.
QRgb signedColor(double x)
{
    static const QColor stops[] = {QColor(0x8f, 0xe3, 0xff), QColor(0x1f, 0x7b, 0xe0), QColor(0x3a, 0x47, 0x60),
                                   QColor(0xe8, 0x6a, 0x1c), QColor(0xff, 0xe0, 0x7a)};
    x = std::clamp(x, 0.0, 1.0) * 4;
    const int i = std::min(int(x), 3);
    const double w = x - i;
    const QColor &a = stops[i], &b = stops[i + 1];
    return qRgb(int(a.red() + w * (b.red() - a.red())), int(a.green() + w * (b.green() - a.green())),
                int(a.blue() + w * (b.blue() - a.blue())));
}

} // namespace

MapWidget::MapWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("map"));
    setMouseTracking(true);
    setMinimumSize(360, 260);
}

void MapWidget::setData(const tmcsens::Grid &g, Scale scale, double depth)
{
    m_grid = g;
    m_scale = scale;
    m_depth = std::max(1.0, depth);
    m_top = 0;
    m_image = QImage();
    for (const float v : g.v)
        if (std::isfinite(v))
            m_top = std::max(m_top, double(std::fabs(v)));
    if (scale == Scale::Levels)
        m_top = 0;
    // Поверхность не чаще точек экрана: иначе ячейки мельче пикселя и рисование впустую.
    m_coarse = tmcsens::shrink(g, 120, 240, scale == Scale::Levels);
    if (g.nx > 1 && g.ny > 1) {
        m_image = QImage(g.nx, g.ny, QImage::Format_RGB32);
        for (int j = 0; j < g.ny; ++j) {
            QRgb *row = reinterpret_cast<QRgb *>(m_image.scanLine(g.ny - 1 - j));
            for (int i = 0; i < g.nx; ++i)
                row[i] = color(g.at(i, j));
        }
    }
    update();
}

void MapWidget::setAxisNames(const QString &x, const QString &y, const QString &v)
{
    m_x = x;
    m_y = y;
    m_v = v;
    update();
}

void MapWidget::setSurface(bool on)
{
    m_surface = on;
    update();
}

void MapWidget::setView(double azimuth, double elevation)
{
    m_azimuth = std::remainder(azimuth, 360.0);
    m_elevation = std::clamp(elevation, 0.0, 90.0);
    update();
}

double MapWidget::place(double v) const
{
    if (m_scale == Scale::Levels)
        return std::isfinite(v) ? std::clamp(1 + v / m_depth, 0.0, 1.0) : 0;
    if (!(m_top > 0) || !std::isfinite(v))
        return m_scale == Scale::Signed ? 0.5 : 0;
    return std::clamp(m_scale == Scale::Signed ? 0.5 + 0.5 * v / m_top : v / m_top, 0.0, 1.0);
}

QRgb MapWidget::color(double v) const
{
    return m_scale == Scale::Signed ? signedColor(place(v)) : levelColor(place(v));
}

QString MapWidget::dataAsText() const
{
    QString out = m_y + QStringLiteral(" \\ ") + m_x;
    for (int i = 0; i < m_grid.nx; ++i)
        out += QLatin1Char('\t') + QString::number(m_grid.x0 + i * m_grid.dx, 'g', 8);
    out += QLatin1Char('\n');
    for (int j = 0; j < m_grid.ny; ++j) {
        out += QString::number(m_grid.y0 + j * m_grid.dy, 'g', 8);
        for (int i = 0; i < m_grid.nx; ++i)
            out += QLatin1Char('\t') + (std::isfinite(m_grid.at(i, j)) ? QString::number(double(m_grid.at(i, j)), 'g', 6) : QString());
        out += QLatin1Char('\n');
    }
    return out;
}

QRectF MapWidget::plotRect() const
{
    const int line = fontMetrics().height(), side = fontMetrics().horizontalAdvance(QStringLiteral("-0.0000e-00"));
    return QRectF(side, 2 * line, width() - 2 * side - 40, height() - 5 * line);
}

void MapWidget::drawScale(QPainter &p, const QRectF &r) const
{
    const int line = fontMetrics().height();
    const double lo = m_scale == Scale::Levels ? -m_depth : m_scale == Scale::Signed ? -m_top : 0;
    const double hi = m_top;
    if (!(hi > lo))
        return;
    const QRectF bar(width() - fontMetrics().horizontalAdvance(QStringLiteral("-0.0000e-00")) - 22, r.top(), 14, r.height());
    for (int y = 0; y < int(bar.height()); ++y)
        p.fillRect(QRectF(bar.left(), bar.bottom() - y - 1, bar.width(), 1.5), QColor(color(lo + (hi - lo) * y / bar.height())));
    p.setBrush(Qt::NoBrush);
    p.setPen(theme::textDim());
    p.drawRect(bar);
    for (const double t : ticks(lo, hi, int(bar.height() / 45))) {
        const double y = bar.bottom() - (t - lo) / (hi - lo) * bar.height();
        p.drawLine(QPointF(bar.right(), y), QPointF(bar.right() + 4, y));
        p.drawText(QRectF(bar.right() + 6, y - line / 2.0, width() - bar.right() - 6, line), Qt::AlignLeft | Qt::AlignVCenter, tickText(t));
    }
    p.setPen(theme::text());
    p.drawText(QRectF(0, 4, width() - 8, line), Qt::AlignRight | Qt::AlignVCenter, m_v);
}

void MapWidget::drawMap(QPainter &p)
{
    const QRectF r = plotRect();
    const int line = fontMetrics().height();
    p.drawImage(r, m_image);
    const double x1 = m_grid.x0 + (m_grid.nx - 1) * m_grid.dx, y1 = m_grid.y0 + (m_grid.ny - 1) * m_grid.dy;
    p.setPen(theme::textDim());
    p.drawRect(r);
    // Середина крайней ячейки — на полячейки внутри рамки.
    const double cx = r.width() / m_grid.nx, cy = r.height() / m_grid.ny;
    for (const double t : ticks(std::min(m_grid.x0, x1), std::max(m_grid.x0, x1), int(r.width() / 80))) {
        const double x = r.left() + (0.5 + (t - m_grid.x0) / m_grid.dx) * cx;
        p.drawLine(QPointF(x, r.bottom()), QPointF(x, r.bottom() + 4));
        p.drawText(QRectF(x - 50, r.bottom() + 5, 100, line), Qt::AlignCenter, tickText(t));
    }
    for (const double t : ticks(m_grid.y0, y1, int(r.height() / 45))) {
        const double y = r.bottom() - (0.5 + (t - m_grid.y0) / m_grid.dy) * cy;
        p.drawLine(QPointF(r.left() - 4, y), QPointF(r.left(), y));
        p.drawText(QRectF(0, y - line / 2.0, r.left() - 7, line), Qt::AlignRight | Qt::AlignVCenter, tickText(t));
    }
    p.setPen(theme::text());
    p.drawText(QRectF(8, 4, width() / 2.0, line), Qt::AlignLeft | Qt::AlignVCenter, m_y);
    p.drawText(QRectF(r.left(), r.bottom() + line + 6, r.width(), line), Qt::AlignRight | Qt::AlignVCenter, m_x);
}

void MapWidget::drawSurface(QPainter &p)
{
    const QRectF r = plotRect();
    const int line = fontMetrics().height();
    const double az = m_azimuth * kPi / 180, el = m_elevation * kPi / 180;
    const double ca = std::cos(az), sa = std::sin(az), ce = std::cos(el), se = std::sin(el);
    // Ящик занимает поле целиком; по краям — место подписей.
    const double unit = m_zoom * std::min((r.width() - 8 * line) / (2 * (std::fabs(ca) + std::fabs(sa))),
                                          (r.height() - 4 * line) / (2 * se * (std::fabs(ca) + std::fabs(sa)) + 2 * kHeight * ce));
    const QPointF middle = r.center();
    const auto screen = [&](double x, double y, double z) {
        const double deep = x * sa + y * ca;    // растёт от зрителя
        return QPointF(middle.x() + unit * (x * ca - y * sa), middle.y() - unit * (z * ce + deep * se));
    };
    const tmcsens::Grid &g = m_coarse;
    const auto px = [&](int i) { return -1 + 2.0 * i / (g.nx - 1); };
    const auto py = [&](int j) { return -1 + 2.0 * j / (g.ny - 1); };
    const double rearX = sa > 0 ? 1 : -1, rearY = ca > 0 ? 1 : -1;

    // Дно и две дальние стенки с делениями.
    const double gx1 = g.x0 + (g.nx - 1) * g.dx, gy1 = g.y0 + (g.ny - 1) * g.dy;
    const double lo = m_scale == Scale::Levels ? -m_depth : m_scale == Scale::Signed ? -m_top : 0, hi = m_top;
    const std::vector<double> tx = ticks(g.x0, gx1, 8), ty = ticks(g.y0, gy1, 8), tv = ticks(lo, hi, 6);
    const auto ax = [&](double v) { return -1 + 2 * (v - g.x0) / (gx1 - g.x0); };
    const auto ay = [&](double v) { return -1 + 2 * (v - g.y0) / (gy1 - g.y0); };
    const auto az3 = [&](double v) { return hi > lo ? kHeight * (-1 + 2 * (v - lo) / (hi - lo)) : 0; };
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(theme::line());
    for (const double t : tx) {
        p.drawLine(screen(ax(t), -1, -kHeight), screen(ax(t), 1, -kHeight));
        p.drawLine(screen(ax(t), rearY, -kHeight), screen(ax(t), rearY, kHeight));
    }
    for (const double t : ty) {
        p.drawLine(screen(-1, ay(t), -kHeight), screen(1, ay(t), -kHeight));
        p.drawLine(screen(rearX, ay(t), -kHeight), screen(rearX, ay(t), kHeight));
    }
    for (const double t : tv) {
        p.drawLine(screen(-1, rearY, az3(t)), screen(1, rearY, az3(t)));
        p.drawLine(screen(rearX, -1, az3(t)), screen(rearX, 1, az3(t)));
    }
    p.setPen(theme::textMute());
    for (const double z : {-kHeight, kHeight}) {
        p.drawLine(screen(-1, rearY, z), screen(1, rearY, z));
        p.drawLine(screen(rearX, -1, z), screen(rearX, 1, z));
    }
    p.drawLine(screen(-1, -rearY, -kHeight), screen(1, -rearY, -kHeight));
    p.drawLine(screen(-rearX, -1, -kHeight), screen(-rearX, 1, -kHeight));

    // Ячейки — от дальних к ближним; грань, отвёрнутая от света, темнее.
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(Qt::NoPen);
    const double kx = 2.0 / (g.nx - 1), ky = 2.0 / (g.ny - 1);
    const auto height = [&](int i, int j) { return kHeight * (2 * place(g.at(i, j)) - 1); };
    for (int b = 0; b < g.ny - 1; ++b) {
        const int j = ca > 0 ? g.ny - 2 - b : b;
        for (int a = 0; a < g.nx - 1; ++a) {
            const int i = sa > 0 ? g.nx - 2 - a : a;
            const double z00 = height(i, j), z10 = height(i + 1, j), z11 = height(i + 1, j + 1), z01 = height(i, j + 1);
            const double nx = -(z10 + z11 - z00 - z01) / (2 * kx), ny = -(z01 + z11 - z00 - z10) / (2 * ky);
            const double light = (0.4 * (nx * ca - ny * sa) + 1) / std::sqrt(nx * nx + ny * ny + 1);
            const float v[4] = {g.at(i, j), g.at(i + 1, j), g.at(i + 1, j + 1), g.at(i, j + 1)};
            float top = v[0];
            for (const float w : v)
                top = m_scale == Scale::Levels ? std::max(top, w) : std::fabs(w) > std::fabs(top) ? w : top;
            const QPointF q[4] = {screen(px(i), py(j), z00), screen(px(i + 1), py(j), z10), screen(px(i + 1), py(j + 1), z11),
                                  screen(px(i), py(j + 1), z01)};
            p.setBrush(QColor(color(top)).darker(int(100 / std::clamp(0.55 + 0.45 * light, 0.5, 1.0))));
            p.drawConvexPolygon(q, 4);
        }
    }

    // Подписи — у ближних рёбер.
    p.setRenderHint(QPainter::Antialiasing);
    const auto label = [&](const QPointF &from, const QPointF &inside, const QString &text, double gap) {
        QPointF d = from - inside;
        const double n = std::hypot(d.x(), d.y());
        d = n > 0 ? d / n : QPointF(0, 1);
        const QPointF c = from + d * gap;
        p.drawText(QRectF(c.x() - 90, c.y() - line / 2.0, 180, line), Qt::AlignCenter, text);
    };
    p.setPen(theme::textDim());
    for (const double t : tx)
        label(screen(ax(t), -rearY, -kHeight), screen(ax(t), 0, -kHeight), tickText(t), 1.1 * line);
    for (const double t : ty)
        label(screen(-rearX, ay(t), -kHeight), screen(0, ay(t), -kHeight), tickText(t), 1.6 * line);
    // Ребро величины — левое на экране.
    const bool first = screen(-rearX, rearY, 0).x() < screen(rearX, -rearY, 0).x();
    const double ex = first ? -rearX : rearX, ey = first ? rearY : -rearY;
    for (const double t : tv) {
        const QPointF c = screen(ex, ey, az3(t));
        p.drawText(QRectF(c.x() - 126, c.y() - line / 2.0, 120, line), Qt::AlignRight | Qt::AlignVCenter, tickText(t));
    }
    p.setPen(theme::text());
    label(screen(0, -rearY, -kHeight), screen(0, 0, -kHeight), m_x, 2.6 * line);
    label(screen(-rearX, 0, -kHeight), screen(0, 0, -kHeight), m_y, 4.6 * line);
}

void MapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), theme::surface());
    if (m_grid.nx < 2 || m_grid.ny < 2 || plotRect().width() < 20 || plotRect().height() < 20)
        return;
    if (m_surface)
        drawSurface(p);
    else
        drawMap(p);
    drawScale(p, plotRect());
}

bool MapWidget::cell(const QPointF &at, int *i, int *j) const
{
    const QRectF r = plotRect();
    if (m_surface || m_grid.nx < 2 || m_grid.ny < 2 || !r.contains(at))
        return false;
    *i = std::clamp(int((at.x() - r.left()) / r.width() * m_grid.nx), 0, m_grid.nx - 1);
    *j = std::clamp(int((r.bottom() - at.y()) / r.height() * m_grid.ny), 0, m_grid.ny - 1);
    return true;
}

void MapWidget::mousePressEvent(QMouseEvent *e)
{
    m_pressed = e->position();
    int i = 0, j = 0;
    if (e->button() == Qt::LeftButton && cell(e->position(), &i, &j))
        emit picked(m_grid.x0 + i * m_grid.dx, m_grid.y0 + j * m_grid.dy);
}

void MapWidget::mouseMoveEvent(QMouseEvent *e)
{
    int i = 0, j = 0;
    if (m_surface && (e->buttons() & Qt::LeftButton)) {
        const QPointF d = e->position() - m_pressed;
        m_pressed = e->position();
        setView(m_azimuth + 0.4 * d.x(), m_elevation + 0.4 * d.y());
    } else if (cell(e->position(), &i, &j)) {
        emit cursorMoved(m_grid.x0 + i * m_grid.dx, m_grid.y0 + j * m_grid.dy, double(m_grid.at(i, j)));
    }
}

void MapWidget::mouseDoubleClickEvent(QMouseEvent *)
{
    if (!m_surface)
        return;
    m_zoom = 1;
    setView(-35, 30);
}

void MapWidget::wheelEvent(QWheelEvent *e)
{
    if (!m_surface)
        return;
    m_zoom = std::clamp(m_zoom * std::pow(1.15, e->angleDelta().y() / 120.0), 0.3, 8.0);
    e->accept();
    update();
}

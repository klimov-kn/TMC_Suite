// Картина и поверхность — описание в mapwidget.h.
/// @file mapwidget.cpp
/// @brief Реализация `mapwidget.h`.
#include "mapwidget.h"

#include <QApplication>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "colorscaledialog.h"
#include "i18n/tmci18n.h"

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kHeight = 0.55;    ///< полувысота ящика поверхности при полуширине 1

/// Деления оси внутри [lo, hi].
std::vector<double> ticks(double lo, double hi, int count)
{
    std::vector<double> t;
    const double step = chartTickStep(hi - lo, count);
    if (step > 0)
        for (double k = std::ceil(lo / step - 1e-9); k * step <= hi + 1e-9 * step; ++k)
            t.push_back(k * step);
    return t;
}

QString tickText(double v)
{
    return QString::number(std::fabs(v) < 1e-300 ? 0.0 : v, 'g', 5);
}

constexpr int kColors = 1024;

/// Шкала по умолчанию.
colorscale::Choice standard(colorscale::Use use)
{
    return {use == colorscale::Phase ? QStringLiteral("tamic-phase") : use == colorscale::Signed ? QStringLiteral("tamic-signed") : QStringLiteral("tamic-warm"),
            false, 0};
}

QString choiceKey(colorscale::Use use)
{
    return use == colorscale::Phase ? QStringLiteral("Charts/Phase") : use == colorscale::Signed ? QStringLiteral("Charts/Signed") : QStringLiteral("Charts/Magnitude");
}

/// Прочитанные выборы: рисование не должно обращаться к диску.
QMap<int, colorscale::Choice> &choices()
{
    static QMap<int, colorscale::Choice> c;
    return c;
}

} // namespace

MapWidget::MapWidget(QWidget *parent)
    : ChartWidget(parent)
{
    setObjectName(QStringLiteral("map"));
    setMinimumSize(360, 260);
}

void MapWidget::setData(const tmcsens::Grid &g, Scale scale, double depth, double top)
{
    const bool same = g.nx == m_grid.nx && g.ny == m_grid.ny && g.x0 == m_grid.x0 && g.y0 == m_grid.y0;
    m_grid = g;
    m_scale = scale;
    m_depth = std::max(1.0, depth);
    m_top = 0;
    for (const float v : g.v)
        if (std::isfinite(v))
            m_top = std::max(m_top, double(std::fabs(v)));
    if (scale == Scale::Levels)
        m_top = top;
    else if (scale == Scale::Cyclic)
        m_top = m_depth;
    // Поверхность не чаще точек экрана: иначе ячейки мельче пикселя и рисование впустую.
    m_coarse = tmcsens::shrink(g, 120, 240, scale == Scale::Levels);
    colorize();
    if (!same || !m_zoomed)
        resetRange();
    dataChanged();
}

void MapWidget::colorize()
{
    const colorscale::Choice c = choice(use());
    const colorscale::Scale s = colorscale::find(c.id, standard(use()).id);
    m_colors.resize(kColors + 1);
    for (int i = 0; i <= kColors; ++i)
        m_colors[size_t(i)] = colorscale::colorAt(s, c, double(i) / kColors).rgb();
    const tmcsens::Grid &g = m_grid;
    m_image = QImage();
    if (g.nx < 2 || g.ny < 2)
        return;
    m_image = QImage(g.nx, g.ny, QImage::Format_ARGB32);
    for (int j = 0; j < g.ny; ++j) {
        QRgb *row = reinterpret_cast<QRgb *>(m_image.scanLine(g.ny - 1 - j));
        for (int i = 0; i < g.nx; ++i)
            row[i] = std::isnan(g.at(i, j)) ? 0 : color(g.at(i, j));    // без значения — прозрачно: виден фон
    }
}

colorscale::Use MapWidget::use() const
{
    return m_scale == Scale::Cyclic ? colorscale::Phase : m_scale == Scale::Signed ? colorscale::Signed : colorscale::Magnitude;
}

colorscale::Choice MapWidget::choice(colorscale::Use use)
{
    if (!choices().contains(use)) {
        QSettings ini(colorscale::storagePath(), QSettings::IniFormat);
        choices().insert(use, colorscale::fromText(ini.value(choiceKey(use)).toString(), standard(use)));
    }
    return choices().value(use);
}

void MapWidget::setChoice(colorscale::Use use, const colorscale::Choice &c)
{
    choices().insert(use, c);
    QSettings ini(colorscale::storagePath(), QSettings::IniFormat);
    ini.setValue(choiceKey(use), colorscale::toText(c));
    for (QWidget *w : QApplication::allWidgets())
        if (auto *m = qobject_cast<MapWidget *>(w); m && m->use() == use) {
            m->colorize();
            m->update();
        }
}

void MapWidget::setColorLimits(double lo, double hi)
{
    m_fixed = lo < hi;
    m_lo = lo;
    m_hi = hi;
    colorize();
    update();
}

void MapWidget::openScale()
{
    ColorScaleSetup setup;
    setup.title = m_v;
    setup.uses = use();
    setup.standard = standard(use());
    setup.limits = m_scale != Scale::Cyclic;
    ColorScaleState state;
    state.choice = choice(use());
    state.automatic = !m_fixed;
    state.lo = bottom();
    state.hi = top();
    ColorScaleDialog::openFor(setup, state, [this, kind = use()](const ColorScaleState &s) {
        if (choice(kind) != s.choice)
            setChoice(kind, s.choice);
        else
            colorize();     // у своей шкалы могли измениться цвета
        setColorLimits(s.automatic ? 0 : s.lo, s.automatic ? 0 : s.hi);
    }, this);
}

QMenu *MapWidget::createMenu(const QPointF &at)
{
    const bool here = scaleRect().contains(at);
    QMenu *menu = here ? new QMenu(this) : ChartWidget::createMenu(at);
    auto *open = new QAction(tmci18n::tr("Свойства цветовой шкалы…", "Color scale properties..."), menu);
    open->setObjectName(QStringLiteral("scaleProperties"));
    connect(open, &QAction::triggered, this, [this]() { openScale(); });
    if (!here) {
        QAction *before = nullptr;
        for (QAction *a : menu->actions())
            if (a->objectName() == QStringLiteral("chartSettings"))
                before = a;
        menu->insertAction(before, open);
        return menu;
    }
    menu->addAction(open);
    menu->addSeparator();
    const colorscale::Use kind = use();
    for (const colorscale::Scale &s : colorscale::scales(kind)) {
        QAction *a = menu->addAction(scaleIcon(s), s.name);
        a->setObjectName(QStringLiteral("scale:") + s.id);
        a->setCheckable(true);
        a->setChecked(s.id == choice(kind).id);
        connect(a, &QAction::triggered, this, [kind, s]() { setChoice(kind, {s.id, false, s.levels}); });
    }
    return menu;
}

void MapWidget::setAxisNames(const QString &x, const QString &y, const QString &v)
{
    if (v != m_v)
        m_fixed = false;    // пределы относились к другой величине
    m_x = x;
    m_y = y;
    m_v = v;
    ChartWidget::setAxisNames(x, y);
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
    const double lo = bottom(), hi = top();
    if (!(hi > lo) || !std::isfinite(v))
        return m_scale == Scale::Signed ? 0.5 : 0;
    return std::clamp((v - lo) / (hi - lo), 0.0, 1.0);
}

QRgb MapWidget::color(double v) const
{
    return m_colors.empty() ? 0 : m_colors[size_t(std::lround(place(v) * kColors))];
}

QString MapWidget::dataAsText() const
{
    QString out = axisName(Y) + QStringLiteral(" \\ ") + axisName(X);
    for (int i = 0; i < m_grid.nx; ++i)
        out += QLatin1Char('\t') + QString::number((m_grid.x0 + i * m_grid.dx) * factor(X), 'g', 8);
    out += QLatin1Char('\n');
    for (int j = 0; j < m_grid.ny; ++j) {
        out += QString::number((m_grid.y0 + j * m_grid.dy) * factor(Y), 'g', 8);
        for (int i = 0; i < m_grid.nx; ++i)
            out += QLatin1Char('\t') + (std::isfinite(m_grid.at(i, j)) ? QString::number(double(m_grid.at(i, j)), 'g', 6) : QString());
        out += QLatin1Char('\n');
    }
    return out;
}

QRectF MapWidget::plotRect() const
{
    const int line = fontMetrics().height(), side = fontMetrics().horizontalAdvance(QStringLiteral("-0.0000e-00"));
    return QRectF(side, 2 * line, width() - 2 * side - 40, height() - (5 + markerRows()) * line);
}

QRectF MapWidget::scaleRect() const
{
    const QRectF r = plotRect();
    if (m_grid.nx < 2 || m_grid.ny < 2 || !(top() > bottom()))
        return QRectF();
    const double left = width() - fontMetrics().horizontalAdvance(QStringLiteral("-0.0000e-00")) - 28;
    return QRectF(left, r.top() - 4, width() - left, r.height() + 8);
}

void MapWidget::drawScale(QPainter &p, const QRectF &r) const
{
    const int line = fontMetrics().height();
    const double lo = bottom(), hi = top();
    if (!(hi > lo))
        return;
    const QRectF bar(width() - fontMetrics().horizontalAdvance(QStringLiteral("-0.0000e-00")) - 22, r.top(), 14, r.height());
    for (int y = 0; y < int(bar.height()); ++y)
        p.fillRect(QRectF(bar.left(), bar.bottom() - y - 1, bar.width(), 1.5), QColor(color(lo + (hi - lo) * y / bar.height())));
    p.setBrush(Qt::NoBrush);
    p.setPen(chartLook().axes);
    p.drawRect(bar);
    // Фаза — через четверть оборота.
    const std::vector<double> marks = m_scale == Scale::Cyclic ? std::vector<double>{lo, lo / 2, 0, hi / 2, hi} : ticks(lo, hi, int(bar.height() / 45));
    for (const double t : marks) {
        const double y = bar.bottom() - (t - lo) / (hi - lo) * bar.height();
        p.drawLine(QPointF(bar.right(), y), QPointF(bar.right() + 4, y));
        p.drawText(QRectF(bar.right() + 6, y - line / 2.0, width() - bar.right() - 6, line), Qt::AlignLeft | Qt::AlignVCenter, tickText(t));
    }
    p.setPen(chartLook().text);
    p.drawText(QRectF(0, 4, width() - 8, line), Qt::AlignRight | Qt::AlignVCenter, m_v);
}

void MapWidget::resetRange()
{
    // Крайние ячейки показаны целиком: их середины — на полячейки внутри рамки.
    double x0 = m_grid.x0 - 0.5 * m_grid.dx, x1 = m_grid.x0 + (m_grid.nx - 0.5) * m_grid.dx;
    double y0 = m_grid.y0 - 0.5 * m_grid.dy, y1 = m_grid.y0 + (m_grid.ny - 0.5) * m_grid.dy;
    if (hasLimits(X)) {
        x0 = limits(X).first;
        x1 = limits(X).second;
    }
    if (hasLimits(Y)) {
        y0 = limits(Y).first;
        y1 = limits(Y).second;
    }
    m_range = QRectF(x0, y0, x1 - x0, y1 - y0);
    m_zoomed = false;
    update();
}

std::pair<double, double> MapWidget::visible(Axis a) const
{
    return a == X ? std::pair(m_range.left(), m_range.right()) : std::pair(m_range.top(), m_range.bottom());
}

QPointF MapWidget::screen(double x, double y) const
{
    const QRectF r = plotRect();
    return QPointF(r.left() + (x - m_range.left()) / m_range.width() * r.width(), r.bottom() - (y - m_range.top()) / m_range.height() * r.height());
}

void MapWidget::drawMap(QPainter &p)
{
    const QRectF r = plotRect();
    const int line = fontMetrics().height();
    p.save();
    p.setClipRect(r);
    p.setRenderHint(QPainter::SmoothPixmapTransform, m_smooth);
    const QRectF all(screen(m_grid.x0 - 0.5 * m_grid.dx, m_grid.y0 + (m_grid.ny - 0.5) * m_grid.dy),
                     screen(m_grid.x0 + (m_grid.nx - 0.5) * m_grid.dx, m_grid.y0 - 0.5 * m_grid.dy));
    const QRectF seen = all.intersected(r);
    if (onPaper() && !seen.isEmpty()) {
        // В файл — готовая картина с точками мельче ячеек: программы просмотра сглаживают крупные по-своему.
        QImage part((seen.size() * 3).toSize().expandedTo(QSize(1, 1)), QImage::Format_ARGB32_Premultiplied);
        part.fill(Qt::transparent);
        QPainter q(&part);
        q.setRenderHint(QPainter::SmoothPixmapTransform, m_smooth);
        q.scale(part.width() / seen.width(), part.height() / seen.height());
        q.translate(-seen.topLeft());
        q.drawImage(all, m_image);
        q.end();
        p.drawImage(seen, part);
    } else if (!onPaper()) {
        p.drawImage(all, m_image);
    }
    drawMarkers(p);
    p.restore();
    p.setPen(chartLook().axes);
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);
    const double kx = factor(X), ky = factor(Y);
    for (const double t : ticks(m_range.left() * kx, m_range.right() * kx, int(r.width() / 80))) {
        const double x = screen(t / kx, 0).x();
        p.drawLine(QPointF(x, r.bottom()), QPointF(x, r.bottom() + 4));
        p.drawText(QRectF(x - 50, r.bottom() + 5, 100, line), Qt::AlignCenter, tickText(t));
    }
    for (const double t : ticks(m_range.top() * ky, m_range.bottom() * ky, int(r.height() / 45))) {
        const double y = screen(0, t / ky).y();
        p.drawLine(QPointF(r.left() - 4, y), QPointF(r.left(), y));
        p.drawText(QRectF(0, y - line / 2.0, r.left() - 7, line), Qt::AlignRight | Qt::AlignVCenter, tickText(t));
    }
    p.setPen(chartLook().text);
    p.drawText(QRectF(8, 4, width() / 2.0, line), Qt::AlignLeft | Qt::AlignVCenter, axisName(Y));
    p.drawText(QRectF(r.left(), r.bottom() + line + 6, r.width(), line), Qt::AlignRight | Qt::AlignVCenter, axisName(X));
    drawReadings(p, r.left(), r.bottom() + 2 * line + 6, r.width());
}

// --- маркеры ---

bool MapWidget::findPoint(const QPointF &at, ChartMarker *m) const
{
    int i = 0, j = 0;
    if (!cell(at, &i, &j) || !std::isfinite(m_grid.at(i, j)))
        return false;
    m->curve.clear();
    m->x = m_grid.x0 + i * m_grid.dx;
    m->y = m_grid.y0 + j * m_grid.dy;
    return true;
}

bool MapWidget::findExtreme(int, bool maximum, ChartMarker *m) const
{
    float best = 0;
    bool found = false;
    for (int j = 0; j < m_grid.ny; ++j)
        for (int i = 0; i < m_grid.nx; ++i) {
            const double x = m_grid.x0 + i * m_grid.dx, y = m_grid.y0 + j * m_grid.dy;
            const float v = m_grid.at(i, j);
            if (!std::isfinite(v) || x < m_range.left() || x > m_range.right() || y < m_range.top() || y > m_range.bottom()
                || (found && !(maximum ? v > best : v < best)))
                continue;
            found = true;
            best = v;
            m->x = x;
            m->y = y;
        }
    return found;
}

bool MapWidget::stepPoint(ChartMarker *m, int dx, int dy) const
{
    const int i = int(std::lround((m->x - m_grid.x0) / m_grid.dx)) + dx, j = int(std::lround((m->y - m_grid.y0) / m_grid.dy)) + dy;
    if (i < 0 || j < 0 || i >= m_grid.nx || j >= m_grid.ny)
        return false;
    m->x = m_grid.x0 + i * m_grid.dx;
    m->y = m_grid.y0 + j * m_grid.dy;
    return true;
}

ChartReading MapWidget::read(const ChartMarker &m) const
{
    ChartReading r;
    if (m_grid.nx < 1 || m_grid.ny < 1)
        return r;
    const long i = std::lround((m.x - m_grid.x0) / m_grid.dx), j = std::lround((m.y - m_grid.y0) / m_grid.dy);
    if (i < 0 || j < 0 || i >= m_grid.nx || j >= m_grid.ny)
        return r;
    r.valid = true;
    r.x = m_grid.x0 + i * m_grid.dx;
    r.y = m_grid.y0 + j * m_grid.dy;
    r.value = m_grid.at(int(i), int(j));
    return r;
}

bool MapWidget::markerPoint(const ChartMarker &m, QPointF *at) const
{
    const ChartReading r = read(m);
    if (!r.valid || m_surface || !m_range.contains(QPointF(r.x, r.y)))
        return false;
    *at = screen(r.x, r.y);
    return true;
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
    const double lo = bottom(), hi = top();
    const auto inUnits = [](double from, double to, double k) {
        std::vector<double> t = ticks(from * k, to * k, 8);
        for (double &v : t)
            v /= k;
        return t;
    };
    const std::vector<double> tx = inUnits(g.x0, gx1, factor(X)), ty = inUnits(g.y0, gy1, factor(Y)), tv = ticks(lo, hi, 6);
    const auto ax = [&](double v) { return -1 + 2 * (v - g.x0) / (gx1 - g.x0); };
    const auto ay = [&](double v) { return -1 + 2 * (v - g.y0) / (gy1 - g.y0); };
    const auto az3 = [&](double v) { return hi > lo ? kHeight * (-1 + 2 * (v - lo) / (hi - lo)) : 0; };
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(chartLook().grid);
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
    p.setPen(chartLook().axes.darker(150));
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
    p.setPen(chartLook().axes);
    for (const double t : tx)
        label(screen(ax(t), -rearY, -kHeight), screen(ax(t), 0, -kHeight), tickText(t * factor(X)), 1.1 * line);
    for (const double t : ty)
        label(screen(-rearX, ay(t), -kHeight), screen(0, ay(t), -kHeight), tickText(t * factor(Y)), 1.6 * line);
    // Ребро величины — левое на экране.
    const bool first = screen(-rearX, rearY, 0).x() < screen(rearX, -rearY, 0).x();
    const double ex = first ? -rearX : rearX, ey = first ? rearY : -rearY;
    for (const double t : tv) {
        const QPointF c = screen(ex, ey, az3(t));
        p.drawText(QRectF(c.x() - 126, c.y() - line / 2.0, 120, line), Qt::AlignRight | Qt::AlignVCenter, tickText(t));
    }
    p.setPen(chartLook().text);
    label(screen(0, -rearY, -kHeight), screen(0, 0, -kHeight), axisName(X), 2.6 * line);
    label(screen(-rearX, 0, -kHeight), screen(0, 0, -kHeight), axisName(Y), 4.6 * line);
    drawReadings(p, r.left(), r.bottom() + 2 * line + 6, r.width());
}

void MapWidget::paintChart(QPainter &p)
{
    p.fillRect(rect(), chartLook().back);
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
    const double x = m_range.left() + (at.x() - r.left()) / r.width() * m_range.width();
    const double y = m_range.top() + (r.bottom() - at.y()) / r.height() * m_range.height();
    *i = int(std::lround((x - m_grid.x0) / m_grid.dx));
    *j = int(std::lround((y - m_grid.y0) / m_grid.dy));
    // Правый и верхний края картины принадлежат последней ячейке.
    *i -= *i == m_grid.nx;
    *j -= *j == m_grid.ny;
    return *i >= 0 && *j >= 0 && *i < m_grid.nx && *j < m_grid.ny;
}

void MapWidget::mousePressEvent(QMouseEvent *e)
{
    m_pressed = e->position();
    int i = 0, j = 0;
    if (scaleRect().contains(e->position()) && e->button() == Qt::LeftButton)
        return;
    if (!pressed(e) && e->button() == Qt::LeftButton && cell(e->position(), &i, &j))
        emit picked(m_grid.x0 + i * m_grid.dx, m_grid.y0 + j * m_grid.dy);
}

void MapWidget::mouseMoveEvent(QMouseEvent *e)
{
    int i = 0, j = 0;
    moved(e);
    const bool scale = !e->buttons() && scaleRect().contains(e->position());
    setCursor(scale ? Qt::PointingHandCursor : Qt::ArrowCursor);
    setToolTip(scale ? tmci18n::tr("Двойной щелчок — свойства шкалы, правая кнопка — список шкал",
                                   "Double-click for scale properties, right-click for the list of scales") : QString());
    if (e->buttons() && scaleRect().contains(m_pressed))
        return;
    if (m_surface && (e->buttons() & Qt::LeftButton)) {
        const QPointF d = e->position() - m_pressed;
        m_pressed = e->position();
        setView(m_azimuth + 0.4 * d.x(), m_elevation + 0.4 * d.y());
    } else if (cell(e->position(), &i, &j)) {
        emit cursorMoved(m_grid.x0 + i * m_grid.dx, m_grid.y0 + j * m_grid.dy, double(m_grid.at(i, j)));
    }
}

void MapWidget::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (scaleRect().contains(e->position())) {
        if (e->button() == Qt::LeftButton)
            openScale();
        return;
    }
    if (!m_surface) {
        ChartWidget::mouseDoubleClickEvent(e);
        return;
    }
    m_zoom = 1;
    setView(-35, 30);
}

void MapWidget::wheelEvent(QWheelEvent *e)
{
    const double turn = (e->angleDelta().y() ? e->angleDelta().y() : e->angleDelta().x()) / 120.0;
    if (m_surface) {
        m_zoom = std::clamp(m_zoom * std::pow(1.15, turn), 0.3, 8.0);
    } else {
        const QRectF r = plotRect();
        if (!r.contains(e->position()) || m_grid.nx < 2 || turn == 0)
            return;
        // Как у графика: Ctrl — только X, Shift — только Y.
        const double k = std::pow(0.8, turn);
        const double x = m_range.left() + (e->position().x() - r.left()) / r.width() * m_range.width();
        const double y = m_range.top() + (r.bottom() - e->position().y()) / r.height() * m_range.height();
        QRectF n = m_range;
        if (!(e->modifiers() & Qt::ShiftModifier))
            n = QRectF(x - (x - m_range.left()) * k, n.top(), m_range.width() * k, n.height());
        if (!(e->modifiers() & Qt::ControlModifier))
            n = QRectF(n.left(), y - (y - m_range.top()) * k, n.width(), m_range.height() * k);
        if (n.width() > 2 * m_grid.dx && n.height() > 2 * m_grid.dy && n.width() < 1e3 * m_grid.nx * m_grid.dx && n.height() < 1e3 * m_grid.ny * m_grid.dy) {
            m_range = n;
            m_zoomed = true;
        }
    }
    e->accept();
    update();
    emit optionsChanged();
}

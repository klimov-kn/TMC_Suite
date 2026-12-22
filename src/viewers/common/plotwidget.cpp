// График дополнительных окон — описание в plotwidget.h.
/// @file plotwidget.cpp
/// @brief Рисование кривых, подбор делений осей, масштаб, таблица данных.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `plotwidget.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#plot
#include "plotwidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "markertools.h"

namespace {

/// @brief Расширяет диапазон нулевой ширины, чтобы постоянная величина была видна посередине.
/// @param[in,out] lo  нижняя граница
/// @param[in,out] hi  верхняя граница
void fixRange(double &lo, double &hi)
{
    if (!(lo <= hi)) {
        lo = 0;
        hi = 1;
        return;
    }
    const double size = std::max(std::fabs(lo), std::fabs(hi));
    if (hi - lo <= 1e-9 * size || hi == lo) {
        const double d = size > 0 ? 0.05 * size : 0.5;
        lo -= d;
        hi += d;
    }
}

/// @brief Подпись деления оси.
/// @param[in] v     значение
/// @param[in] step  шаг делений: число вблизи нуля выводится как 0
/// @return Текст.
QString tickText(double v, double step)
{
    return QString::number(std::fabs(v) < step * 1e-6 ? 0.0 : v, 'g', 7);
}

/// Деление оси.
struct Tick
{
    double place;       ///< место на оси
    QString text;       ///< пусто — промежуточная линия сетки
};

/// @brief Деления участка оси.
/// @param[in] lo, hi  участок, места на оси
/// @param[in] log     ось логарифмическая: место — десятичный логарифм значения
/// @param[in] factor  показанное = значение × factor
/// @param[in] count   желаемое число делений
std::vector<Tick> ticksOf(double lo, double hi, bool log, double factor, int count)
{
    std::vector<Tick> out;
    if (!log || hi - lo < 1) {
        const double a = (log ? std::pow(10, lo) : lo) * factor, b = (log ? std::pow(10, hi) : hi) * factor;
        const double step = chartTickStep(b - a, count);
        for (double k = std::ceil(a / step); step > 0 && k * step <= b; ++k)
            out.push_back({log ? std::log10(k * step / factor) : k * step / factor, tickText(k * step, step)});
        return out;
    }
    const double shift = std::log10(factor);
    const int every = std::max(1, int(std::ceil((hi - lo) / std::max(1, count))));
    for (int d = int(std::floor(lo + shift)); d <= hi + shift; ++d)
        for (int m = 1; m <= (every == 1 ? 9 : 1); ++m) {
            const double at = d + std::log10(double(m)) - shift;
            if (at < lo || at > hi || d % every)
                continue;
            const bool named = m == 1 || (hi - lo < 2.5 && (m == 2 || m == 5));
            out.push_back({at, named ? QString::number(m * std::pow(10.0, d), 'g', 6) : QString()});
        }
    return out;
}

/// @brief Рисует часть ломаной внутри рамки.
/// @param[in,out] p     кисть
/// @param[in]     line  ломаная
/// @param[in]     box   рамка
void drawInside(QPainter &p, const QPolygonF &line, const QRectF &box)
{
    QPolygonF part;
    const auto flush = [&]() {
        if (part.size() > 1)
            p.drawPolyline(part);
        part.clear();
    };
    for (qsizetype i = 1; i < line.size(); ++i) {
        // Отрезок a + t·d, 0 <= t <= 1: каждая сторона рамки сужает участок t.
        const QPointF a = line[i - 1], d = line[i] - a;
        double from = 0, to = 1;
        const double step[] = {-d.x(), d.x(), -d.y(), d.y()};
        const double room[] = {a.x() - box.left(), box.right() - a.x(), a.y() - box.top(), box.bottom() - a.y()};
        for (int k = 0; k < 4; ++k) {
            if (step[k] == 0)
                to = room[k] < 0 ? -1 : to;
            else if (step[k] < 0)
                from = std::max(from, room[k] / step[k]);
            else
                to = std::min(to, room[k] / step[k]);
        }
        if (from > to) {
            flush();
            continue;
        }
        if (from > 0 || part.isEmpty()) {
            flush();
            part << a + from * d;
        }
        part << a + to * d;
        if (to < 1)
            flush();
    }
    flush();
}

/// Деления правой оси: у полного оборота фазы — круглые доли круга.
std::vector<Tick> rightTicks(double lo, double hi, bool degrees, int count)
{
    double step = 0;
    if (degrees && hi - lo > 40)
        for (const double s : {10.0, 30.0, 45.0, 90.0, 180.0, 360.0})
            if (step == 0 && (hi - lo) / s <= std::max(2, count) + 1)
                step = s;
    if (step == 0)
        return ticksOf(lo, hi, false, 1, count);
    std::vector<Tick> out;
    for (double k = std::ceil(lo / step - 1e-9); k * step <= hi + 1e-9 * step; ++k)
        out.push_back({k * step, tickText(k * step, step)});
    return out;
}

/// Значения X идут по порядку: маркер хранит X, а не номер точки.
bool ordered(const std::vector<double> &x)
{
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i] < x[i - 1])
            return false;
    return true;
}

} // namespace

PlotWidget::PlotWidget(QWidget *parent)
    : ChartWidget(parent), m_range(0, 0, 1, 1)
{
}

double PlotWidget::place(Axis a, double v) const
{
    return !log(a) ? v : v > 0 ? std::log10(v) : NAN;
}

double PlotWidget::value(Axis a, double place) const
{
    return log(a) ? std::pow(10.0, place) : place;
}

int PlotWidget::laneCount() const
{
    int n = 0;
    for (int k = 0; m_lanes && k < m_series.size(); ++k)
        n += !curveHidden(k);
    return std::max(1, n);
}

int PlotWidget::laneOf(int curve) const
{
    int n = 0;
    for (int k = 0; m_lanes && k < curve; ++k)
        n += !curveHidden(k);
    return n;
}

QRectF PlotWidget::laneRect(int lane) const
{
    const QRectF r = plotRect();
    const int n = laneCount();
    // Над каждой дорожкой — строка с именем кривой.
    const double gap = m_lanes ? fontMetrics().height() + 4 : 0, h = std::max(4.0, r.height() / n - gap);
    return QRectF(r.left(), r.top() + lane * (h + gap) + gap, r.width(), h);
}

QRectF PlotWidget::laneAt(const QPointF &p) const
{
    const QRectF r = plotRect();
    const int n = laneCount();
    return laneRect(std::clamp(int((p.y() - r.top()) / std::max(1.0, r.height()) * n), 0, n - 1));
}

void PlotWidget::setRightAxis(const QString &name, double lo, double hi)
{
    if (m_rightName == name && m_rightLow == lo && m_rightHigh == hi)
        return;
    m_rightName = name;
    m_rightLow = lo;
    m_rightHigh = hi;
    resetRange();
}

QString PlotWidget::rightUnit() const
{
    return m_rightName.section(QStringLiteral(", "), 1);
}

QString PlotWidget::cursorText(double x, double y) const
{
    const double at = place(Y, y);
    return ChartWidget::cursorText(x, y)
           + (m_rightName.isEmpty() ? QString() : QStringLiteral(";  ") + m_rightName + QStringLiteral(": ") + QString::number(toRight(at), 'g', 5));
}

void PlotWidget::setLanes(bool on)
{
    if (m_lanes == on)
        return;
    m_lanes = on;
    resetRange();
}

void PlotWidget::showX(double lo, double hi)
{
    const double a = place(X, lo), b = place(X, hi);
    if (!(a < b))
        return;
    m_range.setLeft(a);
    m_range.setRight(b);
    m_zoomed = true;
    update();
}

QPointF PlotWidget::screen(double x, double y, int curve) const
{
    const QRectF r = laneRect(laneOf(curve));
    return QPointF(r.left() + (x - m_range.left()) / m_range.width() * r.width(),
                   r.bottom() - (y - m_range.top()) / m_range.height() * r.height());
}

std::pair<double, double> PlotWidget::visible(Axis a) const
{
    return a == X ? std::pair(value(X, m_range.left()), value(X, m_range.right())) : std::pair(value(Y, m_range.top()), value(Y, m_range.bottom()));
}

QRectF PlotWidget::range() const
{
    const auto x = visible(X), y = visible(Y);
    return QRectF(QPointF(x.first, y.first), QPointF(x.second, y.second));
}

QStringList PlotWidget::curveNames() const
{
    QStringList names;
    for (const PlotSeries &s : m_series)
        names << s.name;
    return names;
}

void PlotWidget::setSeries(const QList<PlotSeries> &series, bool keepZoom)
{
    m_series = series;
    if (keepZoom && m_zoomed)
        update();
    else
        resetRange();
    dataChanged();
}

void PlotWidget::resetRange()
{
    double x0 = INFINITY, x1 = -INFINITY, y0 = INFINITY, y1 = -INFINITY, right0 = INFINITY, right1 = -INFINITY;
    // Закреплённый участок X: пределы Y — по тому, что на нём видно.
    double from = -INFINITY, to = INFINITY;
    if (hasLimits(X)) {
        const double lo = place(X, limits(X).first), hi = place(X, limits(X).second);
        if (lo < hi) {
            from = lo;
            to = hi;
        }
    }
    for (int k = 0; k < m_series.size(); ++k) {
        const PlotSeries &s = m_series[k];
        if (curveHidden(k))
            continue;
        for (size_t i = 0; i < std::min(s.x.size(), s.y.size()); ++i) {
            const bool right = isRight(s);
            const double x = place(X, s.x[i]), y = right ? s.y[i] : place(Y, s.y[i]);
            if (!std::isfinite(x) || !std::isfinite(y) || x < from || x > to)
                continue;
            x0 = std::min(x0, x);
            x1 = std::max(x1, x);
            double &low = right ? right0 : y0, &high = right ? right1 : y1;
            low = std::min(low, y);
            high = std::max(high, y);
        }
    }
    if (std::isfinite(from)) {
        x0 = from;
        x1 = to;
    }
    fixRange(x0, x1);
    if (!log(Y)) {
        if (m_keptLow <= m_keptHigh && y0 <= y1) {
            y0 = std::min(y0, m_keptLow);
            y1 = std::max(y1, m_keptHigh);
        }
        if (y1 >= y0 && y1 - y0 < m_smallestSpanY) {
            const double middle = (y0 + y1) / 2;
            y0 = middle - m_smallestSpanY / 2;
            y1 = middle + m_smallestSpanY / 2;
        }
    } else if (y1 - y0 > 12) {
        y0 = y1 - 12;       // двенадцать порядков: ниже — ноль с шумом округления
    }
    fixRange(y0, y1);
    double pad = 0.04 * (y1 - y0);   // кривая не сливается с рамкой
    if (hasLimits(Y)) {
        const double lo = place(Y, limits(Y).first), hi = place(Y, limits(Y).second);
        if (lo < hi) {
            y0 = lo;
            y1 = hi;
            pad = 0;
        }
    }
    m_range = QRectF(x0, y0 - pad, x1 - x0, y1 - y0 + 2 * pad);
    if (m_rightLow < m_rightHigh) {
        right0 = m_rightLow;
        right1 = m_rightHigh;
    }
    fixRange(right0, right1);
    // Поле сверху и снизу у правой оси такое же: кривая не сливается с рамкой.
    const double rightPad = 0.04 * (right1 - right0);
    m_rightScale = m_range.height() / (right1 - right0 + 2 * rightPad);
    m_rightShift = m_range.top() - m_rightScale * (right0 - rightPad);
    m_zoomed = false;
    update();
}

QString PlotWidget::dataAsText() const
{
    QString out;
    size_t rows = 0;
    for (const PlotSeries &s : m_series) {
        out += (out.isEmpty() ? QString() : QStringLiteral("\t")) + axisName(X) + QLatin1Char('\t') + s.name;
        rows = std::max(rows, std::min(s.x.size(), s.y.size()));
    }
    out += QLatin1Char('\n');
    const auto cell = [](const std::vector<double> &v, size_t i, double k) {
        return i < v.size() && std::isfinite(v[i]) ? QString::number(v[i] * k, 'g', 10) : QString();
    };
    for (size_t i = 0; i < rows; ++i) {
        for (int k = 0; k < m_series.size(); ++k)
            out += (k ? QStringLiteral("\t") : QString()) + cell(m_series[k].x, i, factor(X)) + QLatin1Char('\t') + cell(m_series[k].y, i, isRight(m_series[k]) ? 1 : factor(Y));
        out += QLatin1Char('\n');
    }
    return out;
}

QRectF PlotWidget::plotRect() const
{
    return plotRect(legendRows());
}

QRectF PlotWidget::plotRect(int legend) const
{
    const int line = fontMetrics().height();
    const double left = 12 + fontMetrics().horizontalAdvance(QStringLiteral("-0.000000"));
    const double right = m_rightName.isEmpty() ? 16 : 14 + fontMetrics().horizontalAdvance(QStringLiteral("-0.0000"));
    return QRectF(left, 2 * line, width() - left - right, height() - (4 + legend + markerRows()) * line - 8);
}

int PlotWidget::legendRows() const
{
    if (m_lanes)
        return 0;       // имена стоят на дорожках
    int rows = 1;
    double x = 0;
    const double room = plotRect(1).width();
    for (const PlotSeries &s : m_series) {
        const double w = fontMetrics().horizontalAdvance(s.name) + 48;
        if (x > 0 && x + w - 20 > room) {
            ++rows;
            x = 0;
        }
        x += w;
    }
    return rows;
}

QPointF PlotWidget::toValue(const QPointF &p) const
{
    const QRectF r = laneAt(p);
    return QPointF(m_range.left() + (p.x() - r.left()) / r.width() * m_range.width(),
                   m_range.top() + (r.bottom() - p.y()) / r.height() * m_range.height());
}

void PlotWidget::paintChart(QPainter &p)
{
    const ChartLook &look = chartLook();
    p.fillRect(rect(), look.back);
    const QRectF r = plotRect();
    if (r.width() < 10 || r.height() < 10)
        return;
    const int line = fontMetrics().height();
    const auto px = [&](double x) { return r.left() + (x - m_range.left()) / m_range.width() * r.width(); };
    QRectF band = r;    // дорожка кривой, которая рисуется
    const auto py = [&](double y) { return band.bottom() - (y - m_range.top()) / m_range.height() * band.height(); };
    const int bands = laneCount();

    // Сетка и подписи делений.
    for (const Tick &t : ticksOf(m_range.left(), m_range.right(), log(X), factor(X), int(r.width() / 90))) {
        const double x = px(t.place);
        p.setPen(look.grid);
        for (int i = 0; i < bands; ++i)
            p.drawLine(QPointF(x, laneRect(i).top()), QPointF(x, laneRect(i).bottom()));
        p.setPen(look.axes);
        p.drawText(QRectF(x - 60, r.bottom() + 2, 120, line), Qt::AlignCenter, t.text);
    }
    for (int i = 0; i < bands; ++i) {
        band = laneRect(i);
        const int count = bands > 1 ? std::max(2, int(band.height() / 30)) : int(band.height() / 45);
        double last = INFINITY;     // подписи узкой дорожки не должны налезать друг на друга
        for (const Tick &t : ticksOf(m_range.top(), m_range.bottom(), log(Y), factor(Y), count)) {
            const double y = py(t.place);
            p.setPen(look.grid);
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
            if (std::fabs(last - y) < line)
                continue;
            last = y;
            p.setPen(look.axes);
            p.drawText(QRectF(0, y - line / 2.0, r.left() - 6, line), Qt::AlignRight | Qt::AlignVCenter, t.text);
        }
        p.setPen(look.axes);
        p.drawRect(band);
        if (m_rightName.isEmpty())
            continue;
        const auto seen = visibleRight();
        const bool degrees = rightUnit() == QStringLiteral("deg") || rightUnit() == QStringLiteral("град");
        for (const Tick &t : rightTicks(seen.first, seen.second, degrees, count)) {
            const double y = py(m_rightScale * t.place + m_rightShift);
            p.drawLine(QPointF(r.right() - 4, y), QPointF(r.right() + 4, y));
            p.drawText(QRectF(r.right() + 7, y - line / 2.0, width() - r.right() - 7, line), Qt::AlignLeft | Qt::AlignVCenter, t.text);
        }
    }
    p.setPen(look.text);
    p.drawText(QRectF(8, 4, width() - 16, line), Qt::AlignLeft | Qt::AlignVCenter, axisName(Y));
    p.drawText(QRectF(8, 4, width() - 16, line), Qt::AlignRight | Qt::AlignVCenter, m_rightName);
    p.drawText(QRectF(r.left(), r.bottom() + line + 2, r.width(), line), Qt::AlignRight | Qt::AlignVCenter, axisName(X));

    // Кривые. Точки, попавшие в один столбец экрана, заменяются отрезком от меньшей к большей:
    // сигнал из миллиона отсчётов рисуется так же, но без миллиона отрезков.
    p.save();
    p.setClipRect(r);
    p.setRenderHint(QPainter::Antialiasing);
    for (int pass = 0; pass < 2 * m_series.size(); ++pass) {
        // Сначала бледная копия, потом сама кривая.
        const int k = pass / 2;
        const PlotSeries &s = m_series[k];
        const double shift = pass % 2 ? 0 : s.ghost;
        if (curveHidden(k) || (pass % 2 == 0 && s.ghost == 0))
            continue;
        QColor color = shownColor(k);
        if (shift != 0)
            color.setAlphaF(0.55f);
        band = laneRect(laneOf(k));
        p.setClipRect(band);
        p.setPen(QPen(color, look.width, s.dash ? Qt::DashLine : Qt::SolidLine));
        const size_t count = std::min(s.x.size(), s.y.size());
        const bool crowded = s.dots && double(count) > r.width() / 7;   // кружки касаются друг друга
        QPolygonF run;
        double lo = 0, hi = 0, lastY = 0;
        int column = 0;
        const auto closeColumn = [&]() {
            if (hi > lo) {
                run << QPointF(column, py(lo)) << QPointF(column, py(hi)) << QPointF(column, py(lastY));
            }
        };
        const auto flush = [&]() {
            if (run.isEmpty())
                return;
            closeColumn();
            if (run.size() == 1)
                p.drawEllipse(run.first(), 2, 2);
            else if (onPaper())
                drawInside(p, run, band);
            else
                p.drawPolyline(run);
            run.clear();
        };
        for (size_t i = 0; !crowded && i < count; ++i) {
            const double x = place(X, s.x[i] + shift), y = placeY(s, s.y[i]);
            if (!std::isfinite(x) || !std::isfinite(y)) {
                flush();
                continue;
            }
            if (!run.isEmpty() && s.jump > 0 && std::fabs(y - lastY) > s.jump * (isRight(s) ? std::fabs(m_rightScale) : 1))
                flush();
            // Далёкие точки при сильном увеличении прижимаются: целый столбец не должен переполниться.
            const double sxp = std::clamp(px(x), -1e6, 1e6);
            const int c = int(std::floor(sxp));
            if (!run.isEmpty() && c == column) {
                lo = std::min(lo, y);
                hi = std::max(hi, y);
            } else {
                if (!run.isEmpty())
                    closeColumn();
                run << QPointF(sxp, py(y));
                column = c;
                lo = hi = y;
            }
            lastY = y;
        }
        flush();
        if (s.dots && shift == 0) {
            p.setBrush(color);
            const double radius = crowded ? 0.8 : 3;
            for (size_t i = 0; i < count; ++i) {
                const double x = place(X, s.x[i]), y = placeY(s, s.y[i]);
                if (std::isfinite(x) && std::isfinite(y) && m_range.left() <= x && x <= m_range.right())
                    p.drawEllipse(QPointF(px(x), py(y)), radius, radius);
            }
            p.setBrush(Qt::NoBrush);
        }
    }
    p.restore();
    paintTags(p);

    p.save();
    p.setClipRect(r.adjusted(-6, -6, 6, 6));
    drawMarkers(p);
    p.restore();

    if (m_lanes) {
        for (int k = 0; k < m_series.size(); ++k) {
            if (curveHidden(k))
                continue;
            const QRectF b = laneRect(laneOf(k)).translated(0, -line - 2);
            p.setPen(shownColor(k));
            p.drawText(QRectF(b.left(), b.top(), b.width(), line), Qt::AlignLeft | Qt::AlignVCenter, m_series[k].name);
            p.setPen(look.text);
            const double at = b.left() + fontMetrics().horizontalAdvance(m_series[k].name) + 12;
            p.drawText(QRectF(at, b.top(), b.right() - at, line), Qt::AlignLeft | Qt::AlignVCenter, m_series[k].note);
        }
        drawReadings(p, r.left(), r.bottom() + 2 * line + 4, r.width());
        return;
    }

    // Легенда — под осью X, при нехватке места в несколько строк.
    double x = r.left();
    double y = r.bottom() + 2 * line + 4;
    for (int k = 0; k < m_series.size(); ++k) {
        const int w = fontMetrics().horizontalAdvance(m_series[k].name);
        if (x > r.left() && x + w + 28 > r.right()) {
            x = r.left();
            y += line;
        }
        const bool hidden = curveHidden(k);
        p.setPen(QPen(hidden ? look.grid : shownColor(k), m_series[k].dash ? 2 : 3, m_series[k].dash ? Qt::DashLine : Qt::SolidLine));
        p.drawLine(QPointF(x, y + line / 2.0), QPointF(x + 18, y + line / 2.0));
        p.setPen(hidden ? look.axes : look.text);
        p.drawText(QRectF(x + 24, y, w + 4, line), Qt::AlignLeft | Qt::AlignVCenter, m_series[k].name);
        x += w + 48;
    }
    drawReadings(p, r.left(), y + line, r.width());
}

void PlotWidget::paintTags(QPainter &p)
{
    const int line = fontMetrics().height();
    struct Tag
    {
        QPointF at;
        QString text;
        int curve;
    };
    QList<Tag> tags;
    for (int k = 0; k < m_series.size(); ++k) {
        const PlotSeries &s = m_series[k];
        const size_t count = std::min(s.x.size(), s.y.size());
        for (const auto &[i, text] : s.tags) {
            if (curveHidden(k) || i >= count)
                continue;
            const double x = place(X, s.x[i]), y = placeY(s, s.y[i]);
            if (std::isfinite(x) && std::isfinite(y) && m_range.contains(QPointF(x, y)))
                tags << Tag{screen(x, y, k), text, k};
        }
    }
    // Место достаётся сначала высоким точкам: остальные подписи отодвигаются от них.
    std::stable_sort(tags.begin(), tags.end(), [](const Tag &a, const Tag &b) { return a.at.y() < b.at.y(); });
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QList<QRectF> busy;
    for (const Tag &t : tags) {
        p.setPen(shownColor(t.curve));
        p.setBrush(shownColor(t.curve));
        p.drawEllipse(t.at, 3, 3);
        const QRectF band = laneRect(laneOf(t.curve));
        const double w = fontMetrics().horizontalAdvance(t.text) + 4;
        const QPointF corners[] = {{t.at.x() - w / 2, t.at.y() - line - 4}, {t.at.x() + 6, t.at.y() - line / 2.0}, {t.at.x() - w - 6, t.at.y() - line / 2.0},
                                   {t.at.x() - w / 2, t.at.y() - 2 * line - 4}, {t.at.x() + 6, t.at.y() - 1.5 * line}};
        for (const QPointF &c : corners) {
            const QRectF box(c, QSizeF(w, line));
            if (!band.contains(box) || std::any_of(busy.begin(), busy.end(), [&box](const QRectF &b) { return b.intersects(box); }))
                continue;
            busy << box;
            p.setPen(chartLook().text);
            p.drawText(box, Qt::AlignCenter, t.text);
            break;
        }
    }
    p.restore();
}

int PlotWidget::legendAt(const QPointF &at) const
{
    const QRectF r = plotRect();
    const int line = fontMetrics().height();
    for (int k = 0; m_lanes && k < m_series.size(); ++k) {
        const QRectF b = laneRect(laneOf(k));
        if (!curveHidden(k) && QRectF(b.left(), b.top() - line - 4, fontMetrics().horizontalAdvance(m_series[k].name) + 8, line + 4).contains(at))
            return k;
    }
    if (m_lanes)
        return -1;
    double x = r.left(), y = r.bottom() + 2 * line + 4;
    for (int k = 0; k < m_series.size(); ++k) {
        const int w = fontMetrics().horizontalAdvance(m_series[k].name);
        if (x > r.left() && x + w + 28 > r.right()) {
            x = r.left();
            y += line;
        }
        if (QRectF(x, y, w + 28, line).contains(at))
            return k;
        x += w + 48;
    }
    return -1;
}

// --- маркеры ---

int PlotWidget::seriesOf(const ChartMarker &m) const
{
    for (int k = 0; k < m_series.size(); ++k)
        if (!curveHidden(k) && curveKey(m_series[k].name) == m.curve)
            return k;
    return -1;
}

int PlotWidget::indexOf(const PlotSeries &s, double x) const
{
    const size_t n = std::min(s.x.size(), s.y.size());
    if (!ordered(s.x))
        return x >= 0 && x < double(n) && std::isfinite(s.y[size_t(x)]) ? int(x) : -1;
    int best = -1;
    for (size_t i = 0; i < n; ++i)
        if (std::isfinite(s.x[i]) && std::isfinite(s.y[i]) && (best < 0 || std::fabs(s.x[i] - x) < std::fabs(s.x[size_t(best)] - x)))
            best = int(i);
    return best;
}

ChartMarker PlotWidget::markerFor(int curve, size_t index) const
{
    const PlotSeries &s = m_series[curve];
    ChartMarker m;
    m.curve = curveKey(s.name);
    m.x = ordered(s.x) ? s.x[index] : double(index);
    return m;
}

bool PlotWidget::findPoint(const QPointF &at, ChartMarker *m) const
{
    // Ближайшая к указателю точка: расстояние — до линии, как у маркеров главного графика.
    if (!plotRect().contains(at) && m->curve.isEmpty())
        return false;
    // На дорожках ищется кривая той дорожки, на которой указатель.
    QRectF r = laneAt(at);
    std::vector<std::vector<double>> flat;
    std::vector<tmcmark::Curve> curves;
    for (int k = 0; k < m_series.size(); ++k) {
        const PlotSeries &s = m_series[k];
        if (curveHidden(k) || (!m->curve.isEmpty() ? curveKey(s.name) != m->curve : m_lanes && laneRect(laneOf(k)) != r))
            continue;
        if (m_lanes)
            r = laneRect(laneOf(k));
        const size_t n = std::min(s.x.size(), s.y.size());
        std::vector<double> xy(2 * n);
        for (size_t i = 0; i < n; ++i) {
            xy[2 * i] = place(X, s.x[i]);
            xy[2 * i + 1] = placeY(s, s.y[i]);
        }
        flat.push_back(std::move(xy));
        tmcmark::Curve c;
        c.id = k;
        c.count = int(n);
        c.param = s.x.data();
        c.xy = flat.back().data();
        curves.push_back(c);
    }
    tmcmark::Frame f;
    f.xmin = m_range.left();
    f.xmax = m_range.right();
    f.ymin = m_range.top();
    f.ymax = m_range.bottom();
    f.left = r.left();
    f.right = r.right();
    f.top = r.top();
    f.bottom = r.bottom();
    int point = -1;
    const int c = tmcmark::pick(curves, f, std::clamp(at.x(), r.left(), r.right()), std::clamp(at.y(), r.top(), r.bottom()), 1e6, &point);
    if (c < 0 || point < 0)
        return false;
    *m = markerFor(curves[size_t(c)].id, size_t(point));
    return true;
}

bool PlotWidget::findExtreme(int curve, bool maximum, ChartMarker *m) const
{
    if (curve < 0 || curve >= m_series.size() || curveHidden(curve))
        return false;
    const PlotSeries &s = m_series[curve];
    int best = -1;
    for (size_t i = 0; i < std::min(s.x.size(), s.y.size()); ++i) {
        const double x = place(X, s.x[i]);
        if (!std::isfinite(s.y[i]) || !(x >= m_range.left() && x <= m_range.right()))
            continue;
        if (best < 0 || (maximum ? s.y[i] > s.y[size_t(best)] : s.y[i] < s.y[size_t(best)]))
            best = int(i);
    }
    if (best < 0)
        return false;
    *m = markerFor(curve, size_t(best));
    return true;
}

bool PlotWidget::stepPoint(ChartMarker *m, int dx, int) const
{
    const int k = seriesOf(*m);
    if (k < 0 || dx == 0)
        return false;
    const PlotSeries &s = m_series[k];
    const int n = int(std::min(s.x.size(), s.y.size()));
    for (int i = indexOf(s, m->x) + dx; i >= 0 && i < n; i += dx)
        if (std::isfinite(s.x[size_t(i)]) && std::isfinite(s.y[size_t(i)])) {
            const QString q = m->quantity;
            *m = markerFor(k, size_t(i));
            m->quantity = q;
            return true;
        }
    return false;
}

ChartReading PlotWidget::read(const ChartMarker &m) const
{
    ChartReading r;
    const int k = seriesOf(m), i = k < 0 ? -1 : indexOf(m_series[k], m.x);
    if (i < 0)
        return r;
    r.valid = true;
    r.curve = m_series[k].name;
    r.x = m_series[k].x[size_t(i)];
    r.y = m_series[k].y[size_t(i)];
    r.right = isRight(m_series[k]);
    return r;
}

bool PlotWidget::markerPoint(const ChartMarker &m, QPointF *at) const
{
    const ChartReading r = read(m);
    const double x = place(X, r.x), y = r.right ? m_rightScale * r.y + m_rightShift : place(Y, r.y);
    if (!r.valid || !std::isfinite(x) || !std::isfinite(y) || x < m_range.left() || x > m_range.right())
        return false;
    // Точка за пределами Y стоит на краю, как и сама кривая.
    *at = screen(x, std::clamp(y, m_range.top(), m_range.bottom()), seriesOf(m));
    return true;
}

// --- мышь ---

void PlotWidget::mousePressEvent(QMouseEvent *e)
{
    if (!pressed(e))
        ChartWidget::mousePressEvent(e);
}

void PlotWidget::mouseMoveEvent(QMouseEvent *e)
{
    moved(e);
    if (plotRect().contains(e->position())) {
        const QPointF v = toValue(e->position());
        emit cursorMoved(value(X, v.x()), value(Y, v.y()));
    }
}

void PlotWidget::wheelEvent(QWheelEvent *e)
{
    const QPoint d = e->angleDelta();
    const double turn = d.y() ? d.y() : d.x();   // с Shift некоторые мыши крутят по горизонтали
    if (turn == 0 || !plotRect().contains(e->position()))
        return;
    const double k = std::pow(0.8, turn / 120.0);
    const QPointF c = toValue(e->position());
    const bool onlyX = e->modifiers() & Qt::ControlModifier, onlyY = e->modifiers() & Qt::ShiftModifier;
    QRectF n = m_range;
    if (!onlyY) {
        n.setLeft(c.x() - (c.x() - m_range.left()) * k);
        n.setWidth(m_range.width() * k);
    }
    if (!onlyX) {
        n.setTop(c.y() - (c.y() - m_range.top()) * k);
        n.setHeight(m_range.height() * k);
    }
    // Дальше предела точности числа деления оси сливаются — увеличивать нечего.
    if (n.width() > 1e-9 * std::fabs(c.x()) && n.height() > 1e-9 * std::fabs(c.y()) && n.width() < 1e12 && n.height() < 1e12) {
        m_range = n;
        m_zoomed = true;
    }
    e->accept();
    update();
    emit optionsChanged();
}

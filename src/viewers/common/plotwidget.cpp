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

#include "theme.h"

namespace {

/// @brief Подбирает круглый шаг делений оси: 1, 2 или 5 на степень десяти.
/// @param[in] span   длина видимого участка оси
/// @param[in] count  желаемое число делений
/// @return Шаг в единицах оси; 0 — участок вырожден.
double tickStep(double span, int count)
{
    if (!(span > 0) || !std::isfinite(span))
        return 0;
    const double raw = span / std::max(1, count);
    const double power = std::pow(10.0, std::floor(std::log10(raw)));
    const double m = raw / power;
    return (m < 1.5 ? 1 : m < 3.5 ? 2 : m < 7.5 ? 5 : 10) * power;
}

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

} // namespace

PlotWidget::PlotWidget(QWidget *parent)
    : QWidget(parent), m_range(0, 0, 1, 1)
{
    setMouseTracking(true);
}

void PlotWidget::setAxisNames(const QString &x, const QString &y)
{
    m_xName = x;
    m_yName = y;
    update();
}

void PlotWidget::setSeries(const QList<PlotSeries> &series, bool keepZoom)
{
    m_series = series;
    if (keepZoom && m_zoomed)
        update();
    else
        resetRange();
}

void PlotWidget::resetRange()
{
    double x0 = INFINITY, x1 = -INFINITY, y0 = INFINITY, y1 = -INFINITY;
    for (const PlotSeries &s : m_series) {
        for (size_t i = 0; i < std::min(s.x.size(), s.y.size()); ++i) {
            if (!std::isfinite(s.x[i]) || !std::isfinite(s.y[i]))
                continue;
            x0 = std::min(x0, s.x[i]);
            x1 = std::max(x1, s.x[i]);
            y0 = std::min(y0, s.y[i]);
            y1 = std::max(y1, s.y[i]);
        }
    }
    fixRange(x0, x1);
    if (m_keptLow <= m_keptHigh && y0 <= y1) {
        y0 = std::min(y0, m_keptLow);
        y1 = std::max(y1, m_keptHigh);
    }
    if (y1 >= y0 && y1 - y0 < m_smallestSpanY) {
        const double middle = (y0 + y1) / 2;
        y0 = middle - m_smallestSpanY / 2;
        y1 = middle + m_smallestSpanY / 2;
    }
    fixRange(y0, y1);
    const double pad = 0.04 * (y1 - y0);   // кривая не сливается с рамкой
    m_range = QRectF(x0, y0 - pad, x1 - x0, y1 - y0 + 2 * pad);
    m_zoomed = false;
    update();
}

QString PlotWidget::dataAsText() const
{
    QString out;
    size_t rows = 0;
    for (const PlotSeries &s : m_series) {
        out += (out.isEmpty() ? QString() : QStringLiteral("\t")) + m_xName + QLatin1Char('\t') + s.name;
        rows = std::max(rows, std::min(s.x.size(), s.y.size()));
    }
    out += QLatin1Char('\n');
    const auto cell = [](const std::vector<double> &v, size_t i) {
        return i < v.size() && std::isfinite(v[i]) ? QString::number(v[i], 'g', 10) : QString();
    };
    for (size_t i = 0; i < rows; ++i) {
        for (int k = 0; k < m_series.size(); ++k)
            out += (k ? QStringLiteral("\t") : QString()) + cell(m_series[k].x, i) + QLatin1Char('\t') + cell(m_series[k].y, i);
        out += QLatin1Char('\n');
    }
    return out;
}

QRectF PlotWidget::plotRect() const
{
    const int line = fontMetrics().height();
    const double left = 12 + fontMetrics().horizontalAdvance(QStringLiteral("-0.000000"));
    return QRectF(left, 2 * line, width() - left - 16, height() - (4 + legendRows()) * line - 8);
}

int PlotWidget::legendRows() const
{
    int rows = 1;
    double x = 0;
    const double room = width() - 28 - fontMetrics().horizontalAdvance(QStringLiteral("-0.000000"));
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
    const QRectF r = plotRect();
    return QPointF(m_range.left() + (p.x() - r.left()) / r.width() * m_range.width(),
                   m_range.top() + (r.bottom() - p.y()) / r.height() * m_range.height());
}

void PlotWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), theme::surface());
    const QRectF r = plotRect();
    if (r.width() < 10 || r.height() < 10)
        return;
    const int line = fontMetrics().height();
    const auto px = [&](double x) { return r.left() + (x - m_range.left()) / m_range.width() * r.width(); };
    const auto py = [&](double y) { return r.bottom() - (y - m_range.top()) / m_range.height() * r.height(); };

    // Сетка и подписи делений.
    const double sx = tickStep(m_range.width(), int(r.width() / 90));
    const double sy = tickStep(m_range.height(), int(r.height() / 45));
    if (sx > 0) {
        for (double k = std::ceil(m_range.left() / sx); k * sx <= m_range.right(); ++k) {
            const double x = px(k * sx);
            p.setPen(theme::line());
            p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
            p.setPen(theme::textDim());
            p.drawText(QRectF(x - 60, r.bottom() + 2, 120, line), Qt::AlignCenter, tickText(k * sx, sx));
        }
    }
    if (sy > 0) {
        for (double k = std::ceil(m_range.top() / sy); k * sy <= m_range.bottom(); ++k) {
            const double y = py(k * sy);
            p.setPen(theme::line());
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
            p.setPen(theme::textDim());
            p.drawText(QRectF(0, y - line / 2.0, r.left() - 6, line), Qt::AlignRight | Qt::AlignVCenter, tickText(k * sy, sy));
        }
    }
    p.setPen(theme::textDim());
    p.drawRect(r);
    p.setPen(theme::text());
    p.drawText(QRectF(8, 4, width() - 16, line), Qt::AlignLeft | Qt::AlignVCenter, m_yName);
    p.drawText(QRectF(r.left(), r.bottom() + line + 2, r.width(), line), Qt::AlignRight | Qt::AlignVCenter, m_xName);

    // Кривые. Точки, попавшие в один столбец экрана, заменяются отрезком от меньшей к большей:
    // сигнал из миллиона отсчётов рисуется так же, но без миллиона отрезков.
    p.save();
    p.setClipRect(r);
    p.setRenderHint(QPainter::Antialiasing);
    for (const PlotSeries &s : m_series) {
        p.setPen(QPen(s.color, 1.6));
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
            else
                p.drawPolyline(run);
            run.clear();
        };
        for (size_t i = 0; !crowded && i < count; ++i) {
            const double x = s.x[i], y = s.y[i];
            if (!std::isfinite(x) || !std::isfinite(y)) {
                flush();
                continue;
            }
            if (!run.isEmpty() && s.jump > 0 && std::fabs(y - lastY) > s.jump)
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
        if (s.dots) {
            p.setBrush(s.color);
            const double radius = crowded ? 0.8 : 3;
            for (size_t i = 0; i < count; ++i)
                if (std::isfinite(s.x[i]) && std::isfinite(s.y[i]) && m_range.left() <= s.x[i] && s.x[i] <= m_range.right())
                    p.drawEllipse(QPointF(px(s.x[i]), py(s.y[i])), radius, radius);
            p.setBrush(Qt::NoBrush);
        }
    }
    p.restore();

    // Легенда — под осью X, при нехватке места в несколько строк.
    double x = r.left();
    double y = r.bottom() + 2 * line + 4;
    for (const PlotSeries &s : m_series) {
        const int w = fontMetrics().horizontalAdvance(s.name);
        if (x > r.left() && x + w + 28 > r.right()) {
            x = r.left();
            y += line;
        }
        p.setPen(QPen(s.color, 3));
        p.drawLine(QPointF(x, y + line / 2.0), QPointF(x + 18, y + line / 2.0));
        p.setPen(theme::text());
        p.drawText(QRectF(x + 24, y, w + 4, line), Qt::AlignLeft | Qt::AlignVCenter, s.name);
        x += w + 48;
    }
}

void PlotWidget::mouseMoveEvent(QMouseEvent *e)
{
    if (plotRect().contains(e->position())) {
        const QPointF v = toValue(e->position());
        emit cursorMoved(v.x(), v.y());
    }
}

void PlotWidget::mouseDoubleClickEvent(QMouseEvent *)
{
    resetRange();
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
}

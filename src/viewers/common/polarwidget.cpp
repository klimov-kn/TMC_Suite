// Полярная диаграмма — описание в polarwidget.h.
/// @file polarwidget.cpp
/// @brief Масштаб и сетка полярной диаграммы.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `polarwidget.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#polar
#include "polarwidget.h"

#include <QPainter>

#include <algorithm>
#include <cmath>
#include <utility>

#include "i18n/tmci18n.h"
#include "theme.h"
#include "skin/tmcskin.h"

namespace {

constexpr double kRad = 3.14159265358979323846 / 180;   ///< Градус, радианы.

/// @brief Выбирает круглый шаг окружностей.
/// @param[in] least  наименьший шаг, при котором подписи не сливаются
/// @return 1, 2 или 5, умноженное на степень десяти.
double roundStep(double least)
{
    const double power = std::pow(10.0, std::floor(std::log10(least)));
    for (const double k : {1.0, 2.0, 5.0})
        if (k * power >= least * (1 - 1e-9))
            return k * power;
    return 10 * power;
}

} // namespace

void PolarWidget::setPatterns(const QList<PolarPattern> &patterns)
{
    m_patterns = patterns;
    findLobes();
    rebuild();
}

void PolarWidget::setScale(bool decibels, double range)
{
    m_decibels = decibels;
    m_range = std::max(1.0, range);
    rebuild();
}

void PolarWidget::setRim(double rim)
{
    m_rim = rim;
    update();
}

void PolarWidget::setLevel(double db)
{
    m_level = db;
    findLobes();
    update();
}

void PolarWidget::findLobes()
{
    m_lobes.clear();
    if (m_level < 0)
        for (const PolarPattern &f : m_patterns)
            m_lobes.push_back(tmclobe::analyse(f.angle, f.value, m_level));
}

void PolarWidget::setOrientation(double zero, bool clockwise)
{
    m_zero = zero;
    m_clockwise = clockwise;
    rebuild();
}

void PolarWidget::setBackdrop(std::function<void(QPainter &, const QPointF &, double, bool)> paint)
{
    m_backdrop = std::move(paint);
    update();
}

RoundWidget::Complex PolarWidget::rimPoint(double angle) const
{
    return std::polar(1.0, (m_zero + (m_clockwise ? -angle : angle)) * kRad);
}

double PolarWidget::angleAt(Complex z) const
{
    const double turned = std::remainder((std::arg(z) / kRad - m_zero) * (m_clockwise ? -1 : 1), 360);
    return !m_signed && turned < 0 ? turned + 360 : turned;
}

double PolarWidget::radiusOf(double value) const
{
    if (std::isnan(value))
        return value;
    const double v = std::fabs(value);
    return m_decibels ? std::max(0.0, 1 + 20 * std::log10(std::max(v, 1e-300)) / m_range) : v;
}

double PolarWidget::valueOf(double radius) const
{
    return m_decibels ? std::pow(10.0, (radius - 1) * m_range / 20) : radius;
}

void PolarWidget::rebuild()
{
    QList<RoundCurve> curves;
    m_signed = false;
    for (const PolarPattern &f : m_patterns) {
        RoundCurve c;
        c.id = f.id;
        c.name = f.name;
        c.color = f.color;
        const size_t n = std::min(f.angle.size(), f.value.size());
        for (size_t i = 0; i < n; ++i) {
            const double r = radiusOf(f.value[i]);
            c.param.push_back(f.angle[i]);
            c.point.push_back(std::isfinite(r) && std::isfinite(f.angle[i]) ? r * rimPoint(f.angle[i]) : Complex(std::nan(""), 0));
            m_signed = m_signed || f.angle[i] < -1e-9;
        }
        // Сетка полного круга без повторённой точки: кривая замыкается.
        if (n > 2) {
            const double gap = f.angle.front() + 360 - f.angle[n - 1], step = f.angle[1] - f.angle[0];
            if (gap > 1e-6 && gap < 1.5 * step) {
                c.param.push_back(f.angle.front() + 360);
                c.point.push_back(c.point.front());
            }
        }
        curves << c;
    }
    setCurves(curves);
}

void PolarWidget::paintGrid(QPainter &p, const Canvas &c) const
{
    const QFontMetricsF fm(p.font(), p.device());
    const double line = fm.height();
    const QColor grid = c.paper ? QColor(185, 185, 185) : tmcskin::color(0x3a4a66);
    const QPointF zero = c.at(0);

    // Лучи через 30°, у крупной диаграммы — через 10°.
    const int step = c.radius > 1200 ? 10 : 30;
    p.setPen(QPen(grid, 1));
    for (int a = 0; a < 360; a += step)
        p.drawLine(zero, c.at(rimPoint(a)));

    // Окружности. Подписи — вдоль луча 90° + половина шага: там нет линии луча.
    const double rim = std::isnan(m_rim) ? (m_decibels ? 0 : 1) : m_rim;
    const double full = m_decibels ? m_range : rim, ring = roundStep(1.9 * line / c.radius * full);
    const double along = 90 + step / 2.0;
    std::vector<std::pair<QPointF, QString>> labels;
    for (int k = m_decibels ? 1 : 0; k * ring < full * (1 - 1e-9); ++k) {
        // Линейные подписи — круглые числа от центра, децибелы — от внешней окружности.
        const double r = m_decibels ? 1 - k * ring / full : k * ring / full;
        if (!m_decibels && k == 0)
            continue;   // внешняя окружность рисуется отдельно
        p.drawEllipse(zero, r * c.radius, r * c.radius);
        if (r * c.radius > line)
            labels.emplace_back(c.at(r * rimPoint(along)), QString::number(m_decibels ? rim - k * ring : k * ring, 'g', 4));
    }
    p.setPen(QPen(c.dim, 1.2));
    p.drawEllipse(zero, c.radius, c.radius);
    labels.emplace_back(c.at(rimPoint(along)), QString::number(rim, 'g', 4));
    for (const auto &[at, text] : labels) {
        const double w = fm.horizontalAdvance(text) + 4;
        const QRectF box(at.x() - w / 2, at.y() - line / 2, w, line);
        p.fillRect(box, c.paper ? QColor(Qt::white) : chartLook().back);
        p.drawText(box, Qt::AlignCenter, text);
    }
    for (int a = 0; a < 360; a += step) {
        const QString text = QString::number(m_signed && a > 180 ? a - 360 : a) + QChar(0x00B0);
        const double w = fm.horizontalAdvance(text) + 2;
        const Complex rimAt = rimPoint(a);
        const QPointF q = c.at(rimAt) + QPointF(rimAt.real() * (w / 2 + 3), -rimAt.imag() * (line / 2 + 1));
        p.drawText(QRectF(q.x() - w / 2, q.y() - line / 2, w, line), Qt::AlignCenter, text);
    }

    if (m_marks && m_level < 0) {
        const double r = radiusOf(std::pow(10.0, m_level / 20)) * c.radius;
        p.setPen(QPen(c.paper ? tmcskin::origin(theme::warn()).darker(140) : theme::warn(), 1.4, Qt::DashLine));
        p.drawEllipse(zero, r, r);
        if (r > 2 * line) {
            const QString text = QString::number(m_level, 'g', 4) + tmci18n::tr(" дБ", " dB");
            const double w = fm.horizontalAdvance(text) + 6;
            const QPointF at = c.at(r / c.radius * rimPoint(along + 180));
            const QRectF box(at.x() - w / 2, at.y() - line / 2, w, line);
            p.fillRect(box, c.paper ? QColor(Qt::white) : chartLook().back);
            p.drawText(box, Qt::AlignCenter, text);
        }
    }
    if (m_backdrop)
        m_backdrop(p, zero, c.radius, c.paper);
}

void PolarWidget::paintOver(QPainter &p, const Canvas &c) const
{
    const double ring = radiusOf(std::pow(10.0, m_level / 20));
    if (!m_marks || !(m_level < 0) || !(ring > 0))
        return;
    const QFontMetricsF fm(p.font(), p.device());
    const QColor back = c.paper ? QColor(Qt::white) : chartLook().back;
    QList<QRectF> taken;
    for (size_t k = 0; k < m_lobes.size(); ++k) {
        if (curveHidden(int(k)))
            continue;
        const QColor color = c.paper ? tmcskin::origin(shownColor(int(k))).darker(150) : shownColor(int(k));
        const tmclobe::Report &r = m_lobes[k];
        for (const tmclobe::Lobe &l : r.main) {
            if (std::isnan(l.low) || std::isnan(l.high) || l.openLow || l.openHigh)
                continue;
            // Лучи к границам и дуга между ними.
            QColor thin = color;
            thin.setAlphaF(0.6f);
            p.setPen(QPen(thin, 1, Qt::DotLine));
            for (const double a : {l.low, l.high})
                p.drawLine(c.at(0), c.at(ring * rimPoint(a)));
            QPolygonF arc;
            for (int i = 0; i <= 60; ++i)
                arc << c.at(ring * rimPoint(l.low + (l.high - l.low) * i / 60));
            p.setPen(QPen(color, 2.6));
            p.drawPolyline(arc);

            // Число — у границы снаружи кольца, на первом свободном месте.
            const double width = l.high - l.low;
            const QString text = QString::number(width, 'f', width < 10 ? 2 : 1) + QChar(0x00B0);
            const double w = fm.horizontalAdvance(text) + 8, h = fm.height();
            bool placed = false;
            for (int turn = 0; turn < 48 && !placed; ++turn) {
                const double aside = 4 + 4 * (turn / 2), angle = turn % 2 ? l.low - aside : l.high + aside;
                const Complex rim = rimPoint(angle);
                const QPointF at = c.at((ring + 0.03) * rim) + QPointF(rim.real() * w / 2, -rim.imag() * h / 2);
                const QRectF box(at.x() - w / 2, at.y() - h / 2, w, h);
                if (std::any_of(taken.begin(), taken.end(), [&](const QRectF &t) { return t.intersects(box); }))
                    continue;
                p.fillRect(box, back);
                p.setPen(color);
                p.drawText(box, Qt::AlignCenter, text);
                taken << box.adjusted(-2, -1, 2, 1);
                placed = true;
            }
        }
        p.setPen(QPen(back, 1));
        p.setBrush(color);
        for (const double a : r.crossings)
            p.drawEllipse(c.at(ring * rimPoint(a)), 4, 4);
        p.setBrush(Qt::NoBrush);
    }
}

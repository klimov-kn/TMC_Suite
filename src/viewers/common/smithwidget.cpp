// Круговая диаграмма — описание в smithwidget.h.
/// @file smithwidget.cpp
/// @brief Рисование сетки диаграммы Смита.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `smithwidget.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#include "smithwidget.h"

#include <QPainter>

#include <algorithm>
#include <cmath>

#include "theme.h"
#include "skin/tmcskin.h"

using tmcsmith::Complex;

namespace {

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

} // namespace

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

void SmithWidget::paintGrid(QPainter &p, const Canvas &canvas) const
{
    const QFontMetricsF fm(p.font(), p.device());
    const double line = fm.height(), radius = canvas.radius;
    const bool paper = canvas.paper;
    const QColor dim = canvas.dim;
    const QColor gridZ = paper ? QColor(185, 185, 185) : tmcskin::color(0x3a4a66);
    const QColor gridY = paper ? QColor(150, 190, 165) : tmcskin::color(0x2f6257);
    const QColor labelY = paper ? QColor(60, 120, 85) : tmcskin::color(0x6fb8a4);
    const auto at = [&canvas](Complex g) { return canvas.at(g); };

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
        p.setPen(QPen(paper ? tmcskin::origin(theme::warn()).darker(140) : theme::warn(), 1.4, Qt::DashLine));
        p.drawEllipse(at(0), r, r);
    }
}

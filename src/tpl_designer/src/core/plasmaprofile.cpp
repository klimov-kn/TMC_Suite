/// @file plasmaprofile.cpp
/// @brief Запись профилей концентрации формулами (`profileFormula`).
/// @see https://www.tamic.ru/docs/theory/plasma.html
#include "plasmaprofile.h"

#include "expr.h"

#include "emitter.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tpl {
namespace {

/// @brief Координата относительно точки: «x», «(x-12.5)», «(x+3.0)».
/// @param[in] name   имя переменной
/// @param[in] shift  координата точки в системе формулы, мм
/// @return Выражение; скобки — если есть сдвиг
QString from(const QString &name, double shift)
{
    if (std::fabs(shift) < 1e-9)
        return name;
    return QStringLiteral("(%1%2%3)").arg(name, shift > 0 ? QStringLiteral("-") : QStringLiteral("+"),
                                          formatNumber(std::fabs(shift)));
}

} // namespace

double profileFloor(double peak) { return peak * 1e-6; }

bool profileHasWidth(ProfileKind kind)
{
    return kind == ProfileKind::Gaussian || kind == ProfileKind::EpsteinStep || kind == ProfileKind::EpsteinLayer;
}

bool profileSymmetric(ProfileKind kind)
{
    return kind == ProfileKind::Parabolic || kind == ProfileKind::Gaussian || kind == ProfileKind::EpsteinLayer;
}

QString profileFormula(const DensityProfile &p, const Shape &s)
{
    double xLo = 0, xHi = 0, yLo = 0, yHi = 0;
    s.bounds(&xLo, &xHi, &yLo, &yHi);
    const QPointF o = plasmaOrigin(s);
    const bool circle = s.kind == ShapeKind::Circle;
    const QPointF c = circle ? s.center : QPointF((xLo + xHi) / 2, (yLo + yHi) / 2);

    // u — координата от середины перехода, растёт к максимуму; half — половина пути.
    QString u;
    double half = 0;
    double sign = p.reversed && !profileSymmetric(p.kind) ? -1.0 : 1.0;
    if (p.axis == ProfileAxis::Radius) {
        const double inner = circle ? s.rMin : 0.0;
        const double outer = circle ? s.rMax : std::hypot(xHi - xLo, yHi - yLo) / 2;
        const QString dx = from(QStringLiteral("x"), c.x() - o.x()), dy = from(QStringLiteral("y"), c.y() - o.y());
        const QString r = c == o ? QStringLiteral("r") : QStringLiteral("sqrt(%1*%1+%2*%2)").arg(dx, dy);
        if (profileSymmetric(p.kind)) {
            // Середина симметричного профиля — центр фигуры, а не середина кольца.
            u = r;
            half = outer;
        } else {
            u = from(r, (inner + outer) / 2);
            half = (outer - inner) / 2;
            sign = -sign; // по умолчанию максимум в центре
        }
    } else {
        const bool x = p.axis == ProfileAxis::X;
        u = from(x ? QStringLiteral("x") : QStringLiteral("y"), x ? c.x() - o.x() : c.y() - o.y());
        half = (x ? xHi - xLo : yHi - yLo) / 2;
    }
    if (!(p.peak > 0) || !(half > 0))
        return {};

    const double edge = std::max(p.edge, profileFloor(p.peak));
    const double rise = p.peak - edge;
    const double w = p.width > 0 ? p.width : half / 2;
    const auto num = [](double v) { return formatNumber(v); };
    // Число со знаком: «+3.5» или «-3.5» — вычитание отрицательного числа ядру не показываем.
    const auto term = [&](double v) { return (v < 0 ? QStringLiteral("-") : QStringLiteral("+")) + num(std::fabs(v)); };

    switch (p.kind) {
    case ProfileKind::Linear:
        return num(edge + rise / 2) + term(sign * rise / 2 / half) + QStringLiteral("*") + u;
    case ProfileKind::Parabolic:
        return num(p.peak) + term(-rise / (half * half)) + QStringLiteral("*%1*%1").arg(u);
    case ProfileKind::Exponential: {
        const double k = std::log(p.peak / edge) / 2;
        return num(std::sqrt(p.peak * edge)) + QStringLiteral("*exp(%1*%2)").arg(
            sign * k < 0 ? QStringLiteral("(-%1)").arg(num(std::fabs(k / half))) : num(std::fabs(k / half)), u);
    }
    case ProfileKind::Gaussian:
        return num(edge) + term(rise) + QStringLiteral("*exp(-(%1*%1)/%2)").arg(u, num(w * w));
    case ProfileKind::EpsteinStep:
        return num(edge) + term(rise) + QStringLiteral("/(1+exp(%1%2/%3))").arg(
            sign > 0 ? QStringLiteral("-") : QString(), u, num(w));
    case ProfileKind::EpsteinLayer:
        return num(edge) + term(rise) + QStringLiteral("/(cosh(%1/%2)*cosh(%1/%2))").arg(u, num(w));
    }
    return {};
}

double plasmaPeak(const Shape &s, double number, const QString &formula)
{
    if (formula.trimmed().isEmpty())
        return number;
    const ExprProgram prog = ExprProgram::compile(formula);
    const QPointF shift = s.epsOrigin() - plasmaOrigin(s);
    double best = std::numeric_limits<double>::quiet_NaN();
    if (prog.valid())
        for (const QPointF &p : epsSamplePoints(s)) {
            const double v = prog.evalEps(p.x() + shift.x(), p.y() + shift.y()).value_or(std::numeric_limits<double>::quiet_NaN());
            if (std::isfinite(v) && !(std::fabs(v) <= std::fabs(best)))
                best = v;
        }
    return best;
}

} // namespace tpl

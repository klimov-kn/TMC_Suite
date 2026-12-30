/// @file chartdata.h
/// @brief Общее для построителей графиков MFC: имена кривых, выбор из списка, строки таблиц.
#pragma once

#include "chartwindow.h"
#include "curveerror.h"
#include "curvelabel.h"
#include "docstamp.h"
#include "phasetools.h"
#include "programtext.h"

#include "i18n/tmci18n.h"

#include <cmath>
#include <complex>

namespace tmcchart {

using tmci18n::tr;
using Values = std::vector<double>;
using Complex = std::complex<double>;
inline constexpr double kPi = 3.14159265358979323846;

/// @brief Имя кривой документа, как в подписи графика.
template <class Doc>
QString curveName(const Doc &doc, int i)
{
    const char *label = doc.psGraph[i].szGrapPodp;
    if (tmclabel::isError(label))
        return tmcerr::brief(tmcui::fromProgram(label));
    const QString text = tmcui::fromProgram(label).trimmed();
    return (text.isEmpty() ? QString::number(i + 1) : text) + tmcui::fromProgram(tmclabel::suffix(doc, i).c_str());
}

inline Option choice(const QString &name, const QStringList &items, int value = 0, const char *key = nullptr) { return { name, items, double(value), key }; }
inline Option value(const QString &name, double v, const char *key = nullptr) { return { name, {}, v, key }; }

/// @brief Обновляет список; выбранная строка остаётся выбранной под новым номером.
/// @return номер строки; -1 — список пуст
inline int pick(Option &o, const QStringList &items)
{
    const QString was = o.items.value(o.index());
    o.items = items.isEmpty() ? QStringList(QString("-")) : items;
    const int k = o.items.indexOf(was);
    o.value = k >= 0 ? k : qMin(o.index(), o.items.size() - 1);
    return items.isEmpty() ? -1 : o.index();
}

inline Series line(const QString &name, COLORREF c, const Values &x, const Values &y)
{
    Series s;
    s.name = name;
    s.color = c;
    s.x = x;
    s.y = y;
    return s;
}
inline double decibels(double v) { return v > 0 ? 20 * std::log10(v) : kNone; }
inline Values scaled(Values v, double k) { for (double &x : v) x *= k; return v; }
inline double largest(const Values &v) { double m = 0; for (const double x : v) if (std::fabs(x) > m) m = std::fabs(x); return m; }
/// @brief Разрывает линию там, где фаза перескакивает через край оборота.
inline void breakJumps(Series &s, double jump)
{
    Values x, y;
    for (size_t i = 0; i < s.y.size(); ++i) {
        if (i && std::fabs(s.y[i] - s.y[i - 1]) > jump) { x.push_back(s.x[i]); y.push_back(kNone); }
        x.push_back(s.x[i]);
        y.push_back(s.y[i]);
    }
    s.x = x;
    s.y = y;
}
inline Chart nothing(const QString &why) { Chart c; c.note = why; return c; }
inline QString frequencyName() { return tr("Частота, ГГц", "Frequency, GHz"); }
inline QString angleName() { return tr("Угол, град", "Angle, deg"); }
inline QString timeName() { return tr("Время, нс", "Time, ns"); }

/// @brief Сетка полярного графика: кольца и лучи через 30°.
/// @param[in] rings  подписи колец от внутреннего к внешнему; радиус внешнего — 1
inline void polarGrid(Chart &c, const QStringList &rings)
{
    c.round = true;
    for (int k = 1; k <= rings.size(); ++k) {
        Series s;
        s.grid = true;
        const double r = double(k) / rings.size();
        for (int a = 0; a <= 360; a += 3) { s.x.push_back(r * std::cos(a * kPi / 180)); s.y.push_back(r * std::sin(a * kPi / 180)); }
        c.series.push_back(s);
        c.labels.push_back({ 0, r, rings[k - 1] });
    }
    for (int a = 0; a < 360; a += 30) {
        Series s;
        s.grid = true;
        const double x = std::cos(a * kPi / 180), y = std::sin(a * kPi / 180);
        s.x = { 0, x };
        s.y = { 0, y };
        c.series.push_back(s);
        c.labels.push_back({ x * 1.03, y * 1.03, QString::number(a) + QString("°") });
    }
}

/// @brief Полярная кривая: угол в градусах, значение — доля радиуса 0…1.
inline Series polar(const QString &name, COLORREF color, const Values &angle, const Values &part)
{
    Series s;
    s.name = name;
    s.color = color;
    s.param = angle;
    for (size_t i = 0; i < angle.size(); ++i) {
        s.x.push_back(part[i] * std::cos(angle[i] * kPi / 180));
        s.y.push_back(part[i] * std::sin(angle[i] * kPi / 180));
    }
    return s;
}

} // namespace tmcchart

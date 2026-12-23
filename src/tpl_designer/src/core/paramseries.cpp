/// @file paramseries.cpp
/// @brief Реализация `paramseries.h`.
#include "paramseries.h"

#include "emitter.h"
#include "lang.h"
#include "plasmaprofile.h"

#include <algorithm>
#include <cmath>

namespace tpl {

namespace {

/// Больше вариантов за раз — опечатка в числе значений.
constexpr int kMost = 60;

const char *key(SeriesParam what)
{
    switch (what) {
    case SeriesParam::N:   return "N";
    case SeriesParam::Nu:  return "nu";
    case SeriesParam::B:   return "B";
    case SeriesParam::Eps: return "eps";
    }
    return "";
}

/// Тег файла: «N3p5e17». Точки и плюсы в именах файлов не нужны.
QString tagOf(SeriesParam what, double v)
{
    QString t = QString::number(v, 'g', 4);
    t.remove(QLatin1Char('+')).replace(QLatin1Char('.'), QLatin1Char('p')).replace(QLatin1Char('-'), QLatin1Char('m'));
    return QLatin1String(key(what)) + t;
}

/// Число или формула с новым наибольшим значением.
void scale(double *number, QString *formula, double peak, double v)
{
    if (formula->trimmed().isEmpty())
        *number = v;
    else
        *formula = QStringLiteral("%1*(%2)").arg(formatNumber(v / peak), *formula);
}

} // namespace

bool seriesApplies(const Shape &s, SeriesParam what)
{
    const Plasma &p = s.plasma;
    switch (what) {
    case SeriesParam::N:   return p.hasN && p.nFile.trimmed().isEmpty() && seriesValue(s, what) > 0;
    case SeriesParam::Nu:  return p.hasN && p.nFile.trimmed().isEmpty();
    case SeriesParam::B:   return p.hasB && p.bFile.trimmed().isEmpty() && std::fabs(seriesValue(s, what)) > 0;
    case SeriesParam::Eps: return s.material == Material::Dielectric && !p.any() && !s.hasEpsProfile() && !hasEpsTable(s);
    }
    return false;
}

double seriesValue(const Shape &s, SeriesParam what)
{
    const Plasma &p = s.plasma;
    switch (what) {
    case SeriesParam::N:   return plasmaPeak(s, p.n, p.nFormula);
    case SeriesParam::Nu:  return p.hasNu ? p.nu : 0;
    case SeriesParam::B:   return plasmaPeak(s, p.b, p.bFormula);
    case SeriesParam::Eps: return s.eps;
    }
    return 0;
}

QVector<double> seriesValues(double from, double to, int count, bool logarithmic)
{
    if (count < 2 || count > kMost || !std::isfinite(from) || !std::isfinite(to) || from == to || (logarithmic && !(from > 0 && to > 0)))
        return {};
    QVector<double> out;
    for (int i = 0; i < count; ++i) {
        const double t = double(i) / (count - 1);
        const double v = QString::number(logarithmic ? from * std::pow(to / from, t) : from + (to - from) * t, 'g', 4).toDouble();
        if (!out.contains(v))
            out << v;
    }
    return out;
}

QString addSeries(Project *p, int shapeId, SeriesParam what, const QVector<double> &values)
{
    const auto it = std::find_if(p->shapes.begin(), p->shapes.end(), [shapeId](const Shape &s) { return s.id == shapeId; });
    if (it == p->shapes.end() || !seriesApplies(*it, what))
        return tr("у фигуры нет такой величины", "the shape does not have this quantity");
    if (p->sweep.active())
        return tr("угловой свип и варианты в одном задании не совмещаются: выключите поворот", "an angle sweep cannot be combined with variants in one task: turn the rotation off");
    if (values.size() < 2)
        return tr("нужно не меньше двух разных значений", "at least two different values are needed");
    for (const double v : values)
        if ((what == SeriesParam::N && !(v > 0)) || (what == SeriesParam::Nu && v < 0) || (what == SeriesParam::Eps && v < 1))
            return tr("недопустимое значение: %1", "invalid value: %1").arg(v);

    const Shape original = *it;
    const qsizetype place = it - p->shapes.begin();
    QVector<Shape> copies;
    int id = p->nextFreeId();
    for (const double v : values) {
        Shape s = original;
        s.id = id++;
        switch (what) {
        case SeriesParam::N:   scale(&s.plasma.n, &s.plasma.nFormula, seriesValue(original, what), v); break;
        case SeriesParam::B:   scale(&s.plasma.b, &s.plasma.bFormula, seriesValue(original, what), v); break;
        case SeriesParam::Nu:  s.plasma.hasNu = v > 0; s.plasma.nu = v; break;
        case SeriesParam::Eps: s.eps = v; break;
        }
        s.name = QStringLiteral("%1 %2=%3").arg(original.name, QLatin1String(key(what))).arg(v, 0, 'g', 4).trimmed();
        copies << s;
    }

    QVector<Variant> old = p->variants;
    if (old.isEmpty())
        old << Variant();
    QVector<Variant> variants;
    for (const Variant &base : old) {
        Variant v = base;
        for (const Shape &s : copies)
            v.disabledShapes << s.id;
        if (v.disabledShapes.removeAll(shapeId) > 0) {  // фигуры в этом варианте не было
            variants << v;
            continue;
        }
        for (int i = 0; i < copies.size(); ++i) {
            Variant one = v;
            one.disabledShapes.removeAll(copies[i].id);
            const QString value = QStringLiteral("%1=%2").arg(QLatin1String(key(what))).arg(values[i], 0, 'g', 4);
            one.name = base.name.isEmpty() ? value : base.name + QStringLiteral(", ") + value;
            one.tag = (base.tag.isEmpty() ? QString() : base.tag + QLatin1Char('_')) + tagOf(what, values[i]);
            variants << one;
        }
    }
    if (variants.size() > kMost)
        return tr("получилось бы вариантов: %1 — больше %2", "this would give %1 variants, more than %2").arg(variants.size()).arg(kMost);
    p->variants = variants;
    p->shapes.remove(place);
    for (int i = 0; i < copies.size(); ++i)
        p->shapes.insert(place + i, copies[i]);
    return {};
}

} // namespace tpl

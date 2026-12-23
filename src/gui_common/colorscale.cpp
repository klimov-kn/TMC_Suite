// Цветовые шкалы — описание в colorscale.h.
/// @file colorscale.cpp
/// @brief Реализация `colorscale.h`: таблица готовых шкал, интерполяция, хранение шкал пользователя.
#include "colorscale.h"

#include <QDir>
#include <QMap>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>

#include "i18n/tmci18n.h"

namespace colorscale {

namespace {

/// Готовая шкала: цвета `#rrggbb` стоят равномерно, если перед цветом не указано место.
struct Preset
{
    const char *id, *ru, *en;
    int uses, levels;
    bool even;
    const char *stops;
};

const Preset kPresets[] = {
    // Опорные цвета — с образца заказчика (color_panel.png).
    {"hfss", "Как в HFSS (ступени)", "HFSS style (bands)", Magnitude | Signed, 16, false,
     "0:#2200ff 0.03:#0000ff 0.265:#00ffff 0.5:#00ff00 0.75:#ffff00 1:#ff0000"},
    {"cst", "Как в CST (плавно)", "CST style (smooth)", Magnitude | Signed, 0, false, "#0000ff #00ffff #00ff00 #ffff00 #ff0000"},
    {"jet", "Jet (MATLAB)", "Jet (MATLAB)", Magnitude | Signed, 0, false,
     "0:#000080 0.125:#0000ff 0.375:#00ffff 0.625:#ffff00 0.875:#ff0000 1:#800000"},
    {"tamic-glow", "TAMIC «Свечение»", "TAMIC Glow", Magnitude, 0, true,
     "#0a0e16 #1b2550 #3a3384 #7a55d6 #b07cff #34e3c4 #ffcf5c #fff3d6"},
    {"tamic-warm", "TAMIC «Жар»", "TAMIC Ember", Magnitude, 0, false, "#000004 #420a68 #932667 #dd513a #fca50a #fcffa4"},
    {"viridis", "Viridis", "Viridis", Magnitude, 0, false, "#440154 #3b518b #21918c #5ec962 #fde725"},
    {"heat", "Тепловая", "Heat", Magnitude, 0, false, "0:#0a0e16 0.3:#8b1a1a 0.6:#e86a17 0.85:#f5d042 1:#fffff0"},
    {"tamic-wave", "TAMIC «Волна»", "TAMIC Wave", Signed, 0, true,
     "#f1e8ff #d7bdff #9b6cf0 #4a3590 #131a28 #0f4f45 #1a9a83 #34e3c4 #c4f7ee"},
    {"tamic-signed", "TAMIC: синий — серый — оранжевый", "TAMIC: blue - gray - orange", Signed, 0, false,
     "#8fe3ff #1f7be0 #3a4760 #e86a1c #ffe07a"},
    {"bwr", "Синий — белый — красный", "Blue - white - red", Signed, 0, false, "#0000ff #ffffff #ff0000"},
    {"gray", "Серая", "Gray", Magnitude | Signed, 0, false, "#181d26 #f0f4fa"},
    // Нижний образец color_panel.png.
    {"phase-gbwr", "Фаза: зелёный — синий — белый — красный", "Phase: green - blue - white - red", Phase, 0, false,
     "#00ff00 #0000ff #ffffff #ff0000 #00ff00"},
    {"tamic-phase", "TAMIC «Фаза»", "TAMIC Phase", Phase, 0, true, "#27306e #2f8fd0 #7fe0d0 #f4f1e4 #f2b45a #c24a4f #27306e"},
    {"phase-hsv", "Цветовой круг (HSV)", "Color wheel (HSV)", Phase, 0, false,
     "#ff0000 #ffff00 #00ff00 #00ffff #0000ff #ff00ff #ff0000"},
};

QList<Stop> parseStops(const QString &text)
{
    QList<Stop> out;
    const QStringList words = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (int i = 0; i < words.size(); ++i) {
        const int colon = int(words[i].indexOf(QLatin1Char(':')));
        const double even = words.size() > 1 ? double(i) / double(words.size() - 1) : 0;
        const Stop s{colon < 0 ? even : words[i].left(colon).toDouble(), QColor(words[i].mid(colon + 1))};
        if (!s.color.isValid() || !std::isfinite(s.at) || s.at < 0 || s.at > 1 || (!out.isEmpty() && s.at < out.last().at))
            return {};
        out << s;
    }
    return out.size() > 1 && out.first().at == 0 && out.last().at == 1 ? out : QList<Stop>();
}

struct Lab { double L, a, b; };

double toLinear(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
double toSrgb(double c)
{
    c = std::clamp(c, 0.0, 1.0);
    return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
}

Lab toOklab(const QColor &c)
{
    const double r = toLinear(c.redF()), g = toLinear(c.greenF()), b = toLinear(c.blueF());
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s,
            1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

QColor fromOklab(const Lab &x)
{
    const double l = std::pow(x.L + 0.3963377774 * x.a + 0.2158037573 * x.b, 3);
    const double m = std::pow(x.L - 0.1055613458 * x.a - 0.0638541728 * x.b, 3);
    const double s = std::pow(x.L - 0.0894841775 * x.a - 1.2914855480 * x.b, 3);
    return QColor::fromRgbF(float(toSrgb(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s)),
                            float(toSrgb(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s)),
                            float(toSrgb(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)));
}

const QString kOwn = QStringLiteral("Own");

/// Уже прочитанные шкалы: `find` вызывается на каждом такте.
QMap<QString, Scale> &known()
{
    static QMap<QString, Scale> m;
    return m;
}

} // namespace

QString storagePath()
{
    QString base = qEnvironmentVariable("APPDATA");
    if (base.isEmpty())
        base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return QDir(base).filePath(QStringLiteral("TMC_Suite_Qt/ColorScales.ini"));
}

QList<Scale> scales(int uses)
{
    QList<Scale> out;
    for (const Preset &p : kPresets)
        if (p.uses & uses)
            out << Scale{QString::fromLatin1(p.id), tmci18n::tr(p.ru, p.en), p.uses, parseStops(QString::fromLatin1(p.stops)), p.levels, p.even, false};
    QSettings ini(storagePath(), QSettings::IniFormat);
    ini.beginGroup(kOwn);
    for (const QString &id : ini.childGroups()) {
        Scale s;
        s.id = id;
        s.name = ini.value(id + QStringLiteral("/Name")).toString();
        s.uses = ini.value(id + QStringLiteral("/Uses")).toInt();
        s.stops = parseStops(ini.value(id + QStringLiteral("/Stops")).toString());
        s.own = true;
        if ((s.uses & uses) && !s.stops.isEmpty())
            out << s;
    }
    return out;
}

Scale find(const QString &id, const QString &fallback)
{
    if (!known().contains(id)) {
        const QList<Scale> all = scales(Magnitude | Signed | Phase);
        for (const Scale &s : all)
            known().insert(s.id, s);
        if (!known().contains(id))
            known().insert(id, known().value(fallback));
    }
    return known().value(id);
}

QColor colorAt(const Scale &s, double t)
{
    if (s.stops.isEmpty())
        return Qt::black;
    t = std::isfinite(t) ? std::clamp(t, 0.0, 1.0) : 0.0;
    int i = 0;
    while (i < s.stops.size() - 2 && t >= s.stops[i + 1].at)
        ++i;
    const Stop &a = s.stops[i], &b = s.stops[std::min(i + 1, int(s.stops.size()) - 1)];
    const double f = b.at > a.at ? std::clamp((t - a.at) / (b.at - a.at), 0.0, 1.0) : 1.0;
    if (s.even) {
        const Lab x = toOklab(a.color), y = toOklab(b.color);
        return fromOklab({x.L + (y.L - x.L) * f, x.a + (y.a - x.a) * f, x.b + (y.b - x.b) * f});
    }
    return QColor::fromRgbF(float(a.color.redF() + (b.color.redF() - a.color.redF()) * f),
                            float(a.color.greenF() + (b.color.greenF() - a.color.greenF()) * f),
                            float(a.color.blueF() + (b.color.blueF() - a.color.blueF()) * f));
}

QColor colorAt(const Scale &s, const Choice &c, double t)
{
    t = std::isfinite(t) ? std::clamp(t, 0.0, 1.0) : 0.0;
    if (c.levels > 1) {
        const double band = std::min(std::floor(t * c.levels), double(c.levels - 1));
        // У оборота первая и последняя ступени — соседние, поэтому цвет берётся из середины ступени.
        t = s.uses & Phase ? (band + 0.5) / c.levels : band / (c.levels - 1);
    }
    return colorAt(s, c.reversed ? 1 - t : t);
}

QImage strip(const Scale &s, const Choice &c, int width)
{
    QImage img(std::max(2, width), 1, QImage::Format_RGBA8888);
    for (int x = 0; x < img.width(); ++x)
        img.setPixelColor(x, 0, colorAt(s, c, double(x) / (img.width() - 1)));
    return img;
}

QString saveOwn(Scale s)
{
    known().clear();
    if (s.id.isEmpty())
        s.id = QStringLiteral("own-") + QUuid::createUuid().toString(QUuid::Id128).left(12);
    QStringList stops;
    for (const Stop &p : s.stops)
        stops << QString::number(p.at, 'g', 6) + QLatin1Char(':') + p.color.name();
    QSettings ini(storagePath(), QSettings::IniFormat);
    ini.beginGroup(kOwn + QLatin1Char('/') + s.id);
    ini.setValue(QStringLiteral("Name"), s.name);
    ini.setValue(QStringLiteral("Uses"), s.uses);
    ini.setValue(QStringLiteral("Stops"), stops.join(QLatin1Char(' ')));
    return s.id;
}

void removeOwn(const QString &id)
{
    known().clear();
    QSettings ini(storagePath(), QSettings::IniFormat);
    ini.remove(kOwn + QLatin1Char('/') + id);
}

QString toText(const Choice &c)
{
    return QStringLiteral("%1/%2/%3").arg(c.id).arg(int(c.reversed)).arg(c.levels);
}

Choice fromText(const QString &text, const Choice &fallback)
{
    const QStringList w = text.split(QLatin1Char('/'));
    if (w.size() != 3 || w[0].isEmpty())
        return fallback;
    return {w[0], w[1].toInt() != 0, std::clamp(w[2].toInt(), 0, 64)};
}

} // namespace colorscale

// Подписи осей — описание в axisnames.h.
/// @file axisnames.cpp
/// @brief Реализация `axisnames.h`: таблица подписей.
#include "axisnames.h"
#include "programtext.h"

#include "curveerror.h"

#include <QHash>

#include "cp1251.h"
#include "i18n/tmci18n.h"

QString tmcAxisName(const char *name)
{
    static const struct
    {
        const char *key, *ru, *en;
    } names[] = {
        {"Freq GHz", "Частота, ГГц", "Frequency, GHz"},
        {"Freq MHz", "Частота, МГц", "Frequency, MHz"},
        {"Freq KHz", "Частота, кГц", "Frequency, kHz"},
        {"Freq Hz", "Частота, Гц", "Frequency, Hz"},
        {"VSWR", "КСВ", "VSWR"},
        {"L dB", "L, дБ", "L, dB"},
        {"Phase S - grad", "Фаза S, град", "Phase S, deg"},
        {"Phase S - rad", "Фаза S, рад", "Phase S, rad"},
        {"Phase S (+/-180) - grad", "Фаза S (±180), град", "Phase S (±180), deg"},
        {"Phase S (+/-pi) - rad", "Фаза S (±pi), рад", "Phase S (±pi), rad"},
        {"Phase S (continuous) - grad", "Фаза S (непрерывная), град", "Phase S (continuous), deg"},
        {"Phase S (continuous) - rad", "Фаза S (непрерывная), рад", "Phase S (continuous), rad"},
        {"Phase S minus linear - grad", "Фаза S без линейной части, град", "Phase S minus linear part, deg"},
        {"Phase S minus linear - rad", "Фаза S без линейной части, рад", "Phase S minus linear part, rad"},
        {"Group delay - ns", "Групповая задержка, нс", "Group delay, ns"},
        {"user X unit: phase is not unwrapped", "своя единица по X: фаза не развёрнута", "user X unit: phase is not unwrapped"},
        {"frequency step is too coarse for unwrapping", "шаг по частоте велик для развёртки фазы",
         "frequency step is too coarse for unwrapping"},
        {"Angle radian", "Угол, рад", "Angle, rad"},
        {"Angle degree", "Угол, град", "Angle, deg"},
        {"Time n", "Номер такта", "Time step number"},
        {"Time sec", "Время, с", "Time, s"},
        {"Time msec", "Время, мс", "Time, ms"},
        {"Time usec", "Время, мкс", "Time, us"},
        {"Time nsec", "Время, нс", "Time, ns"},
        {"Time psec", "Время, пс", "Time, ps"},
        {"Pattern", "ДН", "Pattern"},
        {"Pattern dB", "ДН, дБ", "Pattern, dB"},
        {"Signal", "Сигнал", "Signal"},
        {"Amplitude", "Амплитуда", "Amplitude"},
        {"Phase in radian", "Фаза, рад", "Phase, rad"},
        {"Phase in degrees", "Фаза, град", "Phase, deg"},
        {"Delta Phase", "Разность фаз", "Phase difference"},
        {"incident", "падающая", "incident"},
        {"scattered", "рассеянная", "scattered"},
    };
    for (const auto &n : names)
        if (qstrcmp(n.key, name) == 0)
            return tmci18n::tr(n.ru, n.en);
    return tmcDrawnText(name);
}

const char *tmcAxisText(const char *name)
{
    static QHash<QString, QByteArray> cache;
    const QString text = tmcAxisName(name);
    auto it = cache.find(text);
    if (it == cache.end())
        it = cache.insert(text, tmcui::toProgram(text));
    return it->constData();
}

const char *tmcErrorText(const char *caption)
{
    static QHash<QString, QByteArray> cache;
    const QString text = tmcerr::brief(tmcui::fromProgram(caption));
    auto it = cache.find(text);
    if (it == cache.end())
        it = cache.insert(text, tmcui::toProgram(text));
    return it->constData();
}

QString tmcDrawnText(const char *text)
{
    return tmcui::fromProgram(text);
}

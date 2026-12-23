// colorscale.h — цветовые шкалы, общие для всех программ пакета.
/// @file colorscale.h
/// @brief Готовые цветовые шкалы, шкалы пользователя и выбор «шкала, направление, ступени».
///
/// Часть модуля «Общий слой интерфейса», библиотека `tmc_ui_base`. Шкала превращает место t из [0, 1] в цвет:
/// 0 — наименьшее значение, 1 — наибольшее. Окно выбора — `colorscaledialog.h`. Шкалы пользователя лежат в
/// `%APPDATA%/TMC_Suite_Qt/ColorScales.ini` и видны во всех программах. Только поток интерфейса.
#pragma once

#include <QColor>
#include <QImage>
#include <QList>
#include <QString>

namespace colorscale {

/// Для каких величин подходит шкала; значения складываются.
enum Use
{
    Magnitude = 1,  ///< от нуля или от минимума до максимума, децибелы
    Signed = 2,     ///< со знаком, ноль посередине
    Phase = 4       ///< полный оборот: концы шкалы одного цвета
};

/// Опорный цвет.
struct Stop
{
    double at = 0;  ///< место на шкале, 0…1
    QColor color;
};

/// Шкала.
struct Scale
{
    QString id;         ///< постоянное имя: хранится в настройках
    QString name;       ///< название на языке интерфейса
    int uses = 0;       ///< набор `Use`
    QList<Stop> stops;  ///< опорные цвета по возрастанию места; первый — 0, последний — 1
    int levels = 0;     ///< ступеней при выборе шкалы; 0 — плавно
    bool even = false;  ///< между опорными цветами светлота меняется равномерно (OKLab), иначе — линейно по каналам
    bool own = false;   ///< шкала пользователя
};

/// Выбор пользователя.
struct Choice
{
    QString id;             ///< шкала
    bool reversed = false;  ///< минимум и максимум поменялись цветами
    int levels = 0;         ///< ступеней; меньше 2 — плавно
    bool operator==(const Choice &o) const { return id == o.id && reversed == o.reversed && levels == o.levels; }
    bool operator!=(const Choice &o) const { return !(*this == o); }
};

/// @brief Готовые шкалы и шкалы пользователя, подходящие хотя бы к одной из величин.
/// @param[in] uses  набор `Use`
QList<Scale> scales(int uses);
/// @brief Находит шкалу по имени.
/// @param[in] id        имя
/// @param[in] fallback  имя готовой шкалы на случай, если такой уже нет
Scale find(const QString &id, const QString &fallback);
/// @brief Цвет шкалы.
/// @param[in] t  место, 0…1; выход за пределы обрезается
QColor colorAt(const Scale &s, double t);
/// @brief Цвет шкалы с направлением и ступенями.
QColor colorAt(const Scale &s, const Choice &c, double t);
/// @brief Картинка шкалы слева направо, высота 1 точка, формат RGBA8888.
QImage strip(const Scale &s, const Choice &c, int width);

/// @brief Записывает шкалу пользователя; пустое имя `id` получает новое.
/// @return Имя шкалы.
QString saveOwn(Scale s);
void removeOwn(const QString &id);

/// @brief Выбор строкой без пробелов — для настроек программ.
QString toText(const Choice &c);
/// @brief Читает `toText`; при ошибке возвращает `fallback`.
Choice fromText(const QString &text, const Choice &fallback);

/// @brief Файл общих настроек шкал.
QString storagePath();

} // namespace colorscale

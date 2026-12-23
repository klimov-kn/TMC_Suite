/// @file paramseries.h
/// @brief Серия расчётов по N, ν, B или eps одной фигуры: семейство кривых за один прогон.
///
/// Часть ядра редактора заданий. Серия — это обычные варианты геометрии: фигура заменяется копиями с разными значениями, и в
/// каждом варианте включена одна копия. Поэтому формат задания, ядро и имена файлов `<имя>_<тег>.s` остаются прежними.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#model
#pragma once

#include "project.h"

#include <QString>
#include <QVector>

namespace tpl {

/// Что меняется в серии.
enum class SeriesParam {
    N,  ///< концентрация; у профиля формулой — его наибольшее значение
    Nu, ///< частота столкновений
    B,  ///< индукция; у формулы — наибольшее по модулю значение
    Eps ///< проницаемость диэлектрика
};

/// @brief Есть ли у фигуры эта величина и можно ли её менять (число или формула, не файл).
bool seriesApplies(const Shape &s, SeriesParam what);

/// @brief Нынешнее значение величины у фигуры.
double seriesValue(const Shape &s, SeriesParam what);

/// @brief Значения серии от `from` до `to`.
/// @param[in] from, to     края; при `logarithmic` — больше нуля
/// @param[in] count        сколько значений, не меньше двух
/// @param[in] logarithmic  равные отношения соседних значений, а не равные разности
/// @return Значения с четырьмя значащими цифрами; пусто — края неверны
QVector<double> seriesValues(double from, double to, int count, bool logarithmic);

/// @brief Заменяет фигуру серией вариантов.
///
/// Имеющиеся варианты, в которых фигура участвует, размножаются: «пустой» вариант остаётся один.
/// @param[in,out] p        задание
/// @param[in]     shapeId  фигура
/// @param[in]     what     величина
/// @param[in]     values   значения
/// @return Причина отказа; пусто — серия построена
QString addSeries(Project *p, int shapeId, SeriesParam what, const QVector<double> &values);

} // namespace tpl

// Вычисления над узлами поля для окон «Профиль вдоль линии», «Сигнал в точке» и разности расчётов.
/// @file fieldtools.h
/// @brief Профиль поля вдоль линии, разность двух кадров, оборот фазы, сравнение сеток, начало последнего расчёта.
///
/// Часть модуля FieldView (слой `core`, без графики). Значения узлов берутся как есть, файлы не изменяются.
/// @see https://www.tamic.ru/docs/code/fieldview.html#analysis
#pragma once

#include "fieldfile.h"

#include <functional>
#include <vector>

namespace fieldview {

/// @brief Узел сетки поля.
struct GridNode
{
    /// Номер узла по X, 0 ... nX - 1.
    int j = 0;
    /// Номер узла по Y, 0 ... nY - 1.
    int i = 0;
    /// @brief Сравнивает узлы.
    /// @param[in] o  другой узел
    /// @return `true` — тот же узел.
    bool operator==(const GridNode &o) const { return j == o.j && i == o.i; }
    /// @copydoc operator==
    /// @note Обратное условие: `true` — узлы разные.
    bool operator!=(const GridNode &o) const { return !(*this == o); }
};

/// @brief Отсчёт поля на линии.
struct LinePoint
{
    /// @name Координаты, м от узла (0, 0)
    ///@{
    /// Точка линии.
    double x = 0, y = 0;
    ///@}
    /// Расстояние от начала линии, м.
    double s = 0;
    /// Значение поля, единицы файла; NaN — в узле нет числа.
    double value = 0;
};

/// @brief Возвращает значения поля вдоль отрезка между двумя узлами.
///
/// Отсчётов столько, сколько узлов у отрезка вдоль его длинной стороны. На линии вдоль оси и под 45 градусов
/// каждый отсчёт — узел сетки без пересчёта; иначе значение берётся между двумя соседними узлами линейно.
/// @param[in] value  значение узла по номеру `i * nX + j`
/// @param[in] nX     узлов сетки по X
/// @param[in] delta  шаг сетки, м
/// @param[in] a      начало линии
/// @param[in] b      конец линии
/// @param[in] turn   оборот фазы в единицах файла (разность соседних узлов берётся кратчайшей); 0 — не фаза
/// @return Отсчёты от `a` к `b`; если узлы совпадают — один отсчёт.
std::vector<LinePoint> fieldAlongLine(const std::function<double(size_t)> &value, int nX, double delta, GridNode a,
                                      GridNode b, double turn);

/// @brief Возвращает оборот фазы в единицах файла `.FAZ`.
///
/// Единицы в файле не записаны. Радианы узнаются по размаху: в градусах фаза поля почти всегда выходит за +-2*pi,
/// в радианах — никогда.
/// @param[in] units   0 — определить по размаху, 1 — градусы, 2 — радианы
/// @param[in] maxAbs  наибольший модуль значения
/// @return 360 или 2*pi.
double phaseTurn(int units, double maxAbs);

/// @brief Вычитает значения узлов двух кадров.
/// @param[in] a     уменьшаемое
/// @param[in] b     вычитаемое, столько же узлов
/// @param[in] turn  оборот фазы (разность приводится к половине оборота в обе стороны); 0 — не фаза
/// @return Значения `a - b`.
std::vector<double> fieldDifference(const std::vector<double> &a, const std::vector<double> &b, double turn);

/// @brief Объясняет, чем отличаются сетки двух кадров.
/// @param[in] a  заголовок первого кадра
/// @param[in] b  заголовок второго кадра
/// @return Текст на языке интерфейса; пусто — узлы обеих сеток совпадают.
QString gridMismatch(const FieldHeader &a, const FieldHeader &b);

/// @brief Находит начало последнего расчёта в истории тактов.
/// @param[in] time  время тактов по порядку, с
/// @return Номер такта, после которого время не убывает; 0 — расчёт один.
size_t lastRunStart(const std::vector<double> &time);

} // namespace fieldview

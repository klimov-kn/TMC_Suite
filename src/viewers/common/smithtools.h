// smithtools.h — пересчёт коэффициента отражения для круговой диаграммы.

/// @file smithtools.h
/// @brief Отражение, нормированное сопротивление, проводимость, КСВ, возвратные потери; линии сетки диаграммы Смита.
///
/// Часть модуля «Общие средства вьюверов» (без Qt). Множитель времени exp(+jwt): индуктивное
/// сопротивление — верхняя половина диаграммы, отрезок линии поворачивает точку по часовой стрелке.
/// Сопротивление нормировано к волновому сопротивлению входа, к которому отнесён коэффициент.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#pragma once

#include <complex>
#include <vector>

/// @brief Расчёты круговой диаграммы.
namespace tmcsmith {

/// Комплексное число.
using Complex = std::complex<double>;

/// @brief Находит нормированное сопротивление z = (1 + G) / (1 - G).
/// @param[in] gamma  коэффициент отражения
/// @return z = r + jx; при G = 1 (холостой ход) — (+бесконечность, 0).
Complex impedance(Complex gamma);

/// @brief Находит нормированную проводимость y = (1 - G) / (1 + G).
/// @param[in] gamma  коэффициент отражения
/// @return y = g + jb; при G = -1 (короткое замыкание) — (+бесконечность, 0).
Complex admittance(Complex gamma);

/// @brief Находит коэффициент отражения G = (z - 1) / (z + 1).
/// @param[in] z  нормированное сопротивление; бесконечность — холостой ход
/// @return Коэффициент отражения.
Complex reflection(Complex z);

/// @brief Находит КСВ = (1 + |G|) / (1 - |G|).
/// @param[in] magnitude  модуль коэффициента отражения
/// @return КСВ; +бесконечность при полном отражении; NaN при |G| > 1 (КСВ не определён).
double vswr(double magnitude);

/// @brief Находит модуль отражения по КСВ: радиус окружности постоянного КСВ.
/// @param[in] vswr  КСВ, не меньше 1
/// @return Модуль, 0 ... 1; меньше 1 — 0.
double magnitudeOfVswr(double vswr);

/// @brief Находит возвратные потери -20 lg|G|.
/// @param[in] magnitude  модуль коэффициента отражения
/// @return Потери, дБ; +бесконечность при |G| = 0; отрицательные при |G| > 1.
double returnLoss(double magnitude);

/// @brief Строит линию сетки r = const: окружность от холостого хода через короткое замыкание.
/// @param[in] r  нормированное активное сопротивление, не меньше 0
/// @param[in] n  число отрезков
/// @return n + 1 точек плоскости G; первая и последняя — холостой ход.
std::vector<Complex> resistanceLine(double r, int n = 180);

/// @brief Строит линию сетки x = const: дугу от окружности r = 0 до холостого хода.
/// @param[in] x  нормированное реактивное сопротивление любого знака; 0 — горизонтальный диаметр
/// @param[in] n  число отрезков
/// @return n + 1 точек плоскости G.
std::vector<Complex> reactanceLine(double x, int n = 90);

/// @brief Находит ближайшую к указателю точку кривой.
/// @param[in] curve  точки кривой; нечисла пропускаются
/// @param[in] at     положение указателя в той же плоскости
/// @return Номер точки; -1 — у кривой нет точек.
int nearestPoint(const std::vector<Complex> &curve, Complex at);

} // namespace tmcsmith

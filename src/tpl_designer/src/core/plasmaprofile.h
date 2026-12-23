/// @file plasmaprofile.h
/// @brief Готовые профили концентрации плазмы: линейный, параболический, экспоненциальный, гауссов, слои Эпштейна.
///
/// Часть ядра TPL Designer. Профиль превращается в ФОРМУЛУ блока `*_STAT_N`: ядро X считает её в каждом узле, поэтому
/// нарезать фигуру на полоски с постоянной N не нужно — ступенек и лишних отражений от них нет.
/// @see https://www.tamic.ru/docs/theory/plasma.html
#pragma once

#include "project.h"

namespace tpl {

/// @brief Вид профиля. t — доля пути поперёк фигуры (0 … 1), u — расстояние от середины, w — ширина перехода.
enum class ProfileKind {
    Linear,       ///< N = край + (максимум - край) t
    Parabolic,    ///< N = край + (максимум - край) (1 - (u/h)^2)
    Exponential,  ///< N = край (максимум/край)^t
    Gaussian,     ///< N = край + (максимум - край) exp(-(u/w)^2)
    EpsteinStep,  ///< N = край + (максимум - край) / (1 + exp(-u/w)) — плавная граница
    EpsteinLayer, ///< N = край + (максимум - край) / ch^2(u/w) — симметричный слой
};

/// @brief Вдоль чего меняется концентрация.
enum class ProfileAxis {
    X,      ///< вдоль X
    Y,      ///< вдоль Y
    Radius, ///< от центра фигуры
};

/// @brief Параметры профиля.
struct DensityProfile {
    ProfileKind kind = ProfileKind::Parabolic; ///< вид
    ProfileAxis axis = ProfileAxis::X;         ///< направление
    bool reversed = false; ///< максимум с другой стороны; у симметричных профилей не действует
    double peak = 1e18;    ///< наибольшая концентрация, м^-3
    double edge = 0.0;     ///< наименьшая концентрация, м^-3 (см. \ref profileFloor)
    double width = 0.0;    ///< ширина w, мм (Gaussian, EpsteinStep, EpsteinLayer); 0 — четверть размера фигуры
};

/// @brief Наименьшая концентрация, которую примет ядро: миллионная доля максимума.
///
/// Узел с N = 0 останавливает расчёт сообщением «abnormal function», поэтому нуля на краю быть не может.
/// @param[in] peak  наибольшая концентрация, м^-3
/// @return Нижний предел, м^-3
double profileFloor(double peak);

/// @brief Действует ли у профиля ширина `width`.
bool profileHasWidth(ProfileKind kind);
/// @brief Симметричен ли профиль (направление «с какой стороны максимум» не действует).
bool profileSymmetric(ProfileKind kind);

/// @brief Записывает профиль формулой блока `*_STAT_N`.
///
/// Координаты формулы отсчитываются от точки \ref plasmaOrigin фигуры, поэтому формулы B, sigma и Y той же фигуры
/// остаются верными.
/// @param[in] p  профиль
/// @param[in] s  фигура (границы, центр)
/// @return Формула от x, y (у круга — от r); пусто — максимум не положителен или у фигуры нет размера
QString profileFormula(const DensityProfile &p, const Shape &s);

/// @brief Наибольшее по модулю значение величины плазмы в фигуре.
/// @param[in] s        фигура
/// @param[in] number   значение числом
/// @param[in] formula  формула поля; пусто — берётся число
/// @return Значение; NaN — формула не вычисляется
double plasmaPeak(const Shape &s, double number, const QString &formula);

} // namespace tpl

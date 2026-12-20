// TmcPowerBalance.h — сумма мощностей по столбцу S-матрицы.

/// @file TmcPowerBalance.h
/// @brief Сумма |S|^2 по всем входам и модам при возбуждении одной моды одного входа.
///
/// Часть модуля «Вьювер TMCGROUT». Кривые документа — отдельные элементы S; для баланса мощности
/// нужен весь столбец, поэтому файл `.s` читается целиком. Файл только читается.
/// @see https://www.tamic.ru/docs/code/tmcgrout.html#match
#pragma once

#include <vector>

/// @brief Находит сумму |S|^2 столбца S-матрицы на частотах кривой.
/// @param[in] szFile  путь к файлу `.s`
/// @param[in] nInput  возбуждённый вход, с 1
/// @param[in] nMode   возбуждённая мода, с 1
/// @param[in] pFreq   частоты кривой, Гц
/// @param[in] nPoint  число частот
/// @return Сумма в каждой точке: 1 — вся мощность вышла через входы; NaN — столбец на этой частоте не
///         рассчитан. Пусто — файл не в формате `.s` программ PlanarRT (импорт из HFSS и CST).
std::vector<double> TmcColumnPower( const char *szFile, int nInput, int nMode, const double *pFreq, int nPoint );

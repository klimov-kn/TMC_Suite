// TmcPowerBalance.h — сумма мощностей по столбцу S-матрицы.

/// @file TmcPowerBalance.h
/// @brief Сумма |S|^2 по всем входам и модам при возбуждении одной моды одного входа.
///
/// Часть модуля «Вьювер TMCGROUT». Кривые документа — отдельные элементы S; для баланса мощности
/// нужен весь столбец, поэтому файл `.s` читается целиком. Файл только читается.
/// @see https://www.tamic.ru/docs/code/tmcgrout.html#match
#pragma once

#include <complex>
#include <utility>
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

/// @brief Матрицы S файла по частотам.
struct TmcMatrixFile
{
    /// Входы и моды строк и столбцов, с 1; пусто — файл не прочитан.
    std::vector<std::pair<int, int>> ports;
    /// Частоты, Гц.
    std::vector<double> freq;
    /// Матрицы по строкам, строка — приёмник; NaN — элемент не рассчитан.
    std::vector<std::vector<std::complex<double>>> s;
};

/// @brief Читает матрицы S целиком.
/// @param[in] szFile  путь к файлу `.s`
/// @return Матрицы тех частот, где число входов и мод такое же, как на первой; пусто — формат другой.
TmcMatrixFile TmcReadMatrixFile( const char *szFile );

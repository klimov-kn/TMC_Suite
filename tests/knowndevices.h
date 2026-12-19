// Устройства с известной S-матрицей: ответ проверки задан формулой, а не прошлым запуском программы.
/// @file knowndevices.h
/// @brief Модельные S-матрицы и сигналы для проверок вьюверов.
///
/// Часть проверок (`tests`). Файлы `.s` пишутся штатной функцией библиотеки sfile95.
#pragma once

#include <QByteArray>
#include <QString>

#include <cmath>
#include <complex>

#include "Proc_s.h"

namespace known {

/// Число пи.
constexpr double kPi = 3.14159265358979323846;
/// Скорость света, м/с.
constexpr double kC = 299792458.0;

/// @brief Несимметричное устройство 2x2 без дисперсии: все четыре элемента различны.
///
/// Линия длиной `kLength` (волна со скоростью света): S21 = 0.9, S12 = 0.6, S11 = 0.3, S22 = 0.1 по модулю.
/// Задержка элементов: S21 и S12 — L/c, S11 — 2L/c, S22 — 0.
namespace line2x2 {
/// Длина линии, м.
constexpr double kLength = 0.5;
/// @brief Возвращает элемент S(`row`, `col`) на частоте `f`.
/// @param[in] row  номер строки (вход-приёмник), 1 или 2
/// @param[in] col  номер столбца (возбуждённый вход), 1 или 2
/// @param[in] f    частота, Гц
/// @return Комплексный коэффициент.
inline std::complex<double> s(int row, int col, double f)
{
    const double th = 2.0 * kPi * f * kLength / kC;
    if (row == 1 && col == 1) return std::polar(0.3, -2.0 * th);
    if (row == 2 && col == 1) return std::polar(0.9, -th);
    if (row == 1 && col == 2) return std::polar(0.6, -th + 0.5);
    return std::polar(0.1, 0.7);
}
} // namespace line2x2

/// @brief Записывает частотную зависимость матрицы 2x2 в S-файл.
/// @param[in] path  путь к файлу; существующий файл дополняется
/// @param[in] f0    первая частота, Гц
/// @param[in] df    шаг частоты, Гц
/// @param[in] n     число частот
/// @param[in] fn    функция `S(строка, столбец, частота)`
/// @return true — все точки записаны.
template <class Fn>
bool writeS2x2(const QString &path, double f0, double df, int n, Fn fn)
{
    QByteArray name = path.toLocal8Bit();
    for (int k = 0; k < n; ++k) {
        const double f = f0 + df * k;
        for (int col = 1; col <= 2; ++col) {
            _complex column[2];
            for (int row = 1; row <= 2; ++row) {
                const std::complex<double> v = fn(row, col, f);
                column[row - 1].x = v.real();
                column[row - 1].y = v.imag();
            }
            if (save_S_matrix_element(col, name.data(), column, f, 2) != 0)
                return false;
        }
    }
    return true;
}

} // namespace known

// echotools.h — погонная ЭПР объекта по сигналам входа.

/// @file echotools.h
/// @brief Погонная (двумерная) ЭПР по файлам `.t`: разбор файла, коэффициент отражения на частотах, ширина рассеяния.
///
/// Часть модуля «Общие средства вьюверов» (без Qt). Рассеянная назад волна принимается тем же входом, что
/// излучает плоскую волну: `ЭПР = k * W^2 * |Г - Г0|^2`, где `Г = Uo / Up` с объектом, `Г0` — то же без
/// объекта, `W` — ширина входа, `k = 2 * pi * f / c`. Все величины записаны ядром в файле `.t`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#echo
#pragma once

#include <complex>
#include <cstddef>
#include <vector>

/// @brief Вычисление погонной ЭПР.
namespace tmcecho {

/// Набор значений.
using Values = std::vector<double>;
/// Набор комплексных значений.
using Spectrum = std::vector<std::complex<double>>;

/// @brief Сигналы одного входа из файла `.t`.
struct Signal
{
    /// Частота входа, Гц.
    double freq = 0;
    /// Ширина входа, м.
    double width = 0;
    /// Наименьшая частота, для которой рассчитан импульс, Гц; 0 — в файле не указана.
    double low = 0;
    /// Наибольшая частота, для которой рассчитан импульс, Гц.
    double high = 0;
    /// true — импульс с широким спектром, false — синусоида одной частоты.
    bool wideband = false;
    /// Время, с.
    Values t;
    /// Падающая волна.
    Values up;
    /// Отражённая волна.
    Values uo;

    /// @brief Проверяет, есть ли всё нужное для ЭПР.
    /// @return true — отсчёты, частота и ширина входа прочитаны, падающая волна есть.
    bool valid() const { return t.size() > 8 && freq > 0 && width > 0; }
    /// @brief Длительность записи.
    /// @return Время последнего отсчёта, с; 0 — отсчётов нет.
    double duration() const { return t.empty() ? 0 : t.back(); }
};

/// @brief Разбирает текст файла `.t`.
/// @param[in] text  содержимое файла
/// @param[in] size  его длина, байт
/// @return Сигналы входа, который излучает: из нескольких входов берётся вход с наибольшей падающей волной.
///         Недописанная последняя строка пропускается. Файл другого вида — `valid()` вернёт false.
Signal parse(const char *text, std::size_t size);

/// @brief Выбирает частоты, на которых ЭПР определена.
/// @param[in] s  сигналы пустой сцены
/// @return Для синусоиды — её частота. Для импульса — равномерная сетка с круглым шагом (50 … 125 точек) там,
///         где спектр падающей волны не ниже -20 дБ от наибольшего. Гц.
Values frequencies(const Signal &s);

/// @brief Находит коэффициент отражения входа.
/// @param[in] s     сигналы
/// @param[in] freq  частоты, Гц
/// @return `Uo / Up` на каждой частоте. Импульс: вся запись, последние 10 % плавно сведены к нулю. Синусоида:
///         установившийся участок — последняя четверть записи, целое число периодов; NaN — участок короче периода.
Spectrum reflection(const Signal &s, const Values &freq);

/// @brief Погонная ЭПР.
/// @param[in] freq    частота, Гц
/// @param[in] width   ширина входа, м
/// @param[in] object  коэффициент отражения с объектом
/// @param[in] empty   то же без объекта
/// @return Ширина рассеяния, м.
double echoWidth(double freq, double width, std::complex<double> object, std::complex<double> empty);

/// @brief Среднее в полосе частот или углов.
/// @param[in] x      абсциссы
/// @param[in] sigma  значения в метрах (не в децибелах), столько же; NaN пропускаются
/// @param[in] from   начало полосы, единицы `x`
/// @param[in] to     конец полосы
/// @return Среднее арифметическое; NaN — в полосе нет ни одного значения.
double mean(const Values &x, const Values &sigma, double from, double to);

/// @brief Переводит метры в дБ·м (децибелы относительно одного метра).
/// @param[in] sigma  ширина рассеяния, м
/// @return Уровень; у нуля — минус бесконечность.
double decibels(double sigma);

} // namespace tmcecho

// fartools.h — дальний датчик: поле за пределами сетки по контуру диаграммы направленности.
/// @file fartools.h
/// @brief Импульс на любом расстоянии от антенны по файлам `.DAT` многочастотного расчёта.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_math`: без Qt и MFC.
///
/// Ядро пишет для каждой частоты излучатели на контуре вокруг устройства. Их поля складываются в точке наблюдения с
/// настоящим расстоянием до каждого излучателя, поэтому R может быть любым за контуром, не только «бесконечным».
/// Сумма — интеграл Гюйгенса по замкнутому контуру: Ez с множителем cos(угла к нормали) и касательное H без множителя. Волну
/// нитевого источника она передаёт с точностью 0,1 %. График ДН в TMC_DN складывает те же излучатели иначе (Ez — «1.», H —
/// «cos(f)», «sin(f)», только наружная полуплоскость) и отличается от неё, у ненаправленных источников — до 20 %.
/// > ⚠️ Уточнить у автора (К. Н. Климов): определение элемента Гюйгенса в файле `.DAT` (З-13, З-14).
/// Отношение к
/// падающей волне порта на тех же частотах — передаточная функция; умноженная на спектр импульса и собранная по
/// частотам, она даёт сигнал во времени.
///
/// Модель двумерная: амплитуда убывает как 1/sqrt(R), а множитель sqrt(j*k) цилиндрической волны меняет форму импульса —
/// у трёхмерной антенны форма другая.
/// @see fartools: проверка сравнением с датчиком в сетке — tests/tst_fartools
#pragma once

#include "sensortools.h"

#include <complex>
#include <string>
#include <vector>

namespace tmcfar {

using Values = std::vector<double>;
using Complex = std::complex<double>;

/// Точка контура.
struct Emitter
{
    double x = 0, y = 0;    ///< м
    double nx = 0, ny = 0;  ///< наружная нормаль контура
    Complex e;              ///< Ez (излучатель «1.»)
    Complex h;              ///< касательное H в тех же единицах («cos(f)» и «sin(f)» вдоль нормали)
};

/// Файл `.DAT` одной частоты.
struct Array
{
    double freq = 0;                ///< Гц
    std::vector<Emitter> emitters;  ///< точки с ненулевым полем
    double box[4] = {0, 0, 0, 0};   ///< границы контура: x от, x до, y от, y до, м
    bool valid = false;             ///< это контур ДН ядра
};
/// @brief Читает файл `.DAT`, записанный ядром.
/// @return `valid` = false — нет частоты или встретилась ДН излучателя, которой ядро не пишет.
Array readArray(const char *data, size_t size);

/// @brief Комплексная амплитуда E в точке, В/м (зависимость exp(+j*w*t)), в единицах датчиков ядра.
/// @param[in] a     излучатели
/// @param[in] x, y  точка вне контура, м
Complex fieldAt(const Array &a, double x, double y);

/// @brief Мощность, вышедшая через контур, Вт/м: поток вектора Пойнтинга, средний за период.
/// @return Число; NaN — шаг контура не определён
double contourPower(const Array &a);

/// @brief Та же мощность по дальнему полю — интеграл |E|^2 по углам. Служит проверкой `contourPower`.
/// @param[in] a       излучатели
/// @param[in] angles  число направлений
double farPower(const Array &a, int angles);

/// @brief Амплитуда гармоники в окне накопления — тем же суммированием, что у ядра.
/// @param[in] t, u      сигнал
/// @param[in] freq      Гц
/// @param[in] from, to  окно, с
Complex tone(const Values &t, const Values &u, double freq, double from, double to);

/// @brief Окно накопления ядра: длительность округлена вверх до целого числа периодов частоты.
/// @param[in] tones  частоты многочастотного расчёта: окно, кратное периоду биений всех тонов, ядро не округляет
double windowEnd(double from, double to, double freq, const Values &tones = {});

/// @brief Шаг равномерной сетки частот, Гц; 0 — сетка неравномерна или короче восьми частот.
double step(const Values &freq);

/// Импульс.
enum class Pulse
{
    AsCalculated,   ///< падающая волна расчёта в полосе файлов ДН
    Gaussian        ///< гауссов импульс на всю полосу: на её краях -20 дБ
};

/// Что рассчитать.
struct Job
{
    Values freq;                    ///< частоты файлов, Гц, равномерно по возрастанию
    double df = 0;                  ///< их шаг, Гц
    std::vector<Complex> incident;  ///< `tone` падающей волны порта
    std::vector<Complex> reflected; ///< `tone` отражённой
    double window = 0;              ///< длительность окна накопления, с
    Pulse pulse = Pulse::AsCalculated;
    bool xKernel = false;           ///< поле Hz, Ex, Ey

    double period() const { return df > 0 ? 1 / df : 0; }   ///< длина записи, с
    /// Амплитуды составляющих импульса на входе.
    std::vector<Complex> spectrum() const;
};

/// @brief Сигнал по составляющим: Re(sum c[k]*exp(j*2*pi*(f0+k*df)*t)).
Values synthesize(const std::vector<Complex> &c, double f0, double df, double t0, double dt, size_t count);

/// @brief Файл `.t` дальнего расчёта: импульс и отражённая волна.
std::string signalFile(const Job &job, int block);

/// Дальний датчик: точка или дуга вокруг центра.
struct Far
{
    std::string name;   ///< имя датчика
    double xc = 0, yc = 0;  ///< центр, м
    double r = 1;       ///< расстояние от центра, м
    Values angle;       ///< углы, градусы
    bool arc = false;   ///< дуга; иначе точка (один угол)
};
/// @brief Файл датчика `.sns`.
/// @param[in] job     импульс и частоты
/// @param[in] place   положение
/// @param[in] field   E на каждой частоте и каждом угле: `field[k][i]` (`fieldAt`), та же падающая волна
/// @param[in] start   время первого отсчёта, с
std::string sensorFile(const Job &job, const Far &place, const std::vector<std::vector<Complex>> &field, double start);

/// Метка файлов, записанных этим расчётом: повторный расчёт заменяет только их.
inline constexpr const char *kMark = "!SOURCE TMC_DN far sensor";

} // namespace tmcfar

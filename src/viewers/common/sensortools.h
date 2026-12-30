// sensortools.h — датчики поля: чтение файлов .sns и обработка сигналов.
/// @file sensortools.h
/// @brief Датчик из задания (`SENSOR`, `SENSOR_ARC`, `SENSOR_LINE`): поле E, H, вектор Пойнтинга и показатели импульса.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_math`: без Qt и MFC, проверяется отдельно
/// (tests/tst_sensortools). Файл пишет ядро (`src/Include/TmcSensor.h`), пересчёт в поле — `TmcSensorField.h`.
/// Поле — в В/м и А/м при падающей волне мощностью Up^2 Вт на метр по z.
#pragma once

#include "../../Include/TmcSensorField.h"
#include "spectrumtools.h"

#include <cmath>
#include <string>

namespace tmcsens {

using Values = std::vector<double>;

/// Вид датчика.
enum class Kind { Point, Arc, Line };

/// Точка датчика.
struct Place
{
    double x = 0, y = 0;    ///< координаты узла, м
    double angle = 0;       ///< угол на дуге, градусы
    CTmcSensorMedium medium;    ///< среда узла
};

/// @brief Файл датчика. Читается по частям: `feed` добавляет новые байты файла, пока ядро считает.
class Sensor
{
public:
    std::string name;           ///< имя из задания
    Kind kind = Kind::Point;    ///< вид
    bool xKernel = false;       ///< X-ядро: Hz, Ex, Ey; иначе Ez, Hx, Hy
    std::string show;           ///< величины из задания, через запятую
    double freq = 0;            ///< FREQ задания, Гц
    double delta = 0;           ///< шаг сетки, м
    double dt = 0;              ///< подтакт, с
    double scale = 1;           ///< множитель U -> E
    std::string longName, timeName;     ///< единицы задания
    double longUnit = 1, timeUnit = 1;  ///< м и с в единице задания
    double arc[3] = {0, 0, 0};          ///< центр и радиус дуги, м
    double line[4] = {0, 0, 0, 0};      ///< концы отрезка, м
    std::vector<Place> places;  ///< точки
    Values t;                   ///< время, с
    /// Значения по столбцам: точка — U, SX, SY; дуга — U каждой точки; линия — мощность, Вт/м.
    std::vector<Values> column;

    /// @brief Разбирает очередную часть файла; недописанная последняя строка ждёт продолжения.
    /// @param[in] data  байты
    /// @param[in] size  их число
    void feed(const char *data, size_t size);
    /// Файл — действительно файл датчика и заголовок прочитан.
    bool valid() const { return m_valid && m_header; }

private:
    void parseLine(const char *s);
    std::string m_rest;
    bool m_first = true, m_valid = false, m_header = false;
};

/// Поле в точке датчика по времени.
struct Field
{
    Values t;               ///< время, с
    Values ex, ey, ez;      ///< E, В/м
    Values hx, hy, hz;      ///< H, А/м
    Values sx, sy;          ///< вектор Пойнтинга, Вт/м^2
    double impedance = TMC_SENSOR_Z0;   ///< волновое сопротивление среды, Ом
};

/// @brief Пересчитывает файл датчика-точки в поле.
/// @param[in] s          датчик вида `Kind::Point`
/// @param[in] amplitude  амплитуда входа: E и H умножаются на неё, S — на квадрат
Field field(const Sensor &s, double amplitude = 1);

/// @brief Модуль вектора по компонентам.
Values magnitude(const Values &a, const Values &b);

/// @brief Проекция вектора на его главную ось (направление наибольшей энергии) — сигнал со знаком.
/// @param[in]  a, b   компоненты
/// @param[out] angle  направление оси, градусы; nullptr — не нужно
/// @param[in]  like   другое поле той же волны: у оси два направления, берётся то, где знаки совпадают
Values principal(const Values &a, const Values &b, double *angle = nullptr, const Values *like = nullptr);

/// @brief Аналитический сигнал (преобразование Гильберта через спектр).
std::vector<std::complex<double>> analytic(const Values &u);

/// @brief Огибающая — модуль аналитического сигнала.
Values envelope(const Values &u);

/// @brief Мгновенная частота, Гц; NaN там, где огибающая ниже `relative` от наибольшей.
Values instantFrequency(const Values &u, double dt, double relative = 0.05);

/// @brief Мгновенная фаза, градусы от -180 до 180; NaN там, где огибающая ниже `relative` от наибольшей.
///
/// Это аргумент аналитического сигнала: 0 — на гребне сигнала, за период фаза растёт на 360 градусов.
Values instantPhase(const Values &u, double relative = 0.05);

/// @brief Накопленный интеграл по времени (метод трапеций).
Values accumulate(const Values &u, double dt);

/// @brief Скользящее среднее за время `window`.
Values smooth(const Values &u, double dt, double window);

/// Показатели импульса по сигналу и его огибающей.
struct Pulse
{
    double peak = NAN;      ///< наибольшее |u|
    double peakTime = NAN;  ///< его время, с
    double top = NAN;       ///< максимум огибающей
    double topTime = NAN;   ///< его время, с
    double arrival = NAN;   ///< приход: огибающая впервые достигла 10 % максимума, с
    double rise = NAN;      ///< фронт 10-90 % огибающей; у импульса без несущей — самого импульса, с
    double width = NAN;     ///< длительность на половине высоты огибающей; у импульса без несущей — самого импульса, с
    double centroid = NAN;  ///< центр энергии импульса, с
    double energy = NAN;    ///< интеграл u^2 dt
    double tail = NAN;      ///< доля энергии позже двух длительностей после максимума («звон»)
    double left = NAN;      ///< огибающая в конце записи относительно максимума
    double centre = NAN;    ///< средняя частота спектра энергии, Гц
    double low = NAN, high = NAN;   ///< полоса спектра по уровню -10 дБ, Гц
};
Pulse pulse(const Values &t, const Values &u, double dt);

/// Приход импульса: местный максимум огибающей.
struct Arrival
{
    double time = 0;    ///< с
    double level = 0;   ///< огибающая в максимуме
};
/// @brief Последовательные приходы (прямая волна и отражения).
/// @param[in] floorDb  порог относительно наибольшего, дБ
/// @param[in] apart    наименьшее расстояние между приходами, с
/// @param[in] most     наибольшее число
std::vector<Arrival> arrivals(const Values &t, const Values &env, double floorDb, double apart, int most = 20);

/// @brief Разделяет поле на волны, идущие вдоль направления и навстречу ему.
///
/// E+ = (E + Z*H)/2, E- = (E - Z*H)/2 — точно для плоской волны вдоль `degrees`.
/// @param[in]  f        поле
/// @param[in]  degrees  направление, градусы от оси X
/// @param[out] forward, backward  волны вдоль и навстречу, В/м
void split(const Field &f, double degrees, Values &forward, Values &backward);

/// @brief Направление среднего потока энергии: угол вектора интеграла S dt, градусы; NaN — потока нет.
double flowAngle(const Field &f, double *density = nullptr);

/// Сходство формы двух сигналов.
struct Match
{
    double fidelity = NAN;  ///< наибольшая нормированная взаимная корреляция, 0…1
    double delay = NAN;     ///< сдвиг a относительно b при ней, с
    bool inverted = false;  ///< форма перевёрнута
};
/// @brief Коэффициент верности формы и задержка по взаимной корреляции.
/// @param[in] ta, a  сигнал и его первое время
/// @param[in] tb, b  эталон и его первое время
/// @param[in] dt     общий шаг времени, с
Match match(double ta, const Values &a, double tb, const Values &b, double dt);

/// @brief Производная по времени.
Values derivative(const Values &u, double dt);

/// Комплексный спектр с фазой от t = 0.
struct Spectrum
{
    double df = 0;      ///< шаг, Гц; частота точки k = k*df
    std::vector<std::complex<double>> value;    ///< интеграл u*exp(-i*2*pi*f*t) dt
};
Spectrum spectrum(double t0, const Values &u, double dt, double fMax, int count);

/// Где по частоте сосредоточен импульс.
struct Band
{
    double peak = NAN;      ///< частота наибольшей амплитуды, Гц
    double centre = NAN;    ///< средняя частота по энергии, Гц
    double low3 = NAN, high3 = NAN;     ///< полоса вокруг максимума по уровню -3 дБ, Гц; снизу она может доходить до 0
    double low10 = NAN, high10 = NAN;   ///< то же по уровню -10 дБ
    double low90 = NAN, high90 = NAN;   ///< между ними 90 % энергии: по 5 % ниже и выше
};
/// @brief Полоса импульса по спектру; спектр должен охватывать все частоты сигнала.
Band band(const Spectrum &s);

/// Передаточная функция «датчик / вход».
struct Transfer
{
    Values gain;    ///< модуль, дБ
    Values phase;   ///< непрерывная фаза, градусы
    Values delay;   ///< групповое время, с
};
/// @brief Отношение спектров; вне полосы эталона (ниже `relative` от его максимума) — NaN.
Transfer transfer(const Spectrum &a, const Spectrum &b, double relative = 0.01);

/// Порт в файле сигналов `.t`.
struct Port
{
    int block = 0;      ///< номер блока
    double width = 0;   ///< ширина порта, м; 0 — в файле её нет
    Values up, uo;      ///< падающая и отражённая волны
};
/// Сигналы портов файла `.t`.
struct Ports
{
    Values t;                   ///< время, с
    std::vector<Port> port;     ///< порты
    /// Порт с наибольшей энергией падающей волны; -1 — волны нет.
    int source() const;
};
/// @brief Читает содержимое `.t` целиком.
Ports readPorts(const char *data, size_t size);

/// @brief Приводит сигнал к чужой сетке времени (линейная интерполяция; вне записи — ноль).
Values resample(const Values &t, const Values &u, double t0, double dt, size_t count);

/// Показатели импульса по углу дуги.
struct ArcProfile
{
    std::vector<int> index;     ///< номер точки датчика
    Values angle;               ///< градусы, по возрастанию
    Values peak;                ///< наибольшее |E|, В/м
    Values energy;              ///< плотность энергии E^2/Z, Дж/м^2
    Values width, arrival, centre;  ///< длительность, приход (с), средняя частота (Гц)
    Values fidelity;            ///< сходство формы с направлением наибольшей энергии, 0…1
    int best = -1;              ///< направление наибольшей энергии; -1 — волна не пришла
};
/// @brief Обрабатывает сигналы всех точек дуги.
/// @param[in] s          датчик вида `Kind::Arc`
/// @param[in] amplitude  множитель поля
ArcProfile arcProfile(const Sensor &s, double amplitude = 1);

/// Фазовый центр, найденный по фазе поля на дуге.
struct Centre
{
    bool found = false;     ///< хватило точек и решение сошлось
    double x = 0, y = 0;    ///< координаты, м
    double error = 0;       ///< среднеквадратичное расхождение фронта с окружностью, м
};
/// @brief Подбирает точку, от которой фронт волны одной частоты расходится окружностью.
/// @param[in] field    комплексные амплитуды `patternAt`
/// @param[in] freq     их частота, Гц
/// @param[in] levelDb  берутся углы главного лепестка не ниже этого уровня
Centre phaseCentre(const Sensor &s, const ArcProfile &a, const std::vector<std::complex<double>> &field, double freq, double levelDb = -10);

/// Таблица значений для картины и поверхности.
struct Grid
{
    int nx = 0, ny = 0;         ///< столбцов и строк
    double x0 = 0, dx = 0;      ///< первый столбец и шаг
    double y0 = 0, dy = 0;      ///< первая строка и шаг
    std::vector<float> v;       ///< значения по строкам
    float at(int i, int j) const { return v[size_t(j) * size_t(nx) + size_t(i)]; }
};
/// Величина на картине.
enum class Show { Signed, Envelope, Decibels };
/// @brief Время — угол: в ячейку попадает наибольшее по модулю значение.
/// @param[in] from, to  участок времени, с
/// @param[in] rows      наибольшее число строк по времени
Grid timeAngle(const Sensor &s, const ArcProfile &a, double amplitude, Show show, double from, double to, int rows);
/// @brief Частота — угол, дБ относительно наибольшего.
Grid frequencyAngle(const Sensor &s, const ArcProfile &a, double fMax, int rows);
/// @brief Спектр в каждом направлении на одной частоте — диаграмма на радиусе дуги; фаза — от t = 0.
std::vector<std::complex<double>> patternAt(const Sensor &s, const ArcProfile &a, double freq);
/// @brief Уменьшает таблицу, сохраняя выбросы.
/// @param[in] levels  true — значения в дБ: остаётся наибольшее, а не наибольшее по модулю
Grid shrink(const Grid &g, int nx, int ny, bool levels);

} // namespace tmcsens

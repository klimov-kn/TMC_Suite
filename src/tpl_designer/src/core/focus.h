/// @file focus.h
/// @brief Сложение импульсов нескольких входов в заданной точке: задержки по геометрии и по предварительному расчёту.
///
/// Входов может быть сколько угодно, стоять они могут как угодно. Среда линейна, поэтому поле всех входов вместе
/// равно сумме полей, которые входы создают по одному: Σ w·u(t − τ). Отсюда способ в два прохода:
/// 1. предварительный расчёт — каждый вход излучает один, датчик записывает его импульс u;
/// 2. по записям находится время прихода каждого импульса, опоздавшие импульсы ждать нельзя, поэтому ранние
///    задерживаются до самого позднего: τ = max(t) − t, и сумма известна ещё до основного расчёта.
/// Так учтено всё, что есть в задании: длина рупоров и дисперсия в них, диэлектрики, плазма, отражения.
#pragma once

#include "project.h"

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVector>

#include <vector>

namespace tpl {

/// Входы, которые складывают импульсы: активные, а если их нет — выбранные для возбуждения по очереди.
QVector<int> focusPorts(const Project &p);

/// Середина входа, мм.
QPointF portCenter(const Project &p, const Port &port);

/// @brief Общий импульс входов: тот, что излучается раньше других, с наибольшей из амплитуд.
///
/// Повторное применение задержек начинается с него же, поэтому задержки не накапливаются.
Signal commonPulse(const Project &p, const QVector<int> &ports);

/// @brief Задержки по геометрии для точки: τ = (R_max − R)/c.
/// @param[in] lead  вынос излучающего раскрыва перед входом вдоль его оси, мм (длина рупора)
/// @return нс, по порядку `ports`; у самого далёкого входа ноль.
QVector<double> pointDelays(const Project &p, const QVector<int> &ports, const QPointF &target, double lead = 0);
/// @brief Задержки по геометрии для луча: волны складываются вдали в направлении `degrees` от оси X.
QVector<double> beamDelays(const Project &p, const QVector<int> &ports, double degrees, double lead = 0);

/// @brief Сдвигает сигнал на `tau`, нс: и огибающую, и несущую.
///
/// Вход излучает Amp(t)·sin(2πft − Faza): Faza у ядра — запаздывание (`CTmcRTHNodeDiel::dFaza`). Сдвиг одного центра
/// импульса оставил бы несущую на месте, и импульсы складывались бы не в фазе, поэтому Faza растёт на 2πfτ.
/// @param[in] freq  FREQ задания, ГГц
/// @return false — сигнал задан своей формулой Amp(t, f), сдвинуть её нельзя.
bool delaySignal(Signal *s, double tau, double freq);

/// @brief Ставит входам общий импульс с задержками и весами.
/// @param[in] delays, weights  по порядку `ports`; пустые веса — единицы
/// @return Пустая строка или причина отказа; при отказе задание не меняется.
QString applyDelays(Project *p, const QVector<int> &ports, const QVector<double> &delays, const QVector<double> &weights = {});

/// @brief Задание предварительного расчёта `<имя>_pre`: входы излучают общий импульс по одному, пишутся только датчики.
/// @param[out] error  причина, по которой расчёт невозможен
Project preliminaryProject(const Project &p, const QVector<int> &ports, QString *error);
/// Файл датчика, записанный предварительным расчётом для входа `port`.
QString preliminaryFile(const Project &p, int port, const QString &sensor);

/// Шаг задания «по датчикам»: куда складываются импульсы и с какими задержками.
struct FocusStep
{
    int sensor = 0;             ///< номер датчика (`Sensor::id`)
    QVector<double> delays;     ///< по порядку входов, нс
};
/// Имя задания «по датчикам»; задание, в котором такие шаги уже есть, сохраняет своё.
QString stepsTaskName(const Project &p);
/// Основа имён файлов шага датчика `sensor`: `<имя>_<датчик>`.
QString stepName(const Project &p, const QString &sensor);
/// @brief Одно задание, в котором у каждого датчика свой шаг `#STEP`: свои задержки, свой датчик, свои файлы.
///
/// Геометрия и веса у шагов общие. Топология и поля выводятся: шаги считают, чтобы смотреть поле.
/// @param[out] files  файлы падающей волны `.sig`, если входы заданы файлами
/// @param[out] error  причина отказа; тогда текст пуст
QString stepsTask(const Project &p, const QVector<int> &ports, const QVector<FocusStep> &steps, const QVector<double> &weights,
                  QMap<QString, QByteArray> *files, QString *error);
/// То же задание моделью: шаги — `Project::signalSteps`.
Project stepsProject(const Project &p, const QVector<int> &ports, const QVector<FocusStep> &steps, const QVector<double> &weights,
                     QString *error);

/// Второй луч решётки входов.
struct SideBeam
{
    double angle = 0;           ///< направление от оси X, градусы
    double level = 0;           ///< наибольшее поле относительно главного луча
};
/// @brief Лучи, которые появляются кроме главного, когда входы стоят реже длины волны.
///
/// Складываются импульсы с их огибающими: на дуге, проходящей через цель, ищутся побочные максимумы суммы. Диаграмма
/// самих рупоров не учитывается, поэтому уровень — оценка. Для сигналов из файла оценки нет.
/// @param[in] target   цель, мм; вдали — точка на луче на большом расстоянии
/// @param[out] main    направление главного луча, градусы
/// @param[out] spacing среднее расстояние между соседними входами, мм
QVector<SideBeam> sideBeams(const Project &p, const QVector<int> &ports, const QVector<double> &delays, const QVector<double> &weights,
                            const QPointF &target, double lead, double *main, double *spacing);

/// Импульс одного входа в датчике: E, В/м. У ядра H составляющая одна, у X — две.
struct FocusWave
{
    double t0 = 0;                      ///< время первого значения, нс
    double dt = 0;                      ///< шаг, нс
    std::vector<double> a, b;           ///< составляющие
    QPointF plus;                       ///< X-ядро: куда смотрит E, когда Hz > 0; отсюда знак кривой
};

/// @brief Читает точечный датчик из файла `.sns`.
/// @return false — файла нет, он неполный или датчик не точка.
bool readFocusWave(const QString &path, FocusWave *w, double *end = nullptr);

/// Времена прихода и задержки по предварительному расчёту.
struct FocusTimes
{
    QVector<double> arrival;    ///< приход максимума огибающей с уточнением по форме импульса, нс
    QVector<double> delay;      ///< max(arrival) − arrival, нс
};

/// @brief Находит задержки, при которых импульсы складываются в фазе.
///
/// Сдвиг между импульсами — по наибольшей взаимной корреляции: она учитывает и огибающую, и несущую.
/// @param[in] weights  импульсы с нулевым весом на опорный не влияют
FocusTimes measuredDelays(const QVector<FocusWave> &waves, const QVector<double> &weights = {});

/// @brief Сумма импульсов с задержками и весами: поле, которое даст расчёт всех входов вместе.
FocusWave superpose(const QVector<FocusWave> &waves, const QVector<double> &delays, const QVector<double> &weights = {});

/// Наибольшее |E| и его время, нс.
double focusPeak(const FocusWave &w, double *time = nullptr);
/// Значения вдоль главного направления поля: по ним рисуется график.
std::vector<double> focusValues(const FocusWave &w);

} // namespace tpl

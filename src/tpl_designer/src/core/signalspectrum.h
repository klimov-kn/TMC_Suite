/// @file signalspectrum.h
/// @brief Полоса сигнала порта и поле, которое он создаёт внутри волновода.
///
/// Часть ядра TPL Designer. Полоса нужна проверке задания: у импульса верхняя частота выше `FREQ`, и точность сетки,
/// и отсечку волновода надо смотреть по ней. Поле внутри волновода показывает предпросмотр порта.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#signal-spectrum
#pragma once

#include "project.h"
#include "sigfile.h"

#include <QVector>

namespace tpl {

/// @brief Полоса сигнала порта по уровню -20 дБ от максимума спектра.
///
/// Файл — `waveBand`; непрерывный сигнал — одна частота; гауссов импульс — f -+ 1.517/(pi*tau); плавный (огибающая
/// 0.5+0.5cos) — f -+ 1.65/T; прямоугольный — f -+ 3.18/T; своя огибающая — по спектру посчитанного сигнала.
/// @param[in] s        сигнал порта.
/// @param[in] fGHz     частота шага, ГГц.
/// @param[in] timeMax  время счёта, нс (для своей огибающей).
/// @return Полоса, ГГц; `known == false`, если формула не разбирается или сигнала нет.
Band signalBand(const Signal &s, double fGHz, double timeMax);

/// @brief Полоса всех импульсов задания: порты активные и из очереди возбуждений, все частоты шагов.
/// @param[in] p  задание.
/// @return Объединение полос портов с импульсом (формулой или файлом); непрерывные сигналы не входят.
Band pulseBand(const Project &p);

/// @brief Волна H10 внутри волновода, которую создаёт падающая волна порта.
struct GuideWave {
    QVector<double> samples;    ///< поле в сечении, отсчёты с тем же шагом; 1 — волна единичной амплитуды на частоте согласования
    double below = 0.0;         ///< доля энергии сигнала ниже отсечки H10
    double above = 0.0;         ///< доля энергии сигнала выше отсечки H20
    double peak = 0.0;          ///< наибольшее |поле|
    bool valid() const { return !samples.isEmpty(); }
};

/// @brief Считает поле волны H10 на расстоянии `zMm` от порта.
///
/// Порт ядра согласован на `fMatch`: его проводимость y0 = beta(fMatch)/(omega mu) от частоты не зависит, проводимость
/// волновода y(f) = beta(f)/(omega mu) — зависит. Спектр сигнала умножается на 2*y0/(y0 + y(f)) и на
/// exp(-j*beta(f)*z); ниже отсечки beta = -j*alpha, волна затухает. Дисперсия сетки не учитывается.
/// @param[in] a       падающая волна порта, отсчёты с шагом `dt`.
/// @param[in] dt      шаг, нс.
/// @param[in] fMatch  частота согласования (`FREQ`), ГГц.
/// @param[in] fc      отсечка H10, ГГц.
/// @param[in] zMm     расстояние от порта, мм.
/// @param[in] eps     проницаемость заполнения.
/// @param[in] tones   сигнал — набор тонов: порт-мультиплексор согласован на каждом, множителя порта нет.
/// @return Поле; пусто, если `fMatch` не выше отсечки (порт согласовать не с чем) или данных нет.
GuideWave guideWave(const QVector<double> &a, double dt, double fMatch, double fc, double zMm, double eps, bool tones = false);

/// @brief Амплитудный спектр сигнала с дополнением нулями до удвоенной длины.
/// @param[in]  a   отсчёты, число — степень двойки.
/// @param[out] re  действительная часть, 2*a.size() значений.
/// @param[out] im  мнимая часть.
void signalSpectrum(const QVector<double> &a, QVector<double> *re, QVector<double> *im);

} // namespace tpl

/// @file spinkeep.h
/// @brief Чтение счётчика без потери знаков, которых в поле не видно.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
#pragma once

#include <QDoubleSpinBox>

#include "lang.h"
#include "project.h"

#include <algorithm>
#include <cmath>

/// Берёт значение поля, только если его правили.
///
/// Поле показывает три-четыре знака, а в задании их бывает больше: DELTA = 0.29459,
/// eps = 0.3363398078. Если при любой правке переписывать в модель всё, что видно в полях,
/// правка имени молча округляла бы сетку и проницаемость. Поэтому: поле показывает то
/// же, что показало бы для прежнего значения, — значит, его не трогали, и остаётся
/// прежнее, со всеми знаками.
/// @param[in] box      поле
/// @param[in] current  значение, которое сейчас в модели
/// @return `current`, если поле не меняли; иначе — число из поля.
inline double takeSpin(const QDoubleSpinBox *box, double current)
{
    const double k = std::pow(10.0, box->decimals());
    const double shown =
        std::round(std::clamp(current, box->minimum(), box->maximum()) * k) / k;
    return std::fabs(box->value() - shown) < 0.5 / k ? current : box->value();
}

/// @brief Длительность импульса для поля окна, нс: у гауссова — на половине высоты, у остальных — от начала до конца.
inline double shownDuration(const tpl::Signal &s)
{
    return s.shape == tpl::SignalShape::Gaussian ? s.duration * tpl::kHalfHeight : s.duration;
}

/// @brief Момент импульса для поля окна, нс: у плавного — начало, у остальных — центр.
inline double shownCenter(const tpl::Signal &s)
{
    return s.shape == tpl::SignalShape::Smooth ? std::max(0.0, s.center - s.duration / 2) : s.center;
}

/// @brief Во сколько раз число в поле ширины больше tau: у гауссовых форм поле показывает ширину на половине высоты.
inline double widthFactor(tpl::Waveform k)
{
    return k == tpl::Waveform::GaussRf || k == tpl::Waveform::GaussVideo ? tpl::kHalfHeight : 1.0;
}

/// @brief Ширина формы из файла для поля окна, нс.
inline double shownWidth(const tpl::Waveshape &w)
{
    return w.width * widthFactor(w.kind);
}

/// @brief Возвращает tau по полю ширины; непоправленное поле — исходное число без округления.
/// @param[in] box   поле ширины
/// @param[in] kind  выбранная форма
/// @param[in] tau   tau, которое было в модели, нс
inline double widthFromField(const QDoubleSpinBox *box, tpl::Waveform kind, double tau)
{
    const double was = tau * widthFactor(kind), now = takeSpin(box, was);
    return now == was ? tau : now / widthFactor(kind);
}

/// @brief Подпись поля начала формы из файла.
inline QString startLabel(tpl::Waveform k)
{
    return k == tpl::Waveform::Smooth ? tpl::tr("Задержка (начало):", "Delay (start):") : tpl::tr("Начало сигнала:", "Signal start:");
}

/// @brief Подпись поля длительности формы из файла.
inline QString durationLabel(tpl::Waveform k)
{
    return k == tpl::Waveform::Smooth ? tpl::tr("Длительность (от начала до конца):", "Duration (start to end):")
                                      : tpl::tr("Длительность посылки:", "Burst duration:");
}

/// @brief Подпись поля ширины: говорит, где она измерена.
inline QString widthLabel(tpl::Waveform k)
{
    return k == tpl::Waveform::Monocycle ? tpl::tr("Постоянная tau:", "Constant tau:")
                                         : tpl::tr("Длительность на половине высоты:", "Duration at half height:");
}

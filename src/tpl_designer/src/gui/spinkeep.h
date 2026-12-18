/// @file spinkeep.h
/// @brief Чтение счётчика без потери знаков, которых в поле не видно.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
#pragma once

#include <QDoubleSpinBox>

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

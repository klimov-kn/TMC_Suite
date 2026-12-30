/// @file curveerrors.h
/// @brief Ошибка в подписи кривой: где она нарисована и окно с пояснением (MFC).
#pragma once

#include "curveerror.h"

#include <QList>
#include <QPointF>
#include <QRectF>

/// Ошибка и место её подписи на экране.
struct CurveFault
{
    tmcerr::Fault fault;
    QRectF        row;      ///< строка подписи, пиксели окна
};

/// @brief Показывает, почему кривой нет и что сделать.
/// @param[in] faults  все ошибки графика
/// @param[in] curve   номер кривой, на подписи которой щёлкнули
void TmcShowCurveFaults(CWnd *pParent, const QList<CurveFault> &faults, int curve);

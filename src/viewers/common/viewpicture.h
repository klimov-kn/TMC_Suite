// viewpicture.h — главный график вьювера как векторный рисунок.

/// @file viewpicture.h
/// @brief Главный график окна для записи в SVG и PDF.
///
/// Часть модуля «Общие средства вьюверов». Подключают программы: им доступна печать `tmc_gui_common`.
#pragma once

#include <QWidget>

#include "chartexport.h"
#include "printsupport.h"

/// @brief Рисунок, как при печати, на белом фоне.
/// @param[in] view    вид
/// @param[in] widget  область, где он показан; после записи перерисовывается — подгонка меняла размеры графика
/// @param[in] fit     размер рисунка вместе с подписями; берётся не меньше области
inline VectorPicture viewPicture(CScrollView *view, QWidget *widget, const QSize &fit)
{
    const auto paint = [view, widget](QPainter &p, QPaintDevice *device, double) {
        tmcprint::drawView(&p, device, view);
        widget->update();
    };
    return {fit.expandedTo(widget->size()), paint, 2};
}

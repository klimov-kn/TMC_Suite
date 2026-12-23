// markerlink.h — связь маркеров с видом вьювера.

/// @file markerlink.h
/// @brief Подключение маркеров (`GraphMarkers`) к виду TMCGROUT, TMCROS или TMC_DN.
///
/// Часть модуля «Общие средства вьюверов». Подключается в главном окне вьювера после заголовков
/// документа и вида.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#markers
#pragma once

#include "graphmarkers.h"
#include "axisnames.h"
#include "curvename.h"
#include "markeraccess.h"

/// @brief Читает график вида для маркеров.
/// @tparam View  `CTMCGROUTView` любого вьювера
/// @param[in] view  вид
/// @param[in] time  true — аргумент кривых — время
/// @return Кривые, имена, область и подписи осей. Без подписи кривая называется своим номером.
template <class View>
MarkerGraph tmcMarkerGraph(View *view, bool time)
{
    MarkerGraph g;
    g.curves = TmcMarkerAccess::Curves(view);
    g.frame = TmcMarkerAccess::Frame(view);
    g.xName = tmcAxisName(TmcMarkerAccess::NameX(view));
    g.yName = tmcAxisName(TmcMarkerAccess::NameY(view));
    g.time = time;
    for (const tmcmark::Curve &c : g.curves) {
        g.names << tmcCurveName(view->GetDocument()->grdoc, c.id);
    }
    return g;
}

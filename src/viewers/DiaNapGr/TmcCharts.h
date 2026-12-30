/// @file TmcCharts.h
/// @brief Виды графиков 5.2 этой программы для окна графиков (chartwindow.h).
#pragma once

#include "chartwindow.h"

class CTMCGROUTView;

/// @brief Виды графиков; порядок — порядок пунктов меню.
/// @param[in] v  вид документа; nullptr — нужны только названия
std::vector<tmcchart::Kind> TmcCharts(CTMCGROUTView *v);
/// @brief Отпечаток данных документа; 0 — данные сейчас пересчитываются.
size_t TmcChartStamp(CTMCGROUTView *v);

/// @file FldCharts.h
/// @brief Графики поля 5.2 для FieldView: профиль, сигнал в точке, карта максимумов, разность, плазма и потери.
#pragma once

#include "chartwindow.h"

class CFldViewView;

/// @brief Перечень графиков поля; при `v == nullptr` — только названия для меню.
std::vector<tmcchart::Kind> FldCharts(CFldViewView *v);

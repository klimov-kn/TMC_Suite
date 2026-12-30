/// @file sensorcharts.h
/// @brief Графики датчиков поля: точка, линия, дуга (MFC). Общее для TMCROS и дальнего датчика TMC_DN.
#pragma once

#include "chartwindow.h"
#include "sensorfiles.h"

namespace tmcchart {

/// @brief Датчики-точки и линии: 20 графиков и таблица величин.
/// @param[in] files  файлы сигналов `.t`, рядом с которыми лежат `.sns`
Kind sensorKind(int id, const std::function<QStringList()> &files);
/// @brief Дуга датчиков: диаграммы, длительность, приход, карты время-угол и частота-угол.
Kind arcKind(int id, const std::function<QStringList()> &files);

} // namespace tmcchart

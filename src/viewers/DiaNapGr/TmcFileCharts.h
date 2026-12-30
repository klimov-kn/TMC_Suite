/// @file TmcFileCharts.h
/// @brief Команды TMC_DN, которым нужен файл, а не документ: все частоты, ЭПР, дальний датчик.
#pragma once

#include <QString>

/// @brief Спрашивает файл ДН любой частоты и открывает документ со всеми частотами расчёта.
void TmcOpenAllFrequencies();
/// @brief ЭПР по файлам `.t`: расчёт с объектом минус пустая сцена.
/// @param[in] file  файл `.t`; пусто — спросить
void TmcOpenEcho(const QString &file = QString());
/// @brief Сигнал на большом расстоянии по файлам ДН на многих частотах.
void TmcOpenFar();

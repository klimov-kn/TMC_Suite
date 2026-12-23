// radiation.h — излучённая мощность по файлам диаграммы направленности.

/// @file radiation.h
/// @brief Доля падающей мощности, вышедшая через контур ДН: по файлам `.DAT` и `.t` того же расчёта.
///
/// Часть модуля «Общие средства вьюверов». Мощность — поток через контур, который ядро записывает для ДН
/// (`tmcfar::contourPower`); падающая — по волне порта в том же окне накопления. Файлы только читаются.
#pragma once

#include <QString>

#include <vector>

#include "taskinfo.h"

/// @brief Излучённая мощность на частотах файлов ДН.
struct Radiated
{
    std::vector<double> freq;   ///< частоты, ГГц, по возрастанию
    std::vector<double> part;   ///< доля падающей мощности
    QString problem;            ///< почему доли нет или ей нельзя верить; пусто — всё в порядке
};

/// @brief Находит файлы ДН расчёта и считает излучённую мощность.
/// @param[in] matrixFile  путь к файлу `.s`
/// @param[in] task        его задание
/// @return Пустые списки и пустое `problem` — в этом расчёте ДН не было
Radiated radiatedPower(const QString &matrixFile, const TaskFile &task);

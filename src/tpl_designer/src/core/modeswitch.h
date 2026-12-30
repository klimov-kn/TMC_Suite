/// @file modeswitch.h
/// @brief Перевод готового задания в другую моду: ядро H <-> ядро X, волновод остаётся тем же волноводом.
///
/// Один и тот же металлический волновод в ядрах задаётся по-разному. В H-моде чертёж — сечение по
/// широкой стенке a, стенки `METAL`. В X-моде — сечение по узкой стенке b, стенки `MAGNETIC`, а ширину a
/// заменяет плазма с критической частотой fкр = c/2a. Функции чистые: чертёж меняет вызывающий.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#mode-switch
#pragma once

#include "project.h"

#include <QString>
#include <QStringList>

namespace tpl {

/// Что нарисовано — от этого зависит, как переводить.
enum class ModeScene {
    Empty,     ///< нет ни входов, ни фигур: меняется только ядро
    Waveguide, ///< прямой закрытый волновод со слоями во всё сечение: переводится полностью
    PlaneWave, ///< плоская волна: тела меняют материал, поляризация становится другой
    Antenna,   ///< волновод с выходом в пространство: сама программа не переводит
    Complex    ///< волновод, который меняется поперёк чертежа: другого сечения по нему не построить
};

/// Итог перевода.
struct ModeSwitch {
    bool ok = false;      ///< \ref project готов; false — причина в \ref refusal
    ModeScene scene = ModeScene::Empty; ///< что распознано
    Project project;      ///< задание в другой моде
    QStringList changes;  ///< что заменено
    QStringList notes;    ///< о чём помнить
    QString refusal;      ///< почему не переведено
    double cutoff = 0.0;  ///< критическая частота волновода, ГГц (Waveguide)
    double wide = 0.0;    ///< широкая стенка a, мм (Waveguide)
    double narrow = 0.0;  ///< узкая стенка b, мм (Waveguide)
};

/// @brief Переводит задание в другую моду: H -> X или X -> H, смотря какое ядро в нём стоит.
/// @param[in] p       задание
/// @param[in] narrow  узкая стенка b для H -> X, мм; 0 — взять 10/23 от a. На ответ не влияет: поле вдоль b не меняется.
/// @return Новое задание со списком замен или причина отказа.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#mode-switch
ModeSwitch switchMode(const Project &p, double narrow = 0.0);

} // namespace tpl

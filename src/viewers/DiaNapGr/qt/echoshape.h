// echoshape.h — геометрия цели для полярной диаграммы ЭПР.

/// @file echoshape.h
/// @brief Форма цели, её поворот и сторона входа: читаются из заданий `.tpl`, лежащих рядом с файлами `.t` или папкой выше.
///
/// Часть модуля «Вьювер TMC_DN». Файлы только читаются. Объект — фигуры, которых нет в задании пустой сцены и которые
/// не касаются края области. В какую сторону он поворачивается, определяется по координатам двух поворотов: TPL Designer
/// крутит цель против часовой стрелки, комплект «ЭПР и радиолокационный портрет» — по часовой.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#echo
#pragma once

#include <QColor>
#include <QList>
#include <QPainterPath>

#include "echoseries.h"

QT_BEGIN_NAMESPACE
class QPainter;
QT_END_NAMESPACE

/// @brief Геометрия одной цели при угле 0.
struct EchoShape
{
    /// @brief Одна фигура.
    struct Part
    {
        /// Контур, мм; ось Y вверх, начало — на оси поворота.
        QPainterPath path;
        /// false — ломаная: только линия.
        bool filled = true;
        /// Цвет материала.
        QColor color;
    };

    /// Фигуры; пусто — задание не найдено.
    QList<Part> parts;
    /// Наибольшее расстояние от оси поворота, мм.
    double radius = 0;
    /// Направление от цели ко входу, градусы против часовой стрелки от оси X.
    double facing = 180;
    /// Поворот цели при росте угла: +1 — против часовой стрелки, -1 — по часовой.
    int turn = 1;
    /// false — направление поворота по заданию не определяется (один угол или круглая цель), `turn` принят равным +1.
    bool turnKnown = false;

    /// @brief Сообщает, есть ли что рисовать.
    /// @return true — геометрия прочитана.
    bool valid() const { return !parts.isEmpty() && radius > 0; }
    /// @brief Рисует цель.
    /// @param[in,out] p       кисть
    /// @param[in]     centre  место оси поворота
    /// @param[in]     size    радиус цели на рисунке, точки
    /// @param[in]     paper   true — печать на белом листе
    void paint(QPainter &p, const QPointF &centre, double size, bool paper) const;
};

/// @brief Читает геометрию цели.
///
/// Задание ищется в папке цели и в папке над ней: `<имя файла .t>.tpl`, иначе шаг со строкой `FILE <имя файла .t>` в других заданиях.
/// @param[in] target  цель с заполненными именами файлов
/// @return Геометрия; `valid()` = false — задания рядом нет или объекта в нём не найдено.
EchoShape readEchoShape(const EchoTarget &target);

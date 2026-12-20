// smithwidget.h — круговая диаграмма (диаграмма Смита) для коэффициентов отражения.

/// @file smithwidget.h
/// @brief Диаграмма Смита: сетки Z и Y, окружность КСВ; кривые и маркеры — в `roundwidget.h`.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#pragma once

#include "roundwidget.h"
#include "smithtools.h"

/// @brief Сетка диаграммы. Числа хранятся в настройках — менять нельзя.
enum SmithGrid
{
    /// Линии постоянных r и x.
    SMITH_GRID_Z = 0,
    /// Линии постоянных g и b.
    SMITH_GRID_Y = 1,
    /// Обе сетки.
    SMITH_GRID_ZY = 2
};

/// @brief Виджет диаграммы Смита.
///
/// Точка плоскости — коэффициент отражения, параметр точек — частота, ГГц.
class SmithWidget : public RoundWidget
{
    Q_OBJECT

public:
    using RoundWidget::RoundWidget;

    /// @brief Выбирает сетку.
    /// @param[in] grid  вид сетки
    void setGrid(SmithGrid grid);
    /// @brief Задаёт окружность постоянного КСВ.
    /// @param[in] vswr  КСВ; не больше 1 — окружности нет
    void setVswr(double vswr);

protected:
    /// @brief Рисует линии r, x, g, b, их подписи и окружность КСВ.
    /// @param[in,out] p  кисть
    /// @param[in]     c  место и краски
    void paintGrid(QPainter &p, const Canvas &c) const override;
    /// @brief Самая длинная подпись x.
    /// @return Текст.
    QString rimLabel() const override { return QStringLiteral("-0.15"); }

private:
    /// Сетка.
    SmithGrid m_grid = SMITH_GRID_Z;
    /// КСВ окружности.
    double m_vswr = 0;
};

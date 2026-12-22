// phasewindows.h — фазы в TMC_DN: фазовая диаграмма и фазы излучателей.
//
// Главный график TMC_DN показывает только модуль ДН. Фазу arg F программа считает вместе с
// модулем и пишет в листинг; здесь она выводится на график, без нового расчёта.

/// @file phasewindows.h
/// @brief Окна «Фазовая диаграмма» и «Фазы излучателей».
///
/// Часть модуля «Вьювер TMC_DN». Окна следят за документом: после нового расчёта ДН графики
/// перестраиваются. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#phase
#pragma once

#include "curvewindow.h"

#include <QColor>

#include <functional>
#include <vector>

/// @brief Одна решётка документа: диаграмма на сетке углов графика и излучатели.
struct ArrayData
{
    /// Номер кривой в документе.
    int id = 0;
    /// Частота, ГГц.
    double freq = 0;
    /// Наибольшее |F| диаграммы: `modulus` — в долях него.
    double top = 1;
    /// КНД двумерной задачи, разы; NaN — не рассчитан.
    double directivity = qQNaN();
    /// Цвет кривой на графике.
    QColor color;
    /// Подпись кривой или её номер.
    QString name;
    /// Углы, градусы (от оси X против часовой стрелки).
    std::vector<double> angle;
    /// Модуль ДН, отнесённый к своему максимуму: величина обычного графика в нормированных видах оси Y.
    std::vector<double> modulus;
    /// Фаза ДН arg F, радианы; NaN — в нуле диаграммы.
    std::vector<double> phase;
    /// Координаты X излучателей, мм.
    std::vector<double> x;
    /// Координаты Y излучателей, мм.
    std::vector<double> y;
    /// Амплитуды излучателей.
    std::vector<double> amplitude;
    /// Фазы излучателей, градусы.
    std::vector<double> excitation;
};

/// Источник данных: читает решётки документа заново.
using ArraySource = std::function<std::vector<ArrayData>()>;

/// @brief Окно «Фазовая диаграмма»: arg F от угла, в градусах или радианах, в пределах +-180° или непрерывно.
class PhasePatternWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @brief Строит окно и следит за данными.
    /// @param[in] source  источник решёток
    /// @param[in] stamp   отпечаток данных (см. `CurveWindow::follow`)
    /// @param[in] parent  окно программы
    PhasePatternWindow(const ArraySource &source, const std::function<size_t()> &stamp, QWidget *parent);

private:
    /// @brief Строит кривые по прочитанным данным.
    /// @param[in] keepZoom  true — сохранить масштаб, выбранный колесом
    void rebuild(bool keepZoom);

    /// Прочитанные решётки.
    std::vector<ArrayData> m_arrays;
    /// Единицы: 0 — градусы, 1 — радианы.
    QComboBox *m_units;
    /// Непрерывный вид.
    QCheckBox *m_continuous;
};

/// @brief Окно «Фазы излучателей»: фаза или амплитуда возбуждения по номеру, координате X или Y.
class EmitterWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @brief Строит окно и следит за данными.
    /// @param[in] source  источник решёток
    /// @param[in] stamp   отпечаток данных (см. `CurveWindow::follow`)
    /// @param[in] parent  окно программы
    EmitterWindow(const ArraySource &source, const std::function<size_t()> &stamp, QWidget *parent);

private:
    /// @brief Строит кривые по прочитанным данным.
    /// @param[in] keepZoom  true — сохранить масштаб, выбранный колесом
    void rebuild(bool keepZoom);

    /// Прочитанные решётки.
    std::vector<ArrayData> m_arrays;
    /// Величина: 0 — фаза, 1 — непрерывная фаза, 2 — амплитуда.
    QComboBox *m_value;
    /// Абсцисса: 0 — номер излучателя, 1 — X, 2 — Y.
    QComboBox *m_axis;
};

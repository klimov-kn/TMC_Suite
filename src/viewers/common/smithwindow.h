// smithwindow.h — окно «Диаграмма Смита».

/// @file smithwindow.h
/// @brief Окно диаграммы Смита: выбор сетки, КСВ и сопротивления входа, таблица маркеров, печать.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает данные и
/// следит за ними: пока ядро считает, на кривой появляются новые точки. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#pragma once

#include <functional>

#include "roundwindow.h"
#include "smithwidget.h"

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
QT_END_NAMESPACE

/// @brief Данные диаграммы.
struct SmithData
{
    /// Кривые отражения.
    QList<RoundCurve> curves;
    /// Имена кривых документа, которые на диаграмму не выводятся (передача, выражения).
    QStringList skipped;
};

/// @brief Настройки окна; хранит их программа.
struct SmithSettings
{
    /// Сетка (`SmithGrid`).
    int grid = SMITH_GRID_Z;
    /// КСВ окружности; 1 — окружности нет.
    double vswr = 2;
    /// Волновое сопротивление входа, Ом; 0 — не задано, омы не показываются.
    double z0 = 0;
};

/// @brief Окно «Диаграмма Смита»; таблица маркеров, копирование и печать — в `roundwindow.h`.
class SmithWindow : public RoundWindow
{
    Q_OBJECT

public:
    /// Источник данных: читает кривые документа заново.
    using Source = std::function<SmithData()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    источник данных
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    SmithWindow(const Source &source, const std::function<size_t()> &stamp, const SmithSettings &settings,
                const std::function<void(const SmithSettings &)> &save, QWidget *parent);

    /// @brief Возвращает диаграмму.
    /// @return Виджет; принадлежит окну.
    SmithWidget *chart() const { return m_chart; }

private:
    /// @brief Перечитывает данные; маркеры и масштаб сохраняются.
    void reload();
    /// @brief Показывает координаты под указателем.
    /// @param[in] re  действительная часть коэффициента отражения
    /// @param[in] im  мнимая часть
    void showCursor(double re, double im);
    /// @brief Применяет и сохраняет настройки после изменения пользователем.
    void settingsChanged();
    /// @brief Заголовки столбцов таблицы маркеров и таблицы данных.
    /// @return Имя, частота, модуль, угол, r, x, КСВ, потери; с заданным Z0 — ещё R и X, Ом.
    QStringList headers() const override;
    /// @brief Значения одной точки по столбцам `headers()` после имени кривой.
    /// @param[in] curve   кривая
    /// @param[in] i       номер точки
    /// @param[in] digits  значащих цифр
    /// @return Тексты.
    QStringList cells(const RoundCurve &curve, int i, int digits) const override;

    /// Источник данных.
    Source m_source;
    /// Настройки.
    SmithSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const SmithSettings &)> m_save;
    /// Диаграмма.
    SmithWidget *m_chart;
    /// Выбор сетки.
    QComboBox *m_grid;
    /// КСВ окружности.
    QDoubleSpinBox *m_vswr;
    /// Волновое сопротивление, Ом.
    QDoubleSpinBox *m_z0;
    /// Данные рассчитаны X-ядром.
    QCheckBox *m_xKernel;
};

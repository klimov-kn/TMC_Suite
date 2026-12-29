// polarwindow.h — окно «Полярная диаграмма».

/// @file polarwindow.h
/// @brief Окно полярной диаграммы направленности: масштаб, таблица лепестков, маркеры «угол – уровень».
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает рассчитанные
/// диаграммы и следит за ними. Таблица маркеров, копирование и печать — в `roundwindow.h`. Только поток
/// интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#polar
#pragma once

#include <functional>

#include "polarwidget.h"
#include "roundwindow.h"

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
QT_END_NAMESPACE

/// @brief Настройки окна; хранит их программа.
struct PolarSettings
{
    /// Масштаб вдоль радиуса: 0 — линейный, 1 — децибелы.
    int scale = 1;
    /// Уровень в центре, дБ ниже максимума (масштаб в децибелах).
    double range = 40;
    /// Уровень, по которому измеряется ширина луча, дБ.
    double level = -3;
    /// Круг уровня, границы и ширина лепестков на графике.
    bool marks = true;
    /// Что смотрит вверх: 0 — угол 0°, 1 — главный лепесток первой кривой, 2 — угол 90° (0° справа, как ось X).
    int up = 0;
    /// Углы растут по часовой стрелке.
    bool clockwise = false;
};

/// @brief Окно «Полярная диаграмма».
class PolarWindow : public RoundWindow
{
    Q_OBJECT

public:
    /// Источник данных: читает диаграммы документа заново.
    using Source = std::function<QList<PolarPattern>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    источник данных
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    PolarWindow(const Source &source, const std::function<size_t()> &stamp, const PolarSettings &settings,
                const std::function<void(const PolarSettings &)> &save, QWidget *parent);

    /// @brief Возвращает диаграмму.
    /// @return Виджет; принадлежит окну.
    PolarWidget *chart() const { return m_chart; }

private:
    /// @brief Перечитывает данные; маркеры и масштаб сохраняются.
    void reload();
    /// @brief Находит лепестки диаграмм, заполняет таблицу и замечание.
    void fillLobes();
    /// @brief Показывает угол и уровень под указателем.
    /// @param[in] re  координата X точки диаграммы
    /// @param[in] im  координата Y
    void showCursor(double re, double im);
    /// @brief Применяет и сохраняет настройки после изменения пользователем.
    void settingsChanged();
    /// @brief Передаёт настройки диаграмме.
    void applySettings();
    /// @brief Поворачивает диаграмму, как выбрано.
    void orient();
    /// @brief Заголовки столбцов таблицы маркеров и таблицы данных.
    /// @return Имя, угол, |F|, уровень.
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
    PolarSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const PolarSettings &)> m_save;
    /// Диаграмма.
    PolarWidget *m_chart;
    /// Выбор масштаба.
    QComboBox *m_scale;
    /// Уровень в центре.
    QDoubleSpinBox *m_range;
    /// Уровень ширины луча.
    QDoubleSpinBox *m_level;
    /// Флажок «Отметки уровня».
    QCheckBox *m_marks;
    /// Что смотрит вверх.
    QComboBox *m_up;
    /// Направление отсчёта углов.
    QCheckBox *m_clockwise;
    /// Таблица лепестков.
    QTableWidget *m_lobes;
};

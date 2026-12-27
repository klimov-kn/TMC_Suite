// spectrumwindow.h — окно «Спектр сигнала».

/// @file spectrumwindow.h
/// @brief Окно спектров сигналов: амплитуда, децибелы, отношение к выбранному сигналу.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Сами вычисления — в
/// `spectrumtools.h`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#spectrum
#pragma once

#include "curvewindow.h"
#include "spectrumtools.h"

#include <utility>

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
class QPushButton;
QT_END_NAMESPACE

/// @brief Сигнал для окна спектра.
struct SignalCurve
{
    /// Постоянный номер кривой в документе: по нему сохраняется выбор после обновления данных.
    int id = 0;
    /// Имя кривой.
    QString name;
    /// Цвет линии.
    QColor color;
    /// Время отсчётов, с, по возрастанию.
    std::vector<double> t;
    /// Сигнал, столько же отсчётов.
    std::vector<double> u;
};

/// @brief Что показывает окно. Числа хранятся в настройках — менять нельзя.
enum SpectrumView
{
    /// Модуль спектра: у установившейся синусоиды — её амплитуда.
    SPECTRUM_VIEW_AMPLITUDE = 0,
    /// Модуль спектра в децибелах относительно единичной амплитуды.
    SPECTRUM_VIEW_DB = 1,
    /// Отношение к спектру выбранного сигнала, дБ.
    SPECTRUM_VIEW_RATIO = 2,
    /// Фаза спектра от t = 0, градусы.
    SPECTRUM_VIEW_PHASE = 3
};

/// @brief Настройки окна; хранит их программа.
struct SpectrumSettings
{
    /// Вид (`SpectrumView`).
    int view = SPECTRUM_VIEW_DB;
    /// Весовое окно (`tmcspec::Taper`).
    int taper = tmcspec::TAPER_NONE;
    /// Уровень границ полосы относительно максимума, дБ.
    double level = -3;
    /// Порог делителя относительно его максимума, дБ: ниже него отношение не показывается.
    double threshold = -40;
};

/// @brief Окно «Спектр сигнала».
///
/// Показывает спектры всех видимых кривых документа на одной сетке частот. Немодальное; удаляется
/// при закрытии.
class SpectrumWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// Источник данных: читает сигналы документа заново.
    using Source = std::function<std::vector<SignalCurve>()>;
    /// Участок между маркерами 1 и 2, с: начало и конец; начало не меньше конца — маркеров нет.
    using Interval = std::function<std::pair<double, double>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    источник данных
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] interval  участок между маркерами графика
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    SpectrumWindow(const Source &source, const std::function<size_t()> &stamp, const Interval &interval,
                   const SpectrumSettings &settings, const std::function<void(const SpectrumSettings &)> &save, QWidget *parent);

private:
    /// @brief Назначает обновление после изменения данных; после долгого расчёта спектра — с паузой.
    void refreshLater();
    /// @brief Перечитывает сигналы; выбранный для сравнения сохраняется.
    void reload();
    /// @brief Вычисляет спектры, строит график, таблицу и замечание.
    /// @param[in] keepZoom  true — сохранить масштаб, выбранный колесом
    void rebuild(bool keepZoom);
    /// @brief Применяет и сохраняет настройки после изменения пользователем.
    void settingsChanged();
    /// @brief Показывает элементы управления, нужные выбранному виду.
    void showControls();
    /// @brief Ставит участок между маркерами 1 и 2.
    void takeMarkers();

    /// Источник данных.
    Source m_source;
    /// Участок между маркерами.
    Interval m_interval;
    /// Настройки.
    SpectrumSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const SpectrumSettings &)> m_save;
    /// Прочитанные сигналы.
    std::vector<SignalCurve> m_curves;
    /// Выбор вида.
    QComboBox *m_view;
    /// Подпись выбора сигнала для сравнения.
    QLabel *m_referenceLabel;
    /// Сигнал, на спектр которого делятся остальные; данные элемента — `SignalCurve::id`.
    QComboBox *m_reference;
    /// Выбор весового окна.
    QComboBox *m_taper;
    /// Подпись уровня.
    QLabel *m_levelLabel;
    /// Уровень полосы или порог отношения, дБ.
    QDoubleSpinBox *m_level;
    /// Начало участка, нс; 0 — начало сигнала.
    QDoubleSpinBox *m_from;
    /// Конец участка, нс; 0 — конец сигнала.
    QDoubleSpinBox *m_to;
    /// Верхняя частота графика, ГГц; 0 — определяется по спектру.
    QDoubleSpinBox *m_limit;
    /// Таблица максимумов или отношений.
    QTableWidget *m_table;
    /// Длительность последнего расчёта спектров, мс.
    qint64 m_spent = 0;
    /// Обновление уже назначено.
    bool m_pending = false;
};

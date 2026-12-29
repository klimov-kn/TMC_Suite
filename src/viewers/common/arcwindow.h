// arcwindow.h — окно «Дуга датчиков».
/// @file arcwindow.h
/// @brief Датчики на дуге: картина и поверхность «угол — время», показатели импульса по углу, диаграммы.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
#pragma once

#include "mapwidget.h"
#include "sensorfiles.h"

#include <QDialog>

QT_BEGIN_NAMESPACE
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QStackedWidget;
class QTableWidget;
QT_END_NAMESPACE
class PlotWidget;
class PolarWidget;

/// Вид окна дуги. Числа хранятся в настройках — новые добавлять в конец.
enum ArcView
{
    ARC_VIEW_SURFACE = 0,   ///< поверхность «угол — время»
    ARC_VIEW_MAP,           ///< картина «угол — время»
    ARC_VIEW_FREQUENCY,     ///< картина «угол — частота»
    ARC_VIEW_PEAK_POLAR,    ///< пик и энергия на круговой диаграмме
    ARC_VIEW_PATTERN,       ///< диаграмма на одной частоте
    ARC_VIEW_PEAK,          ///< пик |E| по углу
    ARC_VIEW_ENERGY,        ///< энергия по углу
    ARC_VIEW_WIDTH,         ///< длительность по углу
    ARC_VIEW_ARRIVAL,       ///< приход по углу
    ARC_VIEW_CENTRE,        ///< средняя частота по углу
    ARC_VIEW_FIDELITY,      ///< сходство формы по углу
    ARC_VIEW_SIGNAL,        ///< сигнал в выбранном направлении
    ARC_VIEW_COUNT
};

/// Настройки окна; хранит их программа.
struct ArcSettings
{
    int view = ARC_VIEW_SURFACE;    ///< `ArcView`
    int show = 0;                   ///< `tmcsens::Show`
    double depth = 40;              ///< глубина шкалы, дБ
    bool marks = true;              ///< круг уровня −3 дБ и ширина луча на полярном графике
    double amplitude = 0;           ///< амплитуда входа; 0 — как в задании
};

/// Окно дуги датчиков.
class ArcWindow : public QDialog
{
    Q_OBJECT

public:
    /// @param[in] files     отдаёт файлы `.t` документа
    /// @param[in] settings  настройки
    /// @param[in] save      сохраняет изменённые настройки
    /// @param[in] parent    главное окно
    ArcWindow(std::function<QStringList()> files, const ArcSettings &settings, std::function<void(const ArcSettings &)> save,
              QWidget *parent);

    /// Картина или поверхность.
    MapWidget *map() const { return m_map; }
    /// Показатели показанной дуги.
    const tmcsens::ArcProfile &profile() const { return m_profile; }

private:
    void reload();
    void measure();
    void rebuild(bool keepZoom);
    double factor() const;

    SensorStore m_store;
    std::vector<SensorItem> m_items;
    ArcSettings m_settings;
    std::function<void(const ArcSettings &)> m_save;
    tmcsens::ArcProfile m_profile;
    double m_upper = 0;         ///< верхняя частота спектра, Гц
    double m_from = 0, m_to = 0;    ///< участок времени по умолчанию, с
    QComboBox *m_arc, *m_view, *m_show;
    QDoubleSpinBox *m_depth, *m_start, *m_end, *m_angle, *m_freq, *m_amplitude;
    class QCheckBox *m_marks;
    QLabel *m_showLabel, *m_depthLabel, *m_startLabel, *m_endLabel, *m_angleLabel, *m_freqLabel, *m_note, *m_cursor;
    QStackedWidget *m_stack;
    MapWidget *m_map;
    PolarWidget *m_polar;
    PlotWidget *m_plot;
    QTableWidget *m_table;
};

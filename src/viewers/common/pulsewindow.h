// pulsewindow.h — окно «Импульс в датчике».
/// @file pulsewindow.h
/// @brief Импульс в датчике поля: сигнал от времени, его амплитуда от частоты и где сосредоточена энергия.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Вычисления — в `sensortools.h`, файлы —
/// `sensorfiles.h`. Показывает датчики-точки. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "sensorfiles.h"

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
QT_END_NAMESPACE

/// График под импульсом. Числа хранятся в настройках — новые добавлять в конец.
enum PulsePlot
{
    PULSE_PLOT_AMPLITUDE = 0,   ///< амплитуда от частоты
    PULSE_PLOT_DECIBELS,        ///< она же в дБ
    PULSE_PLOT_DENSITY,         ///< плотность энергии
    PULSE_PLOT_SHARE,           ///< доля энергии ниже частоты
    PULSE_PLOT_GAIN,            ///< отношение спектров «датчик / вход», дБ
    PULSE_PLOT_PHASE,           ///< фаза спектра от частоты
    PULSE_PLOT_TIME_AMPLITUDE,  ///< амплитуда (огибающая) от времени
    PULSE_PLOT_TIME_PHASE,      ///< фаза от времени
    PULSE_PLOT_COUNT
};

/// Настройки окна; хранит их программа.
struct PulseSettings
{
    int plot = PULSE_PLOT_AMPLITUDE;    ///< `PulsePlot`
    bool input = true;                  ///< показывать вход; спектры тогда — в долях наибольшего
    double amplitude = 0;               ///< амплитуда входа, корень из Вт/м; 0 — как в задании
};

/// Окно импульса: сверху сигнал, под ним спектр, справа показатели.
class PulseWindow : public CurveWindow
{
    Q_OBJECT
public:
    /// @param[in] files     отдаёт файлы `.t` документа
    /// @param[in] settings  настройки
    /// @param[in] save      сохраняет изменённые настройки
    /// @param[in] path      файл датчика, который показать; пусто — первый
    /// @param[in] parent    окно программы
    PulseWindow(std::function<QStringList()> files, const PulseSettings &settings,
                std::function<void(const PulseSettings &)> save, const QString &path, QWidget *parent);
    /// График сигнала; `plot()` — нижний график, величина из списка.
    PlotWidget *timePlot() const { return m_time; }

private:
    void reload();
    void rebuild(bool keepZoom);

    SensorStore m_store;
    PulseSettings m_settings;
    std::function<void(const PulseSettings &)> m_save;
    QString m_path;         ///< выбранный датчик; пусто — все
    PlotWidget *m_time;
    QComboBox *m_sensor, *m_kind;
    QCheckBox *m_input;
    QDoubleSpinBox *m_limit, *m_amplitude;
    QTableWidget *m_table;
};

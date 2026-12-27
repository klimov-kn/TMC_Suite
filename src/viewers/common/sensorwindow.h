// sensorwindow.h — окно «Датчики поля».
/// @file sensorwindow.h
/// @brief Графики и показатели датчиков-точек и датчиков-линий: E, H, вектор Пойнтинга, форма и спектр импульса.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Вычисления — в `sensortools.h`, файлы —
/// `sensorfiles.h`. Дуги показывает `ArcWindow`. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "sensorfiles.h"

#include <map>

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
class QListWidget;
class QPushButton;
QT_END_NAMESPACE

/// График окна датчиков. Числа хранятся в настройках — новые добавлять в конец.
enum SensorPlot
{
    SENSOR_PLOT_E = 0,          ///< E(t)
    SENSOR_PLOT_H,              ///< H(t)
    SENSOR_PLOT_S,              ///< вектор Пойнтинга
    SENSOR_PLOT_ENVELOPE,       ///< огибающая E
    SENSOR_PLOT_SHAPE,          ///< форма импульса рядом со входом
    SENSOR_PLOT_FREQUENCY,      ///< мгновенная частота
    SENSOR_PLOT_ENERGY,         ///< накопленная плотность энергии
    SENSOR_PLOT_IMPEDANCE,      ///< |E|/|H|
    SENSOR_PLOT_DIRECTION,      ///< направление потока энергии
    SENSOR_PLOT_WAVES,          ///< волны вдоль направления и навстречу
    SENSOR_PLOT_HODOGRAPH,      ///< годограф поперечных компонент
    SENSOR_PLOT_SPECTRUM,       ///< спектр E, дБ
    SENSOR_PLOT_DENSITY,        ///< спектральная плотность энергии
    SENSOR_PLOT_PHASE,          ///< фаза спектра E
    SENSOR_PLOT_GAIN,           ///< передаточная функция, дБ
    SENSOR_PLOT_GAIN_PHASE,     ///< её фаза
    SENSOR_PLOT_DELAY,          ///< групповое время
    SENSOR_PLOT_POWER,          ///< мощность через линию
    SENSOR_PLOT_LINE_ENERGY,    ///< энергия через линию
    SENSOR_PLOT_TIME_PHASE,     ///< фаза E от времени
    SENSOR_PLOT_COUNT
};

/// Настройки окна; хранит их программа.
struct SensorSettings
{
    int plot = -1;          ///< `SensorPlot`; -1 — по величинам из задания
    double amplitude = 0;   ///< амплитуда входа, корень из Вт/м; 0 — как в задании
    double floor = -40;     ///< порог повторных приходов, дБ
};

/// Окно датчиков.
class SensorWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @param[in] files     отдаёт файлы `.t` документа
    /// @param[in] settings  настройки
    /// @param[in] save      сохраняет изменённые настройки
    /// @param[in] parent    главное окно
    SensorWindow(std::function<QStringList()> files, const SensorSettings &settings,
                 std::function<void(const SensorSettings &)> save, QWidget *parent);

    /// Показанные датчики: точки и линии.
    int count() const { return int(m_items.size()); }

private:
    /// Посчитанное для датчика; живёт, пока не изменились его данные и амплитуда.
    struct Ready
    {
        std::shared_ptr<tmcsens::Sensor> data;
        size_t samples = 0;
        double factor = 0;
        tmcsens::Field field;
        tmcsens::Values main;       ///< E со знаком: Ez или проекция на главную ось
        tmcsens::Values input;      ///< вход на сетке времени датчика
        double axis = 0;            ///< главная ось, градусы
        tmcsens::Pulse e, h, s;
        double energy = NAN, flow = NAN;
        tmcsens::Match shape, slope;    ///< сходство со входом и с его производной
    };
    void reload();
    void rebuild(bool keepZoom);
    void fillNumbers();
    std::vector<int> chosen() const;
    double factor(const SensorItem &item) const;
    const Ready &ready(int index);
    std::vector<struct SignalCurve> signalSource();
    void openPulse();
    void openSpectrogram();
    void openResonances();
    void openSpectrum();

    std::function<QStringList()> m_files;
    SensorStore m_store;
    std::vector<SensorItem> m_items;
    std::map<QString, Ready> m_ready;
    SensorSettings m_settings;
    std::function<void(const SensorSettings &)> m_save;
    QListWidget *m_list;
    QComboBox *m_plotBox, *m_tableBox;
    QCheckBox *m_components, *m_modulus, *m_normalise;
    QDoubleSpinBox *m_amplitude, *m_direction, *m_limit, *m_floor;
    QLabel *m_directionLabel, *m_limitLabel, *m_floorLabel;
    QTableWidget *m_table;
};

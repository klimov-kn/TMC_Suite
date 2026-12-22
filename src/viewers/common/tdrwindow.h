// tdrwindow.h — окно «Рефлектограмма и временное окно».

/// @file tdrwindow.h
/// @brief Где по длине устройства возникают отражения; S11 только по выбранному участку времени.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает файлы `.t` и следит за
/// расчётом. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "sensortools.h"
#include "tdrtools.h"

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
class QSpinBox;
QT_END_NAMESPACE

/// Сигналы портов одного файла `.t`.
struct TdrFile
{
    QString name;           ///< имя без папки
    tmcsens::Ports ports;   ///< сигналы
};

/// Что показано. Числа хранятся в настройках — менять нельзя.
enum TdrView
{
    TDR_VIEW_LENGTH = 0,    ///< отражения по длине
    TDR_VIEW_TIME = 1,      ///< сигнал, огибающая и окно
    TDR_VIEW_FREQUENCY = 2  ///< S по частоте: весь сигнал и только окно
};

/// Настройки окна; хранит их программа.
struct TdrSettings
{
    int view = TDR_VIEW_LENGTH;
    bool decibels = false;  ///< уровень отражений в децибелах
    double level = -20;     ///< уровень границ полосы падающей волны, дБ
    bool smooth = true;     ///< подавлять боковые выбросы
};

/// @brief Рефлектограмма.
class TdrWindow : public CurveWindow
{
    Q_OBJECT

public:
    using Source = std::function<std::vector<TdrFile>()>;
    using Interval = std::function<std::pair<double, double>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    читает файлы документа заново
    /// @param[in] stamp     отпечаток файлов (см. `followData`)
    /// @param[in] interval  участок между маркерами 1 и 2 главного графика, с; (0, 0) — маркеров нет
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    TdrWindow(const Source &source, const std::function<size_t()> &stamp, const Interval &interval, const TdrSettings &settings,
              const std::function<void(const TdrSettings &)> &save, QWidget *parent);

private:
    void reload();
    /// @brief Заполняет порты выбранного файла и подставляет его ширину волновода.
    void fillPorts();
    void settingsChanged();
    void rebuild(bool keepZoom);
    void showLength(bool keepZoom);
    void showTime(bool keepZoom);
    void showFrequency(bool keepZoom);
    void setGate(const tmctdr::Gate &gate);
    tmctdr::Gate gate() const;
    tmctdr::Line line() const;
    const TdrFile *file() const;
    /// 2 — отражение в возбуждённом порту, 1 — прошедшая волна.
    int passes() const;
    /// Отклик выбранного порта.
    const tmcsens::Values &answer() const;
    /// «S11», «S21»: по порядку портов в файле.
    QString element() const;

    Source m_source;
    Interval m_interval;
    TdrSettings m_settings;
    std::function<void(const TdrSettings &)> m_save;
    std::vector<TdrFile> m_files;
    QComboBox *m_view;
    QLabel *m_fileLabel;
    QComboBox *m_file;
    QComboBox *m_port;
    QCheckBox *m_db;
    QCheckBox *m_smooth;
    QDoubleSpinBox *m_level;
    QDoubleSpinBox *m_from;
    QDoubleSpinBox *m_to;
    QSpinBox *m_mode;
    QDoubleSpinBox *m_width;
    QDoubleSpinBox *m_eps;
    QTableWidget *m_table;
    bool m_lineChosen = false;  ///< линию задал пользователь: из файла не подставлять
};

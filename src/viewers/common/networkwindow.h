// networkwindow.h — окно «Z, Y, ABCD, невзаимность».

/// @file networkwindow.h
/// @brief Матрицы Z, Y, ABCD двух входов устройства и разность S21 - S12 по файлу `.s`.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает данные и следит за
/// расчётом. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "twoport.h"

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
QT_END_NAMESPACE

/// Полная матрица S одного файла.
struct NetworkFile
{
    QString name;               ///< имя без папки
    QString path;               ///< полный путь
    QStringList ports;          ///< входы: «1», «2 (мода 3)»
    std::vector<double> freq;   ///< частоты, ГГц
    /// Матрицы по частотам, по строкам; строка — приёмник. NaN — элемент не рассчитан.
    std::vector<std::vector<tmcport::Complex>> s;
};

/// Что показано. Числа хранятся в настройках — менять нельзя.
enum NetworkView
{
    NETWORK_VIEW_Z = 0,
    NETWORK_VIEW_Y = 1,
    NETWORK_VIEW_ABCD = 2,
    NETWORK_VIEW_DIFFERENCE = 3     ///< S21 и S12, их разность
};

/// Настройки окна; хранит их программа.
struct NetworkSettings
{
    int view = NETWORK_VIEW_Z;
    int part = 0;       ///< 0 — Re и Im, 1 — модуль и фаза
    double z0 = 0;      ///< волновое сопротивление входов, Ом; 0 — величины в долях него
};

/// @brief Окно матриц четырёхполюсника.
class NetworkWindow : public CurveWindow
{
    Q_OBJECT

public:
    using Source = std::function<std::vector<NetworkFile>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    читает файлы документа заново
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    NetworkWindow(const Source &source, const std::function<size_t()> &stamp, const NetworkSettings &settings,
                  const std::function<void(const NetworkSettings &)> &save, QWidget *parent);

private:
    void reload();
    /// @brief Заполняет список входов выбранного файла.
    void fillPorts();
    /// @brief Заполняет список «откуда столбец второго входа» и, пока его не меняли, выбирает лучший вариант.
    void fillSecond();
    void settingsChanged();
    void rebuild(bool keepZoom);
    /// Столбец входа рассчитан хотя бы на одной частоте.
    static bool hasColumn(const NetworkFile &f, int port);
    /// Матрицы S двух выбранных входов по частотам файла.
    std::vector<tmcport::Matrix> matrices(const NetworkFile &f) const;
    void showMatrix(const NetworkFile &f, const std::vector<tmcport::Matrix> &s, bool keepZoom);
    void showDifference(const NetworkFile &f, const std::vector<tmcport::Matrix> &s, bool keepZoom);

    Source m_source;
    NetworkSettings m_settings;
    std::function<void(const NetworkSettings &)> m_save;
    std::vector<NetworkFile> m_files;
    QLabel *m_fileLabel;
    QComboBox *m_file;
    QComboBox *m_first;
    QComboBox *m_second;
    QComboBox *m_view;
    QComboBox *m_column;
    QLabel *m_partLabel;
    QComboBox *m_part;
    QComboBox *m_element;
    QLabel *m_z0Label;
    QDoubleSpinBox *m_z0;
    QCheckBox *m_xKernel;
    QDoubleSpinBox *m_freq;
    QTableWidget *m_table;
    bool m_columnChosen = false;
    bool m_freqChosen = false;
};

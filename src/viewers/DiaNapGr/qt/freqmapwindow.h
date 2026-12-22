// freqmapwindow.h — как диаграмма направленности меняется с частотой.

/// @file freqmapwindow.h
/// @brief Окно «Карта «частота – угол»»: диаграммы всех частот одной картиной, направление и ширина луча, КНД.
///
/// Часть программы TMC_DN. Окно только читает рассчитанные диаграммы документа. Только поток интерфейса.
#pragma once

#include "mapwidget.h"
#include "phasewindows.h"

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
QT_END_NAMESPACE

/// Что показано. Числа хранятся в настройках — менять нельзя.
enum FrequencyMapView
{
    FREQ_VIEW_MAP = 0,      ///< цветная карта
    FREQ_VIEW_SURFACE = 1,  ///< поверхность
    FREQ_VIEW_BEAM = 2,     ///< направление и ширина главного лепестка по частоте
    FREQ_VIEW_ANGLE = 3,    ///< уровень в выбранном направлении по частоте
    FREQ_VIEW_DIRECTIVITY = 4   ///< КНД по частоте
};

/// Настройки окна; хранит их программа.
struct FrequencyMapSettings
{
    int view = FREQ_VIEW_MAP;
    int reference = 0;      ///< 0 дБ: 0 — максимум каждой частоты, 1 — общий максимум
    double depth = 40;      ///< децибел в шкале
    double level = -3;      ///< уровень ширины луча, дБ
};

/// @brief Складывает диаграммы в таблицу «угол – частота».
/// @param[in] arrays     диаграммы по возрастанию частоты
/// @param[in] reference  см. `FrequencyMapSettings::reference`
/// @return Децибелы; столбцы — углы, строки — частоты, ГГц, с шагом наименьшей разности частот. NaN — нет данных: угол вне
///         диаграммы или строка между далёкими частотами. Меньше двух частот — пустая.
tmcsens::Grid frequencyAngleGrid(const std::vector<ArrayData> &arrays, int reference);

/// @brief Окно карты.
class FrequencyMapWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    диаграммы документа
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    FrequencyMapWindow(const ArraySource &source, const std::function<size_t()> &stamp, const FrequencyMapSettings &settings,
                       const std::function<void(const FrequencyMapSettings &)> &save, QWidget *parent);
    MapWidget *map() const { return m_map; }

private:
    void reload();
    void settingsChanged();
    void rebuild(bool keepZoom);
    void fillBeams();

    ArraySource m_source;
    FrequencyMapSettings m_settings;
    std::function<void(const FrequencyMapSettings &)> m_save;
    std::vector<ArrayData> m_arrays;    ///< по возрастанию частоты, без повторов
    bool m_repeated = false;            ///< у документа несколько кривых одной частоты
    MapWidget *m_map;
    QComboBox *m_view;
    QComboBox *m_reference;
    QLabel *m_depthLabel;
    QDoubleSpinBox *m_depth;
    QDoubleSpinBox *m_level;
    QLabel *m_angleLabel;
    QDoubleSpinBox *m_angle;
    QTableWidget *m_table;
};

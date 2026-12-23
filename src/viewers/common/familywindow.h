// familywindow.h — окно «Семейство кривых по N, B, ν».

/// @file familywindow.h
/// @brief Элемент S для набора значений N, ν, B, eps или шага сетки: кривые от частоты, кривая от параметра и цветная карта.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Значение параметра каждого файла берётся из его задания
/// (`taskinfo.h`). Файлы только читаются. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "networkwindow.h"
#include "taskinfo.h"

/// Файл семейства.
struct FamilyFile
{
    NetworkFile file;
    TaskInfo task;
};

/// Что показано. Числа хранятся в настройках — менять нельзя.
enum FamilyView
{
    FAMILY_VIEW_FREQUENCY = 0,  ///< кривая на каждое значение параметра
    FAMILY_VIEW_PARAMETER = 1,  ///< одна частота, по оси X — параметр
    FAMILY_VIEW_MAP = 2         ///< карта «частота — параметр»
};

/// Настройки окна; хранит их программа.
struct FamilySettings
{
    int view = FAMILY_VIEW_FREQUENCY;
    int quantity = 0;   ///< 0 — |S| в дБ, 1 — |S|, 2 — фаза
};

/// @brief Окно семейства кривых.
class FamilyWindow : public CurveWindow
{
    Q_OBJECT

public:
    using Source = std::function<std::vector<FamilyFile>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    читает файлы заново
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    FamilyWindow(const Source &source, const std::function<size_t()> &stamp, const FamilySettings &settings,
                 const std::function<void(const FamilySettings &)> &save, QWidget *parent);

private:
    /// Один файл с выбранным элементом.
    struct Line
    {
        double value;               ///< параметр
        const NetworkFile *file;
        std::vector<double> y;      ///< показанная величина на частотах файла
        /// Величина на частоте, ГГц: линейно между точками; NaN — вне файла.
        double at(double f) const;
    };
    void reload();
    void rebuild(bool keepZoom);
    std::vector<Line> lines() const;
    double shown(tmcport::Complex s) const;
    void showCurves(const std::vector<Line> &all, bool keepZoom);
    void showParameter(const std::vector<Line> &all, bool keepZoom);
    void showMapOf(const std::vector<Line> &all);

    Source m_source;
    FamilySettings m_settings;
    std::function<void(const FamilySettings &)> m_save;
    std::vector<FamilyFile> m_files;
    QComboBox *m_param;
    QComboBox *m_element;
    QComboBox *m_quantity;
    QComboBox *m_view;
    QLabel *m_freqLabel;
    QDoubleSpinBox *m_freq;
    QTableWidget *m_table;
    MapWidget *m_mapView;
    bool m_paramChosen = false;
    bool m_freqChosen = false;
};

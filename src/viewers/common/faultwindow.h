// faultwindow.h — окно «Расстояние до неоднородности (по S11)».

/// @file faultwindow.h
/// @brief На каком расстоянии от входа возникает отражение: по S11 в полосе частот.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. То же, что рефлектограмма TMCROS (`tdrwindow.h`), но
/// из готовых значений S11, без сигнала во времени. Вычисления — в `tdrtools.h`. Окно только читает данные и следит за
/// расчётом. Только поток интерфейса.
#pragma once

#include "curvewindow.h"
#include "matchwindow.h"
#include "tdrtools.h"

QT_BEGIN_NAMESPACE
class QSpinBox;
QT_END_NAMESPACE

/// Кривая отражения и её вход.
struct FaultCurve
{
    MatchCurve curve;   ///< элемент S; `extra` — его нет среди кривых документа
    double width = 0;   ///< ширина входа из файла `.t`, мм; 0 — неизвестна
};

/// Что отложено по оси Y. Числа хранятся в настройках — менять нельзя.
enum FaultScale
{
    FAULT_MAGNITUDE = 0,    ///< коэффициент отражения
    FAULT_VSWR = 1,         ///< КСВ, который дало бы одно это отражение
    FAULT_DECIBELS = 2      ///< уровень отражения, дБ: возвратные потери с минусом
};

/// Настройки окна; хранит их программа.
struct FaultSettings
{
    int scale = FAULT_MAGNITUDE;
    bool smooth = true;     ///< подавлять боковые выбросы
    double width = 0;       ///< ширина линии, мм, если в файле её нет; 0 — волна ТЕМ
    double eps = 1;         ///< проницаемость заполнения линии
};

/// @brief Окно расстояний до неоднородностей.
class FaultWindow : public CurveWindow
{
    Q_OBJECT

public:
    using Source = std::function<std::vector<FaultCurve>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    читает кривые отражения заново
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    FaultWindow(const Source &source, const std::function<size_t()> &stamp, const FaultSettings &settings,
                const std::function<void(const FaultSettings &)> &save, QWidget *parent);

private:
    void reload();
    /// @brief Подставляет ширину и номер волны выбранной кривой, пока линию не задал пользователь.
    void fillLine();
    void settingsChanged();
    void rebuild(bool keepZoom);
    /// Показанные кривые: выбранная или все кривые документа.
    std::vector<const MatchCurve *> chosen() const;
    double scaled(double magnitude) const;

    Source m_source;
    FaultSettings m_settings;
    std::function<void(const FaultSettings &)> m_save;
    std::vector<FaultCurve> m_curves;
    QComboBox *m_curve;
    QComboBox *m_scale;
    QCheckBox *m_smooth;
    QSpinBox *m_mode;
    QDoubleSpinBox *m_width;
    QDoubleSpinBox *m_eps;
    QTableWidget *m_table;
    bool m_lineChosen = false;  ///< линию задал пользователь
    bool m_widthKnown = false;  ///< ширина входа прочитана из файла `.t`
};

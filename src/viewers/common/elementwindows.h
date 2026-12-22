// elementwindows.h — окна TMCGROUT для элементов S: полярная диаграмма S и график с двумя осями Y.

/// @file elementwindows.h
/// @brief Полярная диаграмма S21 (модуль и фаза), модуль в децибелах и фаза на одном графике.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окна только читают данные и следят за
/// расчётом. Только поток интерфейса.
#pragma once

#include "matchwindow.h"
#include "polarwidget.h"
#include "roundwindow.h"

#include <QComboBox>

/// Какие кривые показаны, если не выбрана одна. Числа хранятся в настройках — менять нельзя.
enum ElementGroup
{
    ELEMENTS_GRAPH = -1,        ///< кривые, показанные на главном графике
    ELEMENTS_TRANSMISSION = -2, ///< вся передача: S21, S12, …
    ELEMENTS_REFLECTION = -3    ///< всё отражение: S11, S22, …
};

/// Настройки окон; хранит их программа.
struct ElementSettings
{
    bool decibels = false;  ///< радиус полярной диаграммы — в децибелах
    double range = 40;      ///< децибел от края до центра
    int magnitude = 0;      ///< модуль: 0 — дБ, 1 — число
    int phase = 0;          ///< фаза: 0 — ±180°, 1 — непрерывная, 2 — групповая задержка
    bool logX = false;      ///< логарифмическая ось частоты
};

/// Источник элементов: кривые документа и остальные рассчитанные элементы его файлов (`MatchCurve::extra`).
using ElementSource = MatchWindow::Source;

/// @brief Список «что показать»: группы и каждый элемент; выбор сохраняется при обновлении данных.
class ElementBox : public QComboBox
{
    Q_OBJECT

public:
    explicit ElementBox(QWidget *parent);
    /// @brief Заполняет список. Сначала выбирается передача, если она есть.
    void fill(const std::vector<MatchCurve> &curves);
    /// @brief Выбранные кривые.
    std::vector<const MatchCurve *> chosen(const std::vector<MatchCurve> &curves) const;

private:
    bool m_filled = false;
};

/// @brief Окно «S на полярной диаграмме»: расстояние от центра — модуль, угол — фаза, точки — частоты.
class PolarElementWindow : public RoundWindow
{
    Q_OBJECT

public:
    PolarElementWindow(const ElementSource &source, const std::function<size_t()> &stamp, const ElementSettings &settings,
                       const std::function<void(const ElementSettings &)> &save, QWidget *parent);
    PolarWidget *chart() const { return m_chart; }

private:
    void reload();
    void rebuild();
    void showCursor(double re, double im);
    QStringList headers() const override;
    QStringList cells(const RoundCurve &curve, int i, int digits) const override;
    /// Радиус точки с модулем `m` и обратно.
    double radius(double m) const;
    double modulus(double radius) const;

    ElementSource m_source;
    ElementSettings m_settings;
    std::function<void(const ElementSettings &)> m_save;
    std::vector<MatchCurve> m_curves;
    PolarWidget *m_chart;
    ElementBox *m_what;
    QComboBox *m_scale;
    QLabel *m_rangeLabel;
    QDoubleSpinBox *m_range;
    QCheckBox *m_xKernel;
    double m_rim = 1;           ///< внешняя окружность: модуль или децибелы
};

/// @brief Окно «|S| и фаза на одном графике»: модуль — по левой оси, фаза — штрихами по правой.
class TwoAxesWindow : public CurveWindow
{
    Q_OBJECT

public:
    TwoAxesWindow(const ElementSource &source, const std::function<size_t()> &stamp, const ElementSettings &settings,
                  const std::function<void(const ElementSettings &)> &save, QWidget *parent);

private:
    void reload();
    void rebuild(bool keepZoom);
    void settingsChanged();

    ElementSource m_source;
    ElementSettings m_settings;
    std::function<void(const ElementSettings &)> m_save;
    std::vector<MatchCurve> m_curves;
    ElementBox *m_what;
    QComboBox *m_magnitude;
    QComboBox *m_phase;
    QCheckBox *m_log;
};

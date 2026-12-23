// chartsettings.h — окно «Настройки графика».
/// @file chartsettings.h
/// @brief Оси, цвета, кривые и маркеры графика дополнительного окна. Изменения видны сразу.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
#pragma once

#include "chartwidget.h"

#include <QDialog>

#include <functional>

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;
QT_END_NAMESPACE

/// Окно настройки; живёт не дольше графика.
class ChartSettings : public QDialog
{
    Q_OBJECT

public:
    explicit ChartSettings(ChartWidget *chart);
    ChartWidget *chart() const { return m_chart; }

protected:
    void changeEvent(QEvent *e) override;

private:
    struct AxisRow
    {
        QLabel *name;
        QComboBox *unit;
        QCheckBox *automatic, *log;
        QLineEdit *from, *to;
    };
    void fill();
    void fillMarkers();
    void applyLimits(int axis);
    QWidget *axesGroup();
    QWidget *colorsGroup();
    QWidget *curvesGroup();
    QWidget *markersGroup();

    ChartWidget *m_chart;
    AxisRow m_axis[2] = {};
    QList<std::pair<QPushButton *, QColor ChartLook::*>> m_colors;
    QListWidget *m_curves = nullptr;
    QTableWidget *m_markers = nullptr;
    bool m_filling = false;
};

/// @brief Кнопка «Настройки графика…».
/// @param[in] parent  окно
/// @param[in] charts  отдаёт графики окна с названиями; если их несколько, кнопка показывает меню
QPushButton *chartSettingsButton(QWidget *parent, std::function<QList<std::pair<QString, ChartWidget *>>()> charts);
/// @brief Кнопка «Во весь экран» для окна с графиком; то же — F11.
QPushButton *fullScreenButton(QWidget *parent);

/// @file focuswindow.h
/// @brief Окно «Сложение импульсов»: задержки входов, при которых их импульсы приходят в датчик вместе.
///
/// Считает `core/focus.h`; окно запускает предварительный расчёт, показывает импульсы и сумму и меняет задание.
#pragma once

#include "curvewindow.h"
#include "focus.h"

#include <QTimer>

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
class QProcess;
class QPushButton;
QT_END_NAMESPACE

class FocusWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @param[in] p    задание; окно работает с копией
    /// @param[in] dir  папка задания; пусто — спросить перед предварительным расчётом
    FocusWindow(const tpl::Project &p, const QString &dir, QWidget *parent);
    ~FocusWindow() override;

    /// Папка, где лежит предварительный расчёт.
    QString folder() const { return m_dir; }
    /// Задержки, которые показаны и будут применены, нс; NaN — неизвестны.
    const QVector<double> &delays() const { return m_used; }

signals:
    /// Задание с задержками готово.
    void applied(const tpl::Project &p);

private:
    enum Method { None, Geometry, Measured };
    bool beam() const;
    const tpl::Sensor *target() const;
    void refresh();                 ///< всё: задержки, таблица, график
    void readRun();                 ///< импульсы предварительного расчёта, если он от этого задания
    void startRun();
    void watchRun();
    void finishRun(const QString &problem);
    void apply();
    void compare();

    tpl::Project m_p;
    QString m_dir;
    QVector<int> m_ports;
    QVector<tpl::FocusWave> m_waves;    ///< импульсы входов по одному; пусто — расчёта нет
    QString m_state;                    ///< что с предварительным расчётом
    QVector<double> m_weights, m_used;
    tpl::FocusWave m_actual;            ///< датчик основного расчёта
    QString m_actualName;

    QComboBox *m_target, *m_method;
    QDoubleSpinBox *m_angle, *m_lead;
    QLabel *m_result;
    QTableWidget *m_table;
    QPushButton *m_run, *m_apply, *m_compare;
    QProcess *m_process = nullptr;
    QTimer m_watch;
    bool m_filling = false;
};

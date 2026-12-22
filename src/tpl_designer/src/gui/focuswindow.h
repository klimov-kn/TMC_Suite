/// @file focuswindow.h
/// @brief Окно «Сложение импульсов»: импульс каждого входа в датчике, их сумма и задержки, при которых они складываются.
///
/// Считает `core/focus.h`; окно запускает предварительный расчёт, показывает импульсы и сумму и меняет задание.
/// Окно немодальное: датчик двигают на чертеже или полями X, Y, и задержки пересчитываются.
#pragma once

#include "curvewindow.h"
#include "focus.h"

#include <QMap>
#include <QTimer>

QT_BEGIN_NAMESPACE
class QCheckBox;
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

    /// @brief Задание изменилось в главном окне. Если сдвинут датчик, задержки пересчитываются.
    void setProject(const tpl::Project &p, const QString &dir);
    /// Папка, где лежит предварительный расчёт.
    QString folder() const { return m_dir; }
    /// Задержки, которые показаны и будут применены, нс; NaN — неизвестны.
    const QVector<double> &delays() const { return m_used; }
    /// График импульсов отдельных входов.
    PlotWidget *inputs() const { return m_inputs; }

signals:
    /// @brief Задание изменено: применены задержки или сдвинут датчик.
    /// @param[in] step  false — продолжение прошлой правки, отдельный шаг отмены не нужен
    void applied(const tpl::Project &p, bool step);

private:
    enum Method { None, Geometry, Measured, Manual };
    bool beam() const;
    const tpl::Sensor *target() const;
    void fillTargets();
    void showPlace();               ///< место выбранного датчика в поля X и Y
    void takePorts();               ///< входы и веса из задания
    void moveSensor();              ///< датчик передвинут полями X и Y
    void settle();                  ///< правки закончились: перечитать записи, при необходимости пересчитать
    void refresh();                 ///< всё: задержки, таблица, графики
    void readRun();                 ///< импульсы предварительного расчёта, если он от этого задания
    void startRun();
    void stopRun();
    void watchRun();
    void finishRun(const QString &problem);
    void apply(bool step = true);
    /// @brief Записывает задание «по датчикам» и считает шаг выбранного датчика с выводом поля.
    void showField();
    void compare();
    /// Задержки способа `method` для датчика; пусто — записей нет.
    QVector<double> delaysFor(const tpl::Sensor &s, int method) const;
    /// Записи предварительного расчёта для датчика; пусто — хотя бы одной нет.
    QVector<tpl::FocusWave> wavesOf(const QString &sensor) const;
    /// Текст предварительного задания без комментариев; `sensors` — вместе с датчиками.
    QString preliminaryText(bool sensors) const;

    tpl::Project m_p;
    QString m_dir;
    QVector<int> m_ports;
    QVector<tpl::FocusWave> m_waves;    ///< импульсы входов по одному; пусто — расчёта нет
    QString m_done;                     ///< что сделала последняя кнопка; до следующего действия
    QString m_state;                    ///< что с предварительным расчётом
    QVector<double> m_weights, m_used, m_manual;
    tpl::FocusWave m_actual;            ///< датчик основного расчёта
    QString m_actualName;
    QString m_runScene;                 ///< задание последнего предварительного расчёта без датчиков
    QPointF m_place;                    ///< место датчика, для которого показаны задержки
    bool m_applied = false;             ///< задержки применены из этого окна: при переносе датчика применяются снова

    QComboBox *m_target, *m_method, *m_view;
    QDoubleSpinBox *m_x, *m_y, *m_angle, *m_lead;
    QLabel *m_xName, *m_yName, *m_leadName, *m_result;
    QCheckBox *m_follow;
    PlotWidget *m_inputs;
    QTableWidget *m_table;
    QPushButton *m_run, *m_apply, *m_field, *m_compare;
    QProcess *m_process = nullptr;
    QString m_processText;              ///< предварительное задание, которое сейчас считается
    QTimer m_watch, m_settle;
    bool m_filling = false;
};

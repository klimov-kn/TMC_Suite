// curvewindow.h — дополнительные окна вьюверов с графиком.

/// @file curvewindow.h
/// @brief Окно с графиком и кнопками копирования; окно «Разность фаз двух кривых».
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окна получают копию
/// данных и от документа не зависят: его можно закрыть. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#windows
#pragma once

#include <QDialog>

#include <vector>

#include "plotwidget.h"

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
QT_END_NAMESPACE

/// @brief Окно с графиком: строка выбора сверху, график, замечание, координаты, кнопки копирования.
///
/// Немодальное; удаляется при закрытии.
class CurveWindow : public QDialog
{
    Q_OBJECT

public:
    /// @brief Строит пустое окно.
    /// @param[in] title   заголовок
    /// @param[in] parent  окно программы
    CurveWindow(const QString &title, QWidget *parent);

    /// @brief Возвращает график.
    /// @return Виджет; принадлежит окну.
    PlotWidget *plot() const { return m_plot; }
    /// @brief Возвращает строку для элементов выбора над графиком.
    /// @return Горизонтальная раскладка; принадлежит окну.
    QHBoxLayout *controls() const { return m_controls; }
    /// @brief Показывает замечание под графиком.
    /// @param[in] text  текст; пустой — замечание скрыто
    void setNote(const QString &text);
    /// @brief Возвращает замечание.
    /// @return Текст; пустой — замечания нет.
    QString note() const;

private:
    /// График.
    PlotWidget *m_plot;
    /// Строка элементов выбора.
    QHBoxLayout *m_controls;
    /// Замечание.
    QLabel *m_note;
};

/// @brief Кривая для окна «Разность фаз».
struct PhaseCurve
{
    /// Имя кривой.
    QString name;
    /// Абсциссы по возрастанию.
    std::vector<double> x;
    /// Фаза, градусы; NaN — не определена.
    std::vector<double> phase;
    /// Частота сигнала, Гц, если фаза — функция времени; 0 — абсцисса сама частота.
    double freq = 0;
};

/// @brief Окно «Разность фаз двух кривых»: выбор A и B, вид +-180° или непрерывный.
class PhaseDifferenceWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @brief Строит окно для первых двух кривых.
    /// @param[in] curves    кривые (не менее одной)
    /// @param[in] xName     подпись оси X с единицами
    /// @param[in] signNote  пояснение знака разности
    /// @param[in] parent    окно программы
    PhaseDifferenceWindow(const std::vector<PhaseCurve> &curves, const QString &xName,
                          const QString &signNote, QWidget *parent);

private slots:
    /// @brief Пересчитывает разность для выбранных кривых.
    void rebuild();

private:
    /// Кривые.
    std::vector<PhaseCurve> m_curves;
    /// Пояснение знака.
    QString m_signNote;
    /// Выбор кривой A.
    QComboBox *m_a;
    /// Выбор кривой B.
    QComboBox *m_b;
    /// Непрерывный вид разности.
    QCheckBox *m_continuous;
};

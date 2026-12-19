// curvewindow.h — дополнительные окна вьюверов с графиком.

/// @file curvewindow.h
/// @brief Окно с графиком и кнопками копирования; окно «Разность фаз двух кривых».
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно следит за данными
/// документа: пока ядро считает, график достраивается. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#windows
#pragma once

#include <QDialog>

#include <functional>
#include <vector>

#include "plotwidget.h"

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QHBoxLayout;
class QLabel;
QT_END_NAMESPACE

/// @brief Обновляет окно вслед за данными документа: отпечаток сравнивается раз в секунду.
/// @param[in] owner    окно; вместе с ним прекращается и слежение
/// @param[in] stamp    отпечаток данных (`tmcDocStamp`); 0 — данные сейчас недоступны
/// @param[in] refresh  вызывается, когда отпечаток изменился
/// @warning Источник данных должен жить не меньше окна.
void followData(QObject *owner, std::function<size_t()> stamp, std::function<void()> refresh);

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
    /// @brief Включает обновление окна вслед за данными документа.
    /// @param[in] stamp    отпечаток данных (см. `followData`)
    /// @param[in] refresh  чтение данных и перестроение графика
    void follow(std::function<size_t()> stamp, std::function<void()> refresh) { followData(this, stamp, refresh); }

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
    /// Источник кривых: читает их из документа заново.
    using Source = std::function<std::vector<PhaseCurve>()>;

    /// @brief Строит окно для первых двух кривых и следит за их данными.
    /// @param[in] source    источник кривых; может вернуть пустой набор
    /// @param[in] stamp     отпечаток данных источника (см. `follow`)
    /// @param[in] xName     подпись оси X с единицами
    /// @param[in] signNote  пояснение знака разности
    /// @param[in] parent    окно программы
    PhaseDifferenceWindow(const Source &source, const std::function<size_t()> &stamp, const QString &xName,
                          const QString &signNote, QWidget *parent);

private:
    /// @brief Перечитывает кривые; выбор A и B сохраняется по номеру.
    void reload();
    /// @brief Пересчитывает разность для выбранных кривых.
    /// @param[in] keepZoom  true — сохранить масштаб, выбранный колесом
    void rebuild(bool keepZoom);

    /// Источник кривых.
    Source m_source;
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

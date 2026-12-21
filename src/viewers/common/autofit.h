/// @file autofit.h
/// @brief Флажок «Подгонять график под окно» и полосы прокрутки подогнанного графика.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Сам расчёт — в `graphfit.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#fit
#pragma once

#include <QObject>
#include <QSize>

#include <functional>

class QAbstractScrollArea;
class QAction;

/// @brief Держит полосы прокрутки по размеру рисунка: рисунок помещается — полос нет.
///
/// Принадлежит виджету графика. После каждого рисования и изменения размера сверяет размер рисунка.
/// @note Потоки: только поток интерфейса.
class AutoFitScroll : public QObject
{
    Q_OBJECT

public:
    /// @brief Начинает следить за виджетом.
    /// @param[in] area     виджет графика (владелец)
    /// @param[in] size     размер рисунка вместе с подписями, пиксели
    /// @param[in] restore  вернуть прежние полосы прокрутки (подгон выключен)
    AutoFitScroll(QAbstractScrollArea *area, std::function<QSize()> size, std::function<void()> restore);

    /// @brief Создаёт флажок «Подгонять график под окно».
    /// @param[in] owner    владелец
    /// @param[in] on       включён ли подгон
    /// @param[in] changed  вызывается при переключении: сохранить настройку, перерисовать графики
    /// @return Действие с состоянием «включено».
    static QAction *createAction(QObject *owner, bool on, std::function<void(bool)> changed);

protected:
    /// @brief Замечает рисование и изменение размера.
    /// @param[in] watched  область рисования
    /// @param[in] event    событие
    /// @return false — событие обрабатывается дальше.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /// @brief Ставит пределы полос прокрутки по размеру рисунка.
    void sync();

    /// Виджет графика.
    QAbstractScrollArea *m_area;
    /// Размер рисунка, пиксели.
    std::function<QSize()> m_size;
    /// Возврат прежних полос прокрутки.
    std::function<void()> m_restore;
    /// Сверка уже назначена.
    bool m_pending = false;
    /// Полосы поставлены по размеру рисунка.
    bool m_fitted = false;
};

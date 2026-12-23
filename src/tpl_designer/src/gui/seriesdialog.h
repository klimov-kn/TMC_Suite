/// @file seriesdialog.h
/// @brief Окно «Серия по параметру» `SeriesDialog`: набор значений N, ν, B или eps для семейства кривых.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-run
#pragma once

#include "paramseries.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

/// @brief Окно серии; по «Построить» заменяет фигуру вариантами.
class SeriesDialog : public QDialog
{
    Q_OBJECT

public:
    /// @param[in] project  задание
    /// @param[in] parent   родительское окно
    explicit SeriesDialog(const tpl::Project &project, QWidget *parent = nullptr);

    /// @brief Есть ли в задании фигура, по которой можно построить серию.
    static bool possible(const tpl::Project &project);
    /// @brief Задание с серией (после «Построить»).
    const tpl::Project &result() const { return m_result; }

private:
    void fillParams();
    void suggest();
    void refresh();

    tpl::Project m_project;
    tpl::Project m_result;
    QComboBox *m_shape;
    QComboBox *m_param;
    QLineEdit *m_from;
    QLineEdit *m_to;
    QSpinBox *m_count;
    QCheckBox *m_log;
    QLabel *m_note;
    QPushButton *m_ok;
};

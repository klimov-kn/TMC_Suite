/// @file modedialog.h
/// @brief Окно «Смена ядра» `ModeDialog`: что изменится в задании при переходе H-мода <-> X-мода.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса. Само задание переводит `switchMode` (modeswitch.h).
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#mode-switch
#pragma once

#include "modeswitch.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;

/// @brief Показывает замены до того, как они сделаны, и даёт выбрать: перевести, сменить только ядро или отменить.
class ModeDialog : public QDialog
{
    Q_OBJECT

public:
    /// Чем закончилось окно; «Отмена» — QDialog::Rejected.
    enum Outcome {
        Convert = QDialog::Accepted, ///< взять \ref result
        KernelOnly = 2               ///< чертёж оставить, сменить только ядро
    };

    /// @param[in] project  задание с прежним ядром
    /// @param[in] parent   родительское окно
    explicit ModeDialog(const tpl::Project &project, QWidget *parent = nullptr);

    /// @brief Задание в другой моде (после `Convert`).
    const tpl::Project &result() const { return m_switch.project; }

private:
    void refresh();

    tpl::Project m_project;
    tpl::ModeSwitch m_switch;
    QLabel *m_head;
    QLabel *m_text;
    QWidget *m_narrowRow;
    QLineEdit *m_narrow;
    QPushButton *m_convert;
};

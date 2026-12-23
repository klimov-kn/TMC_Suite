/// @file profiledialog.h
/// @brief Окно «Профиль концентрации» `ProfileDialog`: готовые профили N с графиком и критической концентрацией.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
/// @see https://www.tamic.ru/docs/theory/plasma.html
#pragma once

#include "plasmaprofile.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;

/// @brief Окно готовых профилей концентрации; результат — формула поля N.
class ProfileDialog : public QDialog
{
    Q_OBJECT

public:
    /// @param[in] shape   фигура, по которой строится профиль
    /// @param[in] freqs   частоты задания, ГГц: по ним рисуется критическая концентрация
    /// @param[in] parent  родительское окно
    ProfileDialog(const tpl::Shape &shape, const QVector<double> &freqs, QWidget *parent = nullptr);

    /// @brief Формула профиля; пусто — параметры неверны.
    QString formula() const { return m_formula; }

    /// @brief Показывает окно и возвращает формулу.
    /// @return Формула; пусто — «Отмена»
    static QString ask(const tpl::Shape &shape, const QVector<double> &freqs, QWidget *parent);

private:
    /// Пересчитывает формулу, график и пояснение.
    void refresh();

    tpl::Shape m_shape;
    QVector<double> m_freqs;
    QString m_formula;
    QFormLayout *m_form = nullptr;
    QComboBox *m_kind = nullptr;
    QComboBox *m_axis = nullptr;
    QCheckBox *m_reversed = nullptr;
    QLineEdit *m_peak = nullptr;
    QLineEdit *m_edge = nullptr;
    QDoubleSpinBox *m_width = nullptr;
    QLabel *m_note = nullptr;
    QPushButton *m_ok = nullptr;
    class ProfilePlot *m_plot = nullptr;
};

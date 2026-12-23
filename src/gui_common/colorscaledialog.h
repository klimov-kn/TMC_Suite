// colorscaledialog.h — окно «Свойства шкалы» и редактор своей шкалы.
/// @file colorscaledialog.h
/// @brief Выбор цветовой шкалы, её направления, ступеней и пределов; составление своей шкалы.
///
/// Часть модуля «Общий слой интерфейса», библиотека `tmc_ui_base`. Выбор действует сразу: рисунок меняется, пока окно
/// открыто; «Отмена» возвращает прежнее. Только поток интерфейса.
#pragma once

#include <QDialog>
#include <QListWidget>

#include <functional>

#include "colorscale.h"

QT_BEGIN_NAMESPACE
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
QT_END_NAMESPACE

/// @brief Значок шкалы для меню.
QIcon scaleIcon(const colorscale::Scale &s);

/// Состояние шкалы рисунка.
struct ColorScaleState
{
    colorscale::Choice choice;
    bool automatic = true;  ///< пределы — по данным
    double lo = 0, hi = 1;  ///< свои пределы; при `automatic` — нынешние пределы данных
};

/// Что предложить в окне.
struct ColorScaleSetup
{
    QString title;                      ///< к чему относится шкала
    int uses = colorscale::Magnitude;   ///< какие шкалы показать
    QList<colorscale::Scale> first;     ///< шкалы программы, которых нет в общем списке; показаны первыми
    colorscale::Choice standard;        ///< шкала по умолчанию
    bool limits = true;                 ///< пределы можно задать
};

/// Окно «Свойства шкалы».
class ColorScaleDialog : public QDialog
{
    Q_OBJECT

public:
    using Apply = std::function<void(const ColorScaleState &)>;

    /// @param[in] setup  что предложить
    /// @param[in] state  нынешнее состояние
    /// @param[in] apply  вызывается при каждом изменении и при отмене (с прежним состоянием)
    ColorScaleDialog(const ColorScaleSetup &setup, const ColorScaleState &state, Apply apply, QWidget *parent);
    /// @brief Открывает окно поверх программы, не останавливая её; закрытое окно удаляется.
    static ColorScaleDialog *openFor(const ColorScaleSetup &setup, const ColorScaleState &state, Apply apply, QWidget *parent);

    const ColorScaleState &state() const { return m_state; }

private:
    void fill(const QString &select);
    const colorscale::Scale *current() const;
    void changed();
    void edit(bool copy);

    ColorScaleSetup m_setup;
    ColorScaleState m_state, m_before;
    Apply m_apply;
    QList<colorscale::Scale> m_scales;
    bool m_filling = false;
    QListWidget *m_list;
    QLabel *m_preview;
    QCheckBox *m_reversed, *m_steps, *m_automatic;
    QSpinBox *m_levels;
    QLineEdit *m_lo, *m_hi;
    QPushButton *m_edit, *m_remove;
};

/// Полоса шкалы с движками опорных цветов.
class ColorStopStrip : public QWidget
{
    Q_OBJECT

public:
    explicit ColorStopStrip(const colorscale::Scale &s, QWidget *parent = nullptr);
    const colorscale::Scale &scale() const { return m_scale; }
    int selected() const { return m_selected; }
    void select(int index);
    /// @brief Меняет цвет; у шкалы фазы первый и последний цвета одинаковы.
    void setColor(int index, const QColor &c);
    void setPlace(int index, double at);
    /// @brief Добавляет опорный цвет, взятый со шкалы.
    void add(double at);
    void remove(int index);
    bool inner(int index) const { return index > 0 && index < m_scale.stops.size() - 1; }
    QSize sizeHint() const override { return {420, 62}; }

signals:
    void changed();
    void colorWanted(int index);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *) override { m_drag = false; }
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    QRectF bar() const { return QRectF(10, 6, width() - 20, 28); }
    int stopAt(const QPointF &p) const;

    colorscale::Scale m_scale;
    int m_selected = 0;
    bool m_drag = false;
};

/// Окно «Своя шкала».
class ColorScaleEditor : public QDialog
{
    Q_OBJECT

public:
    ColorScaleEditor(const colorscale::Scale &s, QWidget *parent);
    /// Шкала с названием из поля.
    colorscale::Scale result() const;
    ColorStopStrip *strip() const { return m_strip; }

private:
    void refresh();
    void pick(int index);

    ColorStopStrip *m_strip;
    QLineEdit *m_name;
    QDoubleSpinBox *m_place;
    QPushButton *m_color, *m_remove;
};

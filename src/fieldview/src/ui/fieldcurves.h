// Окна с графиками FieldView: профиль поля вдоль линии и сигнал в точке.
/// @file fieldcurves.h
/// @brief Окна «Профиль вдоль линии» и «Сигнал в точке» документа FieldView.
///
/// Часть модуля FieldView (слой `ui`). Построены на общем окне вьюверов `CurveWindow`: масштаб колесом, копирование
/// картинки и чисел. Следят за своим окном документа: такт, линия, точка и новые кадры от ядра сразу видны на графике.
/// Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/fieldview.html#analysis
#pragma once

#include "curvewindow.h"
#include "fieldtools.h"

#include <array>

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
class QPushButton;
QT_END_NAMESPACE

namespace fieldview {

class FieldPane;

/// @brief Общее для окон с графиками: координаты узлов в единицах файла и сохранённые для сравнения кривые.
class FieldCurveWindow : public CurveWindow
{
    Q_OBJECT
protected:
    /// Сколько кривых можно оставить для сравнения: больше не различить по цвету.
    static constexpr int kMostKept = 3;

    /// @brief Строит окно, связанное с окном документа; закрывается вместе с ним.
    /// @param[in] title  заголовок
    /// @param[in] pane   окно документа
    FieldCurveWindow(const QString &title, FieldPane *pane);
    /// @brief Создаёт поле координаты узла.
    /// @param[in] name  имя объекта
    /// @return Поле; принадлежит окну.
    QDoubleSpinBox *createCoordinate(const char *name);
    /// @brief Показывает узел в двух полях; сигналов полей не вызывает.
    ///
    /// Пределы, шаг и число знаков полей — по сетке документа: её может сменить новый расчёт в том же файле.
    /// @param[in] n  узел
    /// @param[in] x  поле X
    /// @param[in] y  поле Y
    void showNode(GridNode n, QDoubleSpinBox *x, QDoubleSpinBox *y) const;
    /// @brief Находит узел по двум полям.
    /// @param[in] x  поле X
    /// @param[in] y  поле Y
    /// @return Ближайший узел сетки.
    GridNode readNode(const QDoubleSpinBox *x, const QDoubleSpinBox *y) const;
    /// @brief Возвращает координату узла в единицах файла.
    /// @param[in] metres  расстояние от узла (0, 0), м
    /// @param[in] alongX  `true` — вдоль X, `false` — вдоль Y
    /// @return Координата в задании, единицы длины файла.
    double coordinate(double metres, bool alongX) const;
    /// @brief Описывает наибольшее и наименьшее значения кривой.
    /// @param[in] s     кривая
    /// @param[in] axis  обозначение абсциссы
    /// @return Текст на языке интерфейса; пусто — чисел нет.
    static QString extremes(const PlotSeries &s, const QString &axis);

    /// Окно документа; владеет этим окном.
    FieldPane *m_pane;
    /// «Оставить для сравнения».
    QPushButton *m_keep;
    /// «Убрать оставленные».
    QPushButton *m_clear;
};

/// @brief Окно «Профиль вдоль линии»: поле показанного такта на отрезке между точками A и B.
///
/// Пока окно открыто, линия нарисована на поле и проводится мышью с Ctrl. Ось Y помнит наибольший размах с тех пор,
/// как линия проведена: при проигрывании тактов масштаб не прыгает.
class LineProfileWindow : public FieldCurveWindow
{
    Q_OBJECT
public:
    /// @brief Строит окно и показывает линию на поле.
    /// @param[in] pane  окно документа
    explicit LineProfileWindow(FieldPane *pane);

private:
    /// @brief Перечитывает значения вдоль линии и перерисовывает график.
    void refresh();

    /// Координаты A и B: X и Y начала, X и Y конца.
    std::array<QDoubleSpinBox *, 4> m_ends;
    /// @name Показанная линия
    ///@{
    /// Узлы A и B.
    GridNode m_a, m_b;
    ///@}
    /// @name Размах значений на этой линии
    ///@{
    /// Наименьшее и наибольшее из показанных; первое больше второго — ещё ничего не показано.
    double m_low = 1, m_high = -1;
    ///@}
    /// Кривые, оставленные для сравнения.
    QList<PlotSeries> m_kept;
    /// Показанная кривая.
    PlotSeries m_shown;
};

/// @brief Окно «Сигнал в точке»: поле в узле сетки от времени по всем тактам документа.
///
/// Точка — та же, что у команды «Значение в точке». Для серии `.frames` из файла читается одно число на такт.
class PointSignalWindow : public FieldCurveWindow
{
    Q_OBJECT
public:
    /// @brief Строит окно и включает «значение в точке».
    /// @param[in] pane  окно документа
    explicit PointSignalWindow(FieldPane *pane);

private:
    /// @brief Перерисовывает график.
    /// @param[in] reread  `true` — такты изменились: прочитать сигналы заново
    void refresh(bool reread);
    /// @brief Читает сигнал узла за последний расчёт.
    /// @param[in] n  узел
    /// @return Кривая «время - значение» без цвета.
    PlotSeries signalAt(GridNode n) const;

    /// @name Координаты точки
    ///@{
    /// Поля X и Y.
    QDoubleSpinBox *m_x, *m_y;
    ///@}
    /// Показанная точка.
    GridNode m_node{-1, -1};
    /// Точки, оставленные для сравнения.
    std::vector<GridNode> m_points;
    /// Сигналы: оставленные точки, последняя — показанная.
    QList<PlotSeries> m_signals;
    /// Оборот фазы, с которым прочитаны сигналы.
    double m_turn = 0;
};

} // namespace fieldview

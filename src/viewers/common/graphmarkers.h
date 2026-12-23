// graphmarkers.h — управление маркерами обычного графика и их таблица.

/// @file graphmarkers.h
/// @brief Маркеры обычных графиков: мышь, клавиши, таблица отсчётов, наибольшее и наименьшее значение.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Сами маркеры рисует вид
/// (`markeraccess.h`), поэтому они попадают и на печать. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#markers
#pragma once

#include <QDialog>
#include <QObject>
#include <QStringList>

#include <functional>
#include <vector>

#include "markertools.h"

QT_BEGIN_NAMESPACE
class QAbstractScrollArea;
class QAction;
class QComboBox;
class QTableWidget;
QT_END_NAMESPACE

/// @brief График вида в том состоянии, в котором он нарисован.
struct MarkerGraph
{
    /// Кривые в порядке документа; указатели действительны до следующего перестроения графика.
    std::vector<tmcmark::Curve> curves;
    /// Имена кривых, столько же.
    QStringList names;
    /// Область графика; пиксели — от угла рисунка.
    tmcmark::Frame frame;
    /// Подпись оси X.
    QString xName;
    /// Подпись оси Y.
    QString yName;
    /// true — аргумент кривых — время: показывается и частота 1/dt.
    bool time = false;
};

/// @brief Отсчёт маркера.
struct MarkerReading
{
    /// false — кривой сейчас нет: остальные поля не заполнены.
    bool valid = false;
    /// Имя кривой.
    QString name;
    /// Значение оси X.
    double x = 0;
    /// Значение оси Y.
    double y = 0;
    /// Аргумент точки, единицы СИ.
    double param = 0;
};

/// @brief Маркеры одного графика.
///
/// Ctrl + щелчок по кривой ставит маркер, перетаскивание ведёт его по кривой, Ctrl + стрелки сдвигают
/// выбранный маркер на точку, правый щелчок по маркеру или Delete убирает его. Остальные действия
/// мышью достаются виду, как раньше. Принадлежит виджету графика.
class GraphMarkers : public QObject
{
    Q_OBJECT

public:
    /// Источник графика: читает нынешнее состояние вида; пустой набор кривых — график недоступен.
    using Source = std::function<MarkerGraph()>;

    /// @brief Подключает маркеры к виджету графика.
    /// @param[in] area    виджет графика (владелец)
    /// @param[in] set     маркеры вида; должны жить не меньше источника
    /// @param[in] source  источник графика
    GraphMarkers(QAbstractScrollArea *area, tmcmark::Set *set, Source source);

    /// @brief Создаёт команды «Таблица маркеров» (Ctrl+M в окне программы) и «Убрать маркеры».
    /// @param[in] window  окно программы — владелец команд и родитель таблицы
    /// @param[in] active  возвращает маркеры активного графика; NULL — графика нет
    /// @return Команды: их выключают, когда документов нет.
    static QList<QAction *> createActions(QWidget *window, std::function<GraphMarkers *()> active);

    /// @brief Читает график.
    /// @return Нынешнее состояние вида.
    MarkerGraph graph() const { return m_source(); }
    /// @brief Возвращает число маркеров.
    /// @return Число, включая маркеры скрытых кривых.
    int count() const { return int(m_set->list.size()); }
    /// @brief Возвращает выбранный маркер.
    /// @return Номер с 0; -1 — маркеров нет.
    int selected() const { return m_set->nSelected; }
    /// @brief Читает отсчёты всех маркеров.
    /// @param[in] g  график
    /// @return Отсчёты в порядке номеров.
    QList<MarkerReading> readings(const MarkerGraph &g) const;

    /// @brief Ставит маркер и выбирает его; второй маркер в ту же точку не ставится.
    /// @param[in] curve  номер кривой в документе
    /// @param[in] param  аргумент точки, единицы СИ
    void add(int curve, double param);
    /// @brief Ставит маркер в наибольшее или наименьшее значение кривой на видимом участке оси X.
    /// @param[in] curve    номер кривой в документе
    /// @param[in] maximum  true — наибольшее
    /// @return false — на участке нет значений.
    bool addExtreme(int curve, bool maximum);
    /// @brief Выбирает маркер.
    /// @param[in] index  номер с 0
    void select(int index);
    /// @brief Убирает маркер.
    /// @param[in] index  номер с 0
    void remove(int index);
    /// @brief Убирает все маркеры.
    void clear();

signals:
    /// @brief Изменились маркеры или их отсчёты (новые данные, другая величина или единицы оси).
    void changed();
    /// @brief Строка состояния: отсчёт выбранного маркера и разность с первым.
    /// @param[in] text  текст
    void reported(const QString &text);

protected:
    /// @brief Перехватывает действия мышью и клавиши, относящиеся к маркерам; замечает рисование.
    /// @param[in] watched  область рисования или виджет графика
    /// @param[in] event    событие
    /// @return true — событие обработано, виду оно не передаётся.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /// @brief Переводит точку области рисования в точку рисунка.
    /// @param[in] p  точка области рисования
    /// @return Точка с учётом прокрутки.
    QPointF toPicture(const QPointF &p) const;
    /// @brief Находит маркер под указателем.
    /// @param[in] g  график
    /// @param[in] p  точка рисунка
    /// @return Номер с 0; -1 — маркера нет.
    int markerAt(const MarkerGraph &g, const QPointF &p) const;
    /// @brief Обрабатывает нажатие кнопки мыши.
    /// @param[in] p     точка рисунка
    /// @param[in] left  true — левая кнопка, false — правая
    /// @param[in] ctrl  нажата ли клавиша Ctrl
    /// @return true — нажатие относится к маркерам.
    bool press(const QPointF &p, bool left, bool ctrl);
    /// @brief Переставляет выбранный маркер в другую точку той же кривой.
    /// @param[in] param  аргумент точки
    void moveSelected(double param);
    /// @brief Перерисовывает график и сообщает об изменении маркеров.
    void update();
    /// @brief Сообщает `changed`, если после рисования отсчёты стали другими.
    void compare();

    /// Виджет графика.
    QAbstractScrollArea *m_area;
    /// Маркеры вида.
    tmcmark::Set *m_set;
    /// Источник графика.
    Source m_source;
    /// Выбранный маркер ведут мышью.
    bool m_drag = false;
    /// Сверка отсчётов уже назначена.
    bool m_pending = false;
    /// Отпечаток последних показанных отсчётов.
    size_t m_shown = 0;
};

/// @brief Таблица маркеров: X, Y, разность с первым маркером; поиск наибольшего и наименьшего значения.
///
/// Немодальное окно; удаляется при закрытии.
class MarkerWindow : public QDialog
{
    Q_OBJECT

public:
    /// @brief Строит окно и следит за маркерами.
    /// @param[in] markers  маркеры графика; с их удалением окно закрывается
    /// @param[in] parent   окно программы
    MarkerWindow(GraphMarkers *markers, QWidget *parent);

    /// @brief Возвращает маркеры, которые показывает окно.
    /// @return Маркеры.
    const GraphMarkers *markers() const { return m_markers; }

protected:
    /// @brief После смены языка заново пишет заголовки таблицы.
    void changeEvent(QEvent *event) override;

private:
    /// @brief Заполняет список кривых и таблицу.
    void reload();

    /// Маркеры графика.
    GraphMarkers *m_markers;
    /// Кривая для поиска наибольшего и наименьшего; данные элемента — номер кривой.
    QComboBox *m_curve;
    /// Таблица отсчётов.
    QTableWidget *m_table;
};

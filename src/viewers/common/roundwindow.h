// roundwindow.h — окно с круглой диаграммой.

/// @file roundwindow.h
/// @brief Общая часть окон «Диаграмма Смита», «Полярная диаграмма» и «ЭПР объекта»: таблица маркеров, копирование, печать.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает данные.
/// Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#round
#pragma once

#include <QDialog>
#include <QStringList>

#include <functional>

#include "plotwidget.h"
#include "roundwidget.h"

QT_BEGIN_NAMESPACE
class QHBoxLayout;
class QLabel;
class QPrinter;
class QTableWidget;
class QVBoxLayout;
QT_END_NAMESPACE

/// @brief Окно с круглой диаграммой: строка выбора, диаграмма, маркеры, замечание, координаты, кнопки.
///
/// Немодальное; удаляется при закрытии. Столбцы таблицы маркеров задаёт производный класс.
class RoundWindow : public QDialog
{
    Q_OBJECT

public:
    /// @brief Возвращает замечание под диаграммой.
    /// @return Текст; пустой — замечаний нет.
    QString note() const;
    /// @brief Возвращает все точки кривых для вставки в редактор таблиц.
    /// @return Текст с табуляциями, первая строка — заголовки; точки без значения пропущены.
    QString dataAsText() const;
    /// @brief Печатает диаграмму с легендой и таблицами; строки, которым не хватило места, — на следующих листах.
    /// @param[in,out] printer  настроенный принтер или файл PDF
    /// @return true — лист нарисован; false — принтер не начал печать.
    bool printTo(QPrinter &printer) const;

protected:
    /// @brief Строит окно.
    /// @param[in] title   заголовок
    /// @param[in] chart   диаграмма; переходит во владение окна
    /// @param[in] cursor  строка координат, пока указателя над диаграммой нет
    /// @param[in] parent  окно программы
    RoundWindow(const QString &title, RoundWidget *chart, const QString &cursor, QWidget *parent);

    /// @brief Заголовки столбцов таблицы маркеров; первый — имя кривой.
    /// @return Тексты, английские или уже переведённые.
    virtual QStringList headers() const = 0;
    /// @brief Значения одной точки по столбцам `headers()` после имени кривой.
    /// @param[in] curve   кривая
    /// @param[in] i       номер точки
    /// @param[in] digits  значащих цифр
    /// @return Тексты.
    virtual QStringList cells(const RoundCurve &curve, int i, int digits) const = 0;

    /// @brief Заполняет таблицу маркеров.
    void fillMarkers();
    /// @brief Показывает замечание.
    /// @param[in] text  текст
    void setNote(const QString &text);
    /// @brief Показывает координаты под указателем.
    /// @param[in] text  текст
    void setCursorText(const QString &text);
    /// @brief Возвращает строку для элементов выбора.
    /// @return Раскладка; принадлежит окну.
    QHBoxLayout *controls() const { return m_controls; }
    /// @brief Добавляет строку элементов под строкой выбора.
    /// @return Виджет с горизонтальной раскладкой; его можно скрыть целиком. Принадлежит окну.
    QWidget *addControlsRow();
    /// @brief Добавляет обычный график, который можно показать вместо круглой диаграммы.
    /// @param[in] plot  график; переходит во владение окна, сначала скрыт
    void addPlot(PlotWidget *plot);
    /// @brief Выбирает, что показано: график или круглая диаграмма с маркерами.
    /// @param[in] on  true — график; копирование и сохранение относятся к нему, печать и маркеры скрыты
    void showPlot(bool on);
    /// @brief Задаёт, откуда брать имя рисунка; без этого — от документа, открытого в программе.
    /// @param[in] document  возвращает путь, по которому предлагаются папка и имя файла
    void setDocument(std::function<QString()> document) { m_document = std::move(document); }
    /// @brief Вставляет таблицу отсчётов под диаграмму; она печатается вместе с маркерами.
    /// @param[in] table  таблица; переходит во владение окна
    void addTable(QTableWidget *table);

private:
    /// @brief Возвращает то, что показано: график или диаграмму.
    /// @return Виджет окна.
    ChartWidget *shown() const;

    /// Путь для имени рисунка; пусто — документ программы.
    std::function<QString()> m_document;
    /// Диаграмма.
    RoundWidget *m_chart;
    /// График; NULL — его в окне нет.
    PlotWidget *m_plot = nullptr;
    /// true — показан график.
    bool m_plotShown = false;
    /// Строка кнопок.
    QHBoxLayout *m_buttons;
    /// Кнопки, которые относятся только к круглой диаграмме.
    QList<QWidget *> m_roundOnly;
    /// Раскладка окна.
    QVBoxLayout *m_all;
    /// Строка элементов выбора.
    QHBoxLayout *m_controls;
    /// Таблица маркеров.
    QTableWidget *m_table;
    /// Таблица отсчётов; NULL — её нет.
    QTableWidget *m_extra = nullptr;
    /// Замечание.
    QLabel *m_note;
    /// Координаты под указателем.
    QLabel *m_cursor;
};

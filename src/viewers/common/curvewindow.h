// curvewindow.h — дополнительные окна вьюверов с графиком.

/// @file curvewindow.h
/// @brief Окно с графиком, таблицей отсчётов и кнопками копирования; окно «Разность фаз двух кривых».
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
class QTableWidget;
QT_END_NAMESPACE
class MapWidget;

/// @brief Обновляет окно вслед за данными документа: отпечаток сравнивается раз в секунду.
/// @param[in] owner    окно; вместе с ним прекращается и слежение
/// @param[in] stamp    отпечаток данных (`tmcDocStamp`); 0 — данные сейчас недоступны
/// @param[in] refresh  вызывается, когда отпечаток изменился, и после смены языка интерфейса
/// @warning Источник данных должен жить не меньше окна.
void followData(QObject *owner, std::function<size_t()> stamp, std::function<void()> refresh);

/// @brief Записывает число для таблицы или строки отсчётов.
/// @param[in] v       значение
/// @param[in] digits  значащих цифр
/// @return Текст; бесконечность — знак бесконечности, нечисло — прочерк.
QString numberText(double v, int digits);

/// @brief Заполняет таблицу отсчётов; выбранная строка остаётся выбранной, пока она есть.
/// @param[in,out] table    таблица
/// @param[in]     headers  заголовки столбцов на языке интерфейса
/// @param[in]     rows     строки; недостающие ячейки — прочерк
void fillTable(QTableWidget *table, const QStringList &headers, const QList<QStringList> &rows);

/// @brief Создаёт таблицу отсчётов постоянной высоты: график над ней не меняет размер при обновлении.
/// @param[in] rows    видимых строк; остальные прокручиваются
/// @param[in] parent  окно
/// @return Таблица без правки ячеек, выбирается строка целиком; принадлежит окну.
QTableWidget *createTable(int rows, QWidget *parent);

/// @brief Создаёт флажок «Отметки уровня»: без него на графике остаются одни кривые.
/// @param[in] on      начальное состояние
/// @param[in] parent  окно
QCheckBox *createLevelMarksBox(bool on, QWidget *parent);

/// @brief Выбирает цвет дополнительной кривой, заметно отличный от уже занятых.
/// @param[in] used  цвета кривых, которые уже есть на графике
/// @return Цвет темы, самый далёкий от ближайшего из занятых.
QColor distinctColor(const QList<QColor> &used);

/// @brief Цвет кривой по её номеру на графике.
/// @param[in] index  номер от 0; после восьмого цвета повторяются
QColor seriesColor(int index);

/// @brief Возвращает таблицу для вставки в редактор таблиц.
/// @param[in] table  таблица
/// @return Текст с табуляциями, первая строка — заголовки.
QString tableAsText(const QTableWidget *table);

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
    /// @brief Добавляет ещё один график: он появится в меню кнопки «Настройки графика».
    /// @param[in] name   название в меню
    /// @param[in] chart  график
    void addChart(std::function<QString()> name, ChartWidget *chart) { m_charts << std::pair(name, chart); }
    /// @brief Добавляет под график таблицу и кнопку её копирования.
    /// @param[in] rows  видимых строк
    /// @return Таблица (см. `createTable`); принадлежит окну.
    QTableWidget *addTable(int rows);
    /// @brief Добавляет цветную карту на место графика; сначала показан график.
    /// @return Карта; принадлежит окну.
    MapWidget *addMap();
    /// @brief Показывает карту или график. Кнопки под ним относятся к показанному.
    void showMap(bool on);
    /// Строка под графиком: значения под указателем.
    void setCursorText(const QString &text);
    /// @brief Добавляет строку элементов под строкой выбора.
    /// @return Виджет с горизонтальной раскладкой; его можно скрыть целиком. Принадлежит окну.
    QWidget *addControlsRow();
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
    /// Показанный график: `m_plot` или `m_map`.
    ChartWidget *shown() const;

    /// График.
    PlotWidget *m_plot;
    /// Карта; nullptr — её нет.
    MapWidget *m_map = nullptr;
    /// Значения под указателем.
    QLabel *m_cursor;
    /// Графики с названиями для кнопки настройки.
    QList<std::pair<std::function<QString()>, ChartWidget *>> m_charts;
    /// Строка элементов выбора.
    QHBoxLayout *m_controls;
    /// Замечание.
    QLabel *m_note;
    /// Строка кнопок внизу.
    QHBoxLayout *m_buttons;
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
    /// @param[in] xName     отдаёт подпись оси X с единицами на языке интерфейса
    /// @param[in] signNote  отдаёт пояснение знака разности на языке интерфейса
    /// @param[in] parent    окно программы
    PhaseDifferenceWindow(const Source &source, const std::function<size_t()> &stamp, const std::function<QString()> &xName,
                          const std::function<QString()> &signNote, QWidget *parent);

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
    std::function<QString()> m_signNote;
    /// Подпись оси X.
    std::function<QString()> m_xName;
    /// Выбор кривой A.
    QComboBox *m_a;
    /// Выбор кривой B.
    QComboBox *m_b;
    /// Непрерывный вид разности.
    QCheckBox *m_continuous;
};

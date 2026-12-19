// smithwindow.h — окно «Диаграмма Смита».

/// @file smithwindow.h
/// @brief Окно диаграммы Смита: выбор сетки, КСВ и сопротивления входа, таблица маркеров, печать.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает данные и
/// следит за ними: пока ядро считает, на кривой появляются новые точки. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#pragma once

#include <QDialog>
#include <QStringList>

#include <functional>

#include "smithwidget.h"

QT_BEGIN_NAMESPACE
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPrinter;
class QTableWidget;
QT_END_NAMESPACE

/// @brief Данные диаграммы.
struct SmithData
{
    /// Кривые отражения.
    QList<SmithCurve> curves;
    /// Имена кривых документа, которые на диаграмму не выводятся (передача, выражения).
    QStringList skipped;
};

/// @brief Настройки окна; хранит их программа.
struct SmithSettings
{
    /// Сетка (`SmithGrid`).
    int grid = SMITH_GRID_Z;
    /// КСВ окружности; 1 — окружности нет.
    double vswr = 2;
    /// Волновое сопротивление входа, Ом; 0 — не задано, омы не показываются.
    double z0 = 0;
};

/// @brief Окно «Диаграмма Смита».
///
/// Немодальное; удаляется при закрытии.
class SmithWindow : public QDialog
{
    Q_OBJECT

public:
    /// Источник данных: читает кривые документа заново.
    using Source = std::function<SmithData()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    источник данных
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    SmithWindow(const Source &source, const std::function<size_t()> &stamp, const SmithSettings &settings,
                const std::function<void(const SmithSettings &)> &save, QWidget *parent);

    /// @brief Возвращает диаграмму.
    /// @return Виджет; принадлежит окну.
    SmithWidget *chart() const { return m_chart; }
    /// @brief Возвращает замечание под диаграммой.
    /// @return Текст; пустой — замечаний нет.
    QString note() const;
    /// @brief Возвращает все точки кривых для вставки в редактор таблиц.
    /// @return Текст с табуляциями, первая строка — заголовки; точки без значения пропущены.
    QString dataAsText() const;
    /// @brief Печатает диаграмму с легендой и таблицей маркеров на одном листе.
    /// @param[in,out] printer  настроенный принтер или файл PDF
    /// @return true — лист нарисован; false — принтер не начал печать.
    bool printTo(QPrinter &printer) const;

private:
    /// @brief Перечитывает данные; маркеры и масштаб сохраняются.
    void reload();
    /// @brief Заполняет таблицу маркеров.
    void fillTable();
    /// @brief Показывает координаты под указателем.
    /// @param[in] re  действительная часть коэффициента отражения
    /// @param[in] im  мнимая часть
    void showCursor(double re, double im);
    /// @brief Применяет и сохраняет настройки после изменения пользователем.
    void settingsChanged();
    /// @brief Заголовки столбцов таблицы маркеров и таблицы данных.
    /// @return Имя, частота, модуль, угол, r, x, КСВ, потери; с заданным Z0 — ещё R и X, Ом.
    QStringList headers() const;
    /// @brief Значения одной точки по столбцам `headers()` после имени кривой.
    /// @param[in] freq    частота, ГГц
    /// @param[in] gamma   коэффициент отражения
    /// @param[in] digits  значащих цифр
    /// @return Тексты.
    QStringList cells(double freq, tmcsmith::Complex gamma, int digits) const;

    /// Источник данных.
    Source m_source;
    /// Настройки.
    SmithSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const SmithSettings &)> m_save;
    /// Диаграмма.
    SmithWidget *m_chart;
    /// Выбор сетки.
    QComboBox *m_grid;
    /// КСВ окружности.
    QDoubleSpinBox *m_vswr;
    /// Волновое сопротивление, Ом.
    QDoubleSpinBox *m_z0;
    /// Данные рассчитаны X-ядром.
    QCheckBox *m_xKernel;
    /// Таблица маркеров.
    QTableWidget *m_table;
    /// Замечание.
    QLabel *m_note;
    /// Координаты под указателем.
    QLabel *m_cursor;
};

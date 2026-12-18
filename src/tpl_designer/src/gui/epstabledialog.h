/// @file epstabledialog.h
/// @brief Окно «eps по частотам»: своё значение проницаемости на каждой частоте задания.
///
/// Часть модуля «Редактор заданий TPL Designer», слой интерфейса.
#pragma once

#include <QDialog>
#include <QPointF>
#include <QVector>

QT_BEGIN_NAMESPACE
class QLabel;
class QLineEdit;
class QTableWidget;
QT_END_NAMESPACE

/// Таблица «частота — eps» фигуры или входа.
///
/// Нужна среде с дисперсией и методу эквивалентной проницаемости (E-плоскость
/// прямоугольного волновода: eps = 1-(fкр/f)^2). Строки — частоты задания, числа вводятся
/// руками или считаются формулой от `f`.
class EpsTableDialog : public QDialog
{
    Q_OBJECT
public:
    /// @brief Строит окно.
    /// @param[in] title   чья это среда (имя фигуры или входа)
    /// @param[in] freqs   частоты задания, ГГц — по строке на каждую
    /// @param[in] base    eps, которая стоит сейчас одна на все частоты
    /// @param[in] table   прежняя таблица; пусто — все строки заполнены `base`
    /// @param[in] parent  родительское окно
    EpsTableDialog(const QString &title, const QVector<double> &freqs, double base,
                   const QVector<QPointF> &table, QWidget *parent = nullptr);

    /// @brief Возвращает введённую таблицу.
    /// @return Точки (ГГц; eps). Пусто — выбрано одно значение на все частоты.
    QVector<QPointF> table() const { return m_result; }

    /// @brief Показывает окно и записывает результат.
    /// @param[in]     parent  родительское окно
    /// @param[in]     title   чья это среда
    /// @param[in]     freqs   частоты задания, ГГц
    /// @param[in]     base    eps на все частоты
    /// @param[in,out] table   таблица; пустая — одно значение на все частоты
    /// @return true — нажали «Применить» или «Одно значение на все частоты».
    static bool edit(QWidget *parent, const QString &title, const QVector<double> &freqs,
                     double base, QVector<QPointF> *table);

    /// @brief Описывает таблицу одной строкой для панели свойств.
    /// @param[in] table  таблица eps
    /// @return «9 частот: 0.336…0.705»; пусто для пустой таблицы.
    static QString summary(const QVector<QPointF> &table);

private slots:
    /// @brief Заполняет столбец eps значениями формулы от `f`.
    void fillByFormula();
    /// @brief Проверяет числа и закрывает окно; при ошибке показывает, что не так.
    void apply();

private:
    QVector<double> m_freqs;        ///< частоты строк, ГГц
    QVector<QPointF> m_result;      ///< что вернуть
    QTableWidget *m_table = nullptr; ///< столбцы «частота», «eps»
    QLineEdit *m_formula = nullptr;  ///< формула от f
    QLabel *m_hint = nullptr;        ///< пояснение и ошибки ввода
};

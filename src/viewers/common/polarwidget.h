// polarwidget.h — диаграмма направленности в полярных координатах.

/// @file polarwidget.h
/// @brief Полярная диаграмма: линейный масштаб или децибелы, окружность уровня; кривые и маркеры — в `roundwidget.h`.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Угол отсчитывается от оси X
/// против часовой стрелки, как в файлах `.DAT`; где на рисунке 0° — задаёт `setOrientation`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#polar
#pragma once

#include "lobetools.h"
#include "roundwidget.h"

#include <functional>
#include <limits>

/// @brief Диаграмма одной решётки.
struct PolarPattern
{
    /// Постоянный номер кривой в документе.
    int id = 0;
    /// Имя в легенде.
    QString name;
    /// Цвет линии.
    QColor color;
    /// Углы по возрастанию, градусы.
    std::vector<double> angle;
    /// Нормированный модуль |F|, 1 — внешняя окружность; NaN — значения нет.
    std::vector<double> value;
};

/// @brief Виджет полярной диаграммы. Параметр точек и маркеров — угол, градусы.
class PolarWidget : public RoundWidget
{
    Q_OBJECT

public:
    using RoundWidget::RoundWidget;

    /// @brief Заменяет диаграммы; маркеры и масштаб сохраняются.
    /// @param[in] patterns  диаграммы
    void setPatterns(const QList<PolarPattern> &patterns);
    /// @brief Возвращает показанные диаграммы.
    /// @return Диаграммы в порядке легенды.
    const QList<PolarPattern> &patterns() const { return m_patterns; }
    /// @brief Задаёт масштаб вдоль радиуса.
    /// @param[in] decibels  true — децибелы, false — линейный
    /// @param[in] range     уровень в центре, дБ ниже внешней окружности; больше 0
    void setScale(bool decibels, double range);
    /// @brief Задаёт величину внешней окружности: подписи окружностей становятся абсолютными.
    /// @param[in] rim  в децибелах — уровень, дБ; в линейном масштабе — значение, больше 0. Значения кривых
    ///                 по-прежнему относятся к внешней окружности
    void setRim(double rim);
    /// @brief Задаёт штриховую окружность уровня: на ней отмечаются пересечения с диаграммами и ширина главных лепестков.
    /// @param[in] db  уровень, дБ относительно внешней окружности; 0 — окружности нет
    void setLevel(double db);
    /// @brief Показывает или убирает круг уровня, границы и ширину лепестков.
    /// @param[in] on  false — на графике только кривые; `lobes()` считаются по-прежнему
    void setMarks(bool on)
    {
        m_marks = on;
        update();
    }
    /// @brief Отмечает кружками первую и последнюю точки: у кривой по частоте видно направление.
    void setEnds(bool on) { m_ends = on; }
    /// @brief Задаёт, где на диаграмме угол 0 и куда растут углы. По умолчанию — справа, против часовой стрелки.
    /// @param[in] zero       направление угла 0, градусы против часовой стрелки от оси X
    /// @param[in] clockwise  true — углы растут по часовой стрелке
    void setOrientation(double zero, bool clockwise);
    /// @brief Переводит точку диаграммы в угол шкалы.
    /// @param[in] z  точка плоскости
    /// @return Угол, градусы: 0 … 360, а если у кривых есть отрицательные углы, -180 … 180.
    double angleAt(Complex z) const;
    /// @brief Точка диаграммы.
    /// @param[in] angle  угол, градусы
    /// @param[in] value  модуль |F|
    /// @return Точка плоскости при нынешних масштабе и повороте.
    Complex pointAt(double angle, double value) const { return radiusOf(value) * rimPoint(angle); }
    /// @brief Лепестки и пересечения с уровнем, которые показаны на рисунке; порядок — как у диаграмм.
    const std::vector<tmclobe::Report> &lobes() const { return m_lobes; }
    /// @brief Задаёт рисунок под кривыми, над сеткой.
    /// @param[in] paint  получает кисть, центр диаграммы, радиус внешней окружности в точках и признак печати на
    ///                   белом листе; пусто — рисунка нет
    void setBackdrop(std::function<void(QPainter &, const QPointF &, double, bool)> paint);

    /// @brief Переводит значение в расстояние от центра.
    /// @param[in] value  модуль |F|
    /// @return Радиус, 1 — внешняя окружность; ниже шкалы — 0.
    double radiusOf(double value) const;
    /// @brief Переводит расстояние от центра в значение.
    /// @param[in] radius  радиус, 1 — внешняя окружность
    /// @return Модуль |F|.
    double valueOf(double radius) const;

protected:
    /// @brief Рисует лучи, окружности уровней и подписи.
    /// @param[in,out] p  кисть
    /// @param[in]     c  место и краски
    void paintGrid(QPainter &p, const Canvas &c) const override;
    /// @brief Рисует границы главных лепестков, точки пересечения с уровнем и ширину.
    void paintOver(QPainter &p, const Canvas &c) const override;
    /// @brief Самая длинная подпись угла.
    /// @return Текст.
    QString rimLabel() const override { return QStringLiteral("-150°"); }
    /// @brief Концы у диаграммы не отмечаются: кривая обычно замкнута.
    /// @return false.
    bool showsEnds() const override { return m_ends; }

private:
    /// @brief Переводит диаграммы в точки плоскости при нынешнем масштабе.
    void rebuild();
    /// @brief Переводит угол шкалы в точку внешней окружности.
    /// @param[in] angle  угол, градусы
    /// @return Точка плоскости.
    Complex rimPoint(double angle) const;

    /// Диаграммы.
    QList<PolarPattern> m_patterns;
    /// Децибелы вдоль радиуса.
    bool m_decibels = true;
    /// Уровень в центре, дБ ниже внешней окружности.
    double m_range = 40;
    /// Величина внешней окружности; NaN — подписи относительные: 0 дБ или 1.
    double m_rim = std::numeric_limits<double>::quiet_NaN();
    /// @brief Находит лепестки по нынешнему уровню.
    void findLobes();

    /// Лепестки диаграмм; пусто — уровень не задан.
    std::vector<tmclobe::Report> m_lobes;
    /// Уровень штриховой окружности, дБ; 0 — нет.
    double m_level = 0;
    /// Подписи углов -180 ... 180 вместо 0 ... 360.
    bool m_marks = true;
    bool m_signed = false;
    /// Отмечать концы кривых.
    bool m_ends = false;
    /// Направление угла 0, градусы против часовой стрелки от оси X.
    double m_zero = 0;
    /// Углы растут по часовой стрелке.
    bool m_clockwise = false;
    /// Рисунок под кривыми; может быть пуст.
    std::function<void(QPainter &, const QPointF &, double, bool)> m_backdrop;
};

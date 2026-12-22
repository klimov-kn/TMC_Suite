// plotwidget.h — простой график для дополнительных окон вьюверов.
//
// Главный график вьюверов рисует код Windows-версии и здесь не используется. Этот виджет
// нужен окнам, которые показывают производные величины: разность фаз, фазовую диаграмму.

/// @file plotwidget.h
/// @brief График нескольких кривых: оси, сетка, легенда, координаты под мышью, масштаб, копирование.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#plot
#pragma once

#include <QColor>
#include <QList>
#include <QRectF>
#include <QString>

#include "chartwidget.h"

#include <vector>

/// @brief Одна кривая графика.
struct PlotSeries
{
    /// Имя в легенде и в скопированной таблице.
    QString name;
    /// Цвет линии.
    QColor color;
    /// Абсциссы.
    std::vector<double> x;
    /// Ординаты, столько же; NaN — разрыв линии.
    std::vector<double> y;
    /// Шаг ординаты, больше которого точки не соединяются (переход +-180°); 0 — соединяются все.
    double jump = 0;
    /// true — точки отмечаются кружками (отдельные излучатели, отсчёты). Если точек больше, чем
    /// помещается кружков, рисуются мелкие точки без соединительной линии.
    bool dots = false;
    /// Бледная копия той же кривой, сдвинутая по X на это число («до» и «после» сдвига); 0 — без копии.
    double ghost = 0;
    /// Пояснение после имени на своей дорожке (см. `PlotWidget::setLanes`).
    QString note;
    /// true — ординаты отложены по правой оси (см. `PlotWidget::setRightAxis`).
    bool right = false;
    /// true — штриховая линия.
    bool dash = false;
    /// Подписанные точки: номер точки и текст рядом с ней. Подпись, которой нет места, не рисуется — кружок остаётся.
    std::vector<std::pair<size_t, QString>> tags;
};

/// @brief Виджет графика.
///
/// Колесо — масштаб около указателя, с Ctrl — только по X, с Shift — только по Y; двойной щелчок —
/// весь график, по подписи кривой — её цвет. Маркеры, пределы, единицы и цвета — в `ChartWidget`.
/// @note Потоки: только поток интерфейса.
class PlotWidget : public ChartWidget
{
    Q_OBJECT

public:
    /// @brief Создаёт пустой график.
    /// @param[in] parent  родитель
    explicit PlotWidget(QWidget *parent = nullptr);
    /// @brief Задаёт наименьший размах оси Y: разброс меньше него — шум округления.
    /// @param[in] span  размах в единицах оси; 0 — любой разброс растягивается на весь график
    void setSmallestSpanY(double span) { m_smallestSpanY = span; }

    /// @brief Задаёт участок оси Y, который показывается всегда: при смене кадров масштаб не прыгает.
    /// @param[in] lo  нижняя граница, единицы оси
    /// @param[in] hi  верхняя граница; меньше нижней — участок не задан
    void setKeptY(double lo, double hi)
    {
        m_keptLow = lo;
        m_keptHigh = hi;
    }

    /// @brief Добавляет правую ось Y для кривых с `PlotSeries::right`; масштаб колесом общий с левой.
    /// @param[in] name  название с единицей; пустое — оси нет, кривые относятся к левой
    /// @param[in] lo    нижняя граница; не меньше верхней — по данным
    /// @param[in] hi    верхняя граница
    void setRightAxis(const QString &name, double lo = 0, double hi = 0);
    /// Название правой оси.
    const QString &rightAxis() const { return m_rightName; }
    /// @brief Видимый участок правой оси.
    std::pair<double, double> visibleRight() const { return {toRight(m_range.top()), toRight(m_range.bottom())}; }

    /// @brief Заменяет кривые.
    /// @param[in] series    кривые
    /// @param[in] keepZoom  true — масштаб, выбранный колесом, сохраняется (обновление данных);
    ///                      false — показать кривые целиком
    void setSeries(const QList<PlotSeries> &series, bool keepZoom = false);
    /// @brief Возвращает показанные кривые.
    /// @return Кривые в порядке легенды.
    const QList<PlotSeries> &series() const { return m_series; }
    /// @brief Возвращает видимую область в единицах осей.
    /// @return Прямоугольник; `top` — нижняя граница Y.
    QRectF range() const;
    /// @brief Показывает все кривые целиком (по точкам с конечными значениями).
    void resetRange() override;
    /// @brief Рисует каждую видимую кривую на своей дорожке: ось X общая, шкала Y у дорожек одинаковая.
    void setLanes(bool on);
    bool lanes() const { return m_lanes; }
    /// @brief Показывает участок оси X (значения графика), ось Y не меняется.
    void showX(double lo, double hi);
    bool hasLog() const override { return true; }
    std::pair<double, double> visible(Axis a) const override;
    QStringList curveNames() const override;
    QColor ownColor(int curve) const override { return m_series.value(curve).color; }
    /// @brief Возвращает таблицу кривых для вставки в редактор таблиц.
    /// @return Текст с табуляциями: у каждой кривой свои столбцы X и Y; разрыв — пустая ячейка.
    QString dataAsText() const override;
    QString cursorText(double x, double y) const override;

    /// @brief Желаемый размер.
    /// @return 760 x 460 точек.
    QSize sizeHint() const override { return QSize(760, 460); }
    /// @brief Наименьший размер, при котором подписи осей помещаются.
    /// @return 320 x 220 точек.
    QSize minimumSizeHint() const override { return QSize(320, 220); }

signals:
    /// @brief Указатель над областью графика.
    /// @param[in] x  значение оси X
    /// @param[in] y  значение оси Y
    void cursorMoved(double x, double y);

protected:
    /// @brief Рисует сетку, подписи, кривые и легенду.
    void paintChart(QPainter &p) override;
    QString rightUnit() const override;
    void mousePressEvent(QMouseEvent *e) override;
    /// @brief Сообщает координаты под указателем.
    /// @param[in] e  событие мыши
    void mouseMoveEvent(QMouseEvent *e) override;
    bool findPoint(const QPointF &at, ChartMarker *m) const override;
    bool findExtreme(int curve, bool maximum, ChartMarker *m) const override;
    bool stepPoint(ChartMarker *m, int dx, int dy) const override;
    ChartReading read(const ChartMarker &m) const override;
    bool markerPoint(const ChartMarker &m, QPointF *at) const override;
    int legendAt(const QPointF &at) const override;
    /// @brief Меняет масштаб около указателя.
    /// @param[in] e  событие колеса
    void wheelEvent(QWheelEvent *e) override;

private:
    /// @brief Область кривых внутри виджета.
    /// @return Прямоугольник, точки экрана.
    QRectF plotRect() const;
    /// @param[in] legend  строк легенды
    QRectF plotRect(int legend) const;
    /// @brief Рисует подписанные точки кривых (`PlotSeries::tags`).
    void paintTags(QPainter &p);
    /// @brief Число строк легенды при нынешней ширине.
    int legendRows() const;
    /// @brief Переводит точку экрана в значения осей.
    /// @param[in] p  точка виджета
    /// @return Значения осей.
    QPointF toValue(const QPointF &p) const;

    /// Кривые.
    QList<PlotSeries> m_series;
    /// Место значения на оси: само значение или его десятичный логарифм; NaN — на такой оси не показать.
    double place(Axis a, double v) const;
    double value(Axis a, double place) const;
    /// Место ординаты кривой: у правой оси — через её соответствие левой.
    double placeY(const PlotSeries &s, double v) const { return isRight(s) ? m_rightScale * v + m_rightShift : place(Y, v); }
    double toRight(double place) const { return (place - m_rightShift) / m_rightScale; }
    bool isRight(const PlotSeries &s) const { return s.right && !m_rightName.isEmpty(); }
    /// Точка экрана по местам на осях.
    QPointF screen(double x, double y, int curve) const;
    /// Дорожек: видимых кривых или одна.
    int laneCount() const;
    /// Номер дорожки кривой.
    int laneOf(int curve) const;
    /// Рамка дорожки.
    QRectF laneRect(int lane) const;
    /// Рамка дорожки под точкой экрана.
    QRectF laneAt(const QPointF &p) const;
    /// Кривая маркера и номер его точки; -1 — нет.
    int seriesOf(const ChartMarker &m) const;
    int indexOf(const PlotSeries &s, double x) const;
    ChartMarker markerFor(int curve, size_t index) const;
    /// Видимая область в местах на осях (`place`).
    QRectF m_range;
    /// Наименьший размах оси Y, единицы оси.
    double m_smallestSpanY = 0;
    /// @name Всегда показываемый участок оси Y
    ///@{
    /// Границы, единицы оси; нижняя больше верхней — не задан.
    double m_keptLow = 0, m_keptHigh = -1;
    ///@}
    /// @name Правая ось
    ///@{
    /// Название; пустое — оси нет.
    QString m_rightName;
    /// Заданные границы; нижняя не меньше верхней — по данным.
    double m_rightLow = 0, m_rightHigh = 0;
    /// Место = значение × масштаб + сдвиг.
    double m_rightScale = 1, m_rightShift = 0;
    ///@}
    /// Масштаб изменён колесом: обновление данных его не сбрасывает.
    bool m_zoomed = false;
    /// Кривые на отдельных дорожках.
    bool m_lanes = false;
};

// roundwidget.h — основа круглых диаграмм: кривые на комплексной плоскости, маркеры, масштаб.

/// @file roundwidget.h
/// @brief Общая часть диаграммы Смита и полярной диаграммы: размещение, легенда, кривые, маркеры, мышь, печать.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Диаграмма — единичный круг;
/// вместе с легендой она всегда вписана в окно. Сетку рисует производный класс. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#round
#pragma once

#include <QColor>
#include <QList>

#include "chartwidget.h"

#include <complex>
#include <vector>

/// @brief Кривая круглой диаграммы.
struct RoundCurve
{
    /// Постоянный номер кривой в документе: по нему маркер находит свою кривую после обновления данных.
    int id = 0;
    /// Имя в легенде.
    QString name;
    /// Цвет линии.
    QColor color;
    /// Параметр точек, по которому стоят маркеры: частота, ГГц, или угол, градусы.
    std::vector<double> param;
    /// Точки плоскости, столько же; NaN — значения нет, линия рвётся.
    std::vector<std::complex<double>> point;
};

/// @brief Маркер: точка кривой с заданным параметром.
struct RoundMarker
{
    /// Номер кривой (`RoundCurve::id`).
    int curve = 0;
    /// Параметр точки (см. `RoundCurve::param`).
    double param = 0;
};

/// @brief Виджет круглой диаграммы.
///
/// Щелчок по кривой ставит маркер, перетаскивание ведёт его по кривой, стрелки влево и вправо
/// сдвигают выбранный маркер на точку, правый щелчок убирает. Колесо — масштаб около указателя,
/// перетаскивание пустого места — сдвиг, двойной щелчок — вся диаграмма.
class RoundWidget : public ChartWidget
{
    Q_OBJECT

public:
    /// Точка плоскости диаграммы.
    using Complex = std::complex<double>;

    /// @brief Создаёт пустую диаграмму.
    /// @param[in] parent  родитель
    explicit RoundWidget(QWidget *parent = nullptr);

    /// @name Общая часть графиков: здесь она даёт только цвета, маркеры у круглых диаграмм свои
    ///@{
    bool hasAxes() const override { return false; }
    bool hasMarkers() const override { return false; }
    std::pair<double, double> visible(Axis) const override { return {-1, 1}; }
    void resetRange() override { resetView(); }
    QStringList curveNames() const override;
    QColor ownColor(int curve) const override { return m_curves.value(curve).color; }
    QString dataAsText() const override { return QString(); }
    ///@}

    /// @brief Заменяет кривые; маркеры и масштаб сохраняются.
    /// @param[in] curves  кривые
    void setCurves(const QList<RoundCurve> &curves);
    /// @brief Возвращает показанные кривые.
    /// @return Кривые в порядке легенды.
    const QList<RoundCurve> &curves() const { return m_curves; }

    /// @brief Ставит маркер в ближайшую по параметру точку кривой и выбирает его.
    /// @param[in] curve  номер кривой (`RoundCurve::id`)
    /// @param[in] param  параметр точки
    void addMarker(int curve, double param);
    /// @brief Убирает все маркеры.
    void clearMarkers();
    /// @brief Возвращает маркеры.
    /// @return Маркеры в порядке номеров; маркер кривой, данных которой сейчас нет, тоже в списке.
    const QList<RoundMarker> &markers() const { return m_markers; }
    /// @brief Находит точку маркера в нынешних данных.
    /// @param[in]  marker  маркер
    /// @param[out] curve   кривая; может быть NULL
    /// @return Номер точки; -1 — кривой или значения нет.
    int pointOf(const RoundMarker &marker, const RoundCurve **curve = nullptr) const;

    /// @brief Переводит точку плоскости в точку виджета.
    /// @param[in] z  точка плоскости
    /// @return Точка экрана.
    QPointF toScreen(Complex z) const;
    /// @brief Переводит точку виджета в точку плоскости.
    /// @param[in] p  точка экрана
    /// @return Точка плоскости.
    Complex toPlane(const QPointF &p) const;
    /// @brief Показывает всю диаграмму.
    void resetView();
    /// @brief Рисует диаграмму для печати: белый фон, вся диаграмма целиком.
    /// @param[in,out] p     кисть; единица — точка 1/96 дюйма
    /// @param[in]     area  место на листе
    void paintOnPaper(QPainter &p, const QRectF &area) const;

    /// @brief Желаемый размер.
    /// @return 680 x 560 точек.
    QSize sizeHint() const override { return QSize(680, 560); }
    /// @brief Наименьший размер, при котором подписи сетки читаются.
    /// @return 260 x 240 точек.
    QSize minimumSizeHint() const override { return QSize(260, 240); }

signals:
    /// @brief Указатель над диаграммой.
    /// @param[in] re  действительная часть точки плоскости
    /// @param[in] im  мнимая часть
    void cursorMoved(double re, double im);
    /// @brief Маркер поставлен, сдвинут или убран.
    void markersChanged();

protected:
    /// @brief Место и краски рисования сетки.
    struct Canvas
    {
        /// Центр видимой части.
        QPointF center;
        /// Радиус единичной окружности, точки.
        double radius;
        /// Точка плоскости в центре видимой части.
        Complex middle;
        /// true — печать на белом листе.
        bool paper;
        /// Цвет маркеров и имён.
        QColor ink;
        /// Цвет подписей и главных линий сетки.
        QColor dim;

        /// @brief Переводит точку плоскости в точку рисования.
        /// @param[in] z  точка плоскости
        /// @return Точка.
        QPointF at(Complex z) const
        {
            const Complex d = (z - middle) * radius;
            return center + QPointF(d.real(), -d.imag());
        }
    };

    /// @brief Рисует сетку и подписи под кривыми.
    /// @param[in,out] p  кисть; область рисования ограничена местом диаграммы
    /// @param[in]     c  место и краски
    virtual void paintGrid(QPainter &p, const Canvas &c) const = 0;
    /// @brief Рисует отметки поверх кривых.
    virtual void paintOver(QPainter &, const Canvas &) const {}
    /// @brief Самая длинная подпись снаружи окружности: под неё оставляется место.
    /// @return Текст.
    virtual QString rimLabel() const = 0;
    /// @brief Сообщает, отмечать ли первую и последнюю точки кривых кружками.
    /// @return true — отмечать.
    virtual bool showsEnds() const { return true; }

    /// @brief Рисует диаграмму на экране.
    void paintChart(QPainter &p) override;
    /// Вся диаграмма, без увеличения: в SVG нет обрезки, линии легли бы на имена кривых.
    void paintPaper(QPainter &p) override;
    /// @brief Ставит, выбирает или убирает маркер; начинает сдвиг диаграммы.
    /// @param[in] e  событие мыши
    void mousePressEvent(QMouseEvent *e) override;
    /// @brief Ведёт маркер по кривой, сдвигает диаграмму или сообщает координаты.
    /// @param[in] e  событие мыши
    void mouseMoveEvent(QMouseEvent *e) override;
    /// @brief Заканчивает перетаскивание.
    void mouseReleaseEvent(QMouseEvent *) override;
    /// @brief Показывает всю диаграмму.
    void mouseDoubleClickEvent(QMouseEvent *) override;
    /// @brief Меняет масштаб около указателя.
    /// @param[in] e  событие колеса
    void wheelEvent(QWheelEvent *e) override;
    /// @brief Сдвигает выбранный маркер стрелками, убирает клавишей Delete.
    /// @param[in] e  событие клавиатуры
    void keyPressEvent(QKeyEvent *e) override;

private:
    /// @brief Размещение диаграммы и легенды.
    struct Layout
    {
        /// Центр видимой части на экране.
        QPointF center;
        /// Радиус единичной окружности, точки.
        double radius = 1;
        /// Место диаграммы.
        QRectF chart;
        /// Место легенды.
        QRectF legend;
    };
    /// @brief Делит место между диаграммой и легендой: легенда слева или сверху — где диаграмма крупнее.
    /// @param[in] area  всё место
    /// @param[in] fm    размеры шрифта
    /// @return Размещение при масштабе 1.
    Layout layout(const QRectF &area, const QFontMetricsF &fm) const;
    /// @brief Рисует диаграмму с легендой.
    /// @param[in,out] p      кисть
    /// @param[in]     area   всё место
    /// @param[in]     paper  true — белый фон, без масштаба и сдвига
    void paintAll(QPainter &p, const QRectF &area, bool paper) const;
    /// @brief Рисует кривые и маркеры.
    /// @param[in,out] p  кисть
    /// @param[in]     c  место и краски
    void paintCurves(QPainter &p, const Canvas &c) const;
    /// @brief Находит маркер под указателем.
    /// @param[in] p  точка виджета
    /// @return Номер в списке; -1 — маркера нет.
    int markerAt(const QPointF &p) const;
    /// @brief Шрифт подписей диаграммы.
    /// @return Шрифт с размером в точках экрана.
    QFont chartFont() const;

    /// Кривые.
    QList<RoundCurve> m_curves;
    /// Маркеры.
    QList<RoundMarker> m_markers;
    /// Выбранный маркер; -1 — нет.
    int m_selected = -1;
    /// Увеличение; 1 — вся диаграмма.
    double m_zoom = 1;
    /// Точка плоскости в центре экрана.
    Complex m_middle;
    /// Маркер ведут мышью.
    bool m_dragMarker = false;
    /// Диаграмму сдвигают мышью.
    bool m_pan = false;
    /// Последнее нажатие поставило новый маркер.
    bool m_justAdded = false;
    /// Последняя точка сдвига.
    QPointF m_last;
};

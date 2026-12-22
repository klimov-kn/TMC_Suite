// mapwidget.h — таблица значений цветом или объёмной поверхностью.
/// @file mapwidget.h
/// @brief Картина «угол — время» (или «угол — частота») цветом и та же таблица поверхностью, которую вращают мышью.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Поверхность рисуется QPainter, без OpenGL.
/// Только поток интерфейса.
#pragma once

#include "chartwidget.h"
#include "sensortools.h"

#include <QImage>
#include <QPointF>
#include <QString>
#include <QWidget>

/// Картина или поверхность.
class MapWidget : public ChartWidget
{
    Q_OBJECT

public:
    explicit MapWidget(QWidget *parent);

    /// Шкала цвета.
    enum class Scale
    {
        Signed,     ///< от -максимум до +максимум, ноль — посередине
        Positive,   ///< от 0 до максимума
        Levels      ///< децибелы: от -depth до 0
    };

    /// @brief Ставит данные.
    /// @param[in] g      таблица; nx = 0 — картина пуста
    /// @param[in] scale  шкала
    /// @param[in] depth  глубина шкалы уровней, дБ
    /// @param[in] top    верх шкалы уровней, дБ; NaN — в ячейке нет значения
    void setData(const tmcsens::Grid &g, Scale scale, double depth, double top = 0);
    /// Плавный переход между ячейками картины.
    void setSmooth(bool on) { m_smooth = on; }
    /// @brief Названия осей: по горизонтали, по вертикали и величины.
    void setAxisNames(const QString &x, const QString &y, const QString &v);
    void resetRange() override;
    std::pair<double, double> visible(Axis a) const override;
    /// @brief Включает поверхность.
    void setSurface(bool on);
    bool surface() const { return m_surface; }
    /// @brief Поворот поверхности: азимут и подъём взгляда, градусы.
    void setView(double azimuth, double elevation);
    double azimuth() const { return m_azimuth; }
    double elevation() const { return m_elevation; }
    /// Показанная таблица.
    const tmcsens::Grid &data() const { return m_grid; }
    /// Верх шкалы.
    double top() const { return m_top; }
    /// @brief Таблица для буфера обмена: первая строка — ось X, дальше — ось Y и значения.
    QString dataAsText() const override;

signals:
    /// Мышь над ячейкой картины.
    void cursorMoved(double x, double y, double value);
    /// Щелчок по картине.
    void picked(double x, double y);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    bool findPoint(const QPointF &at, ChartMarker *m) const override;
    bool findExtreme(int curve, bool maximum, ChartMarker *m) const override;
    bool stepPoint(ChartMarker *m, int dx, int dy) const override;
    ChartReading read(const ChartMarker &m) const override;
    bool markerPoint(const ChartMarker &m, QPointF *at) const override;
    QString quantity() const override { return m_x + QLatin1Char('|') + m_y; }

private:
    QRectF plotRect() const;
    double place(double v) const;       ///< место на шкале, 0…1
    QRgb color(double v) const;
    void drawScale(QPainter &p, const QRectF &r) const;
    void drawMap(QPainter &p);
    void drawSurface(QPainter &p);
    bool cell(const QPointF &at, int *i, int *j) const;
    double bottom() const { return m_scale == Scale::Levels ? m_top - m_depth : m_scale == Scale::Signed ? -m_top : 0; }
    /// Точка экрана по значениям осей.
    QPointF screen(double x, double y) const;

    tmcsens::Grid m_grid, m_coarse;
    Scale m_scale = Scale::Signed;
    double m_depth = 40, m_top = 0;
    QString m_x, m_y, m_v;
    QRectF m_range;         ///< видимый участок картины, значения осей; top — низ
    bool m_zoomed = false, m_smooth = false;
    QImage m_image;
    bool m_surface = false;
    double m_azimuth = -35, m_elevation = 30, m_zoom = 1;
    QPointF m_pressed;
};

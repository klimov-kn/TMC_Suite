// mapwidget.h — таблица значений цветом или объёмной поверхностью.
/// @file mapwidget.h
/// @brief Картина «угол — время» (или «угол — частота») цветом и та же таблица поверхностью, которую вращают мышью.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Поверхность рисуется QPainter, без OpenGL.
/// Только поток интерфейса.
#pragma once

#include "chartwidget.h"
#include "colorscale.h"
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
        Levels,     ///< децибелы: от -depth до 0
        Cyclic      ///< фаза: от -depth до +depth, концы шкалы — одно и то же значение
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
    double top() const { return m_fixed ? m_hi : m_top; }
    /// Низ шкалы.
    double bottom() const { return m_fixed ? m_lo : lowest(); }
    /// @brief Закрепляет пределы шкалы; при `lo` >= `hi` — снова по данным.
    void setColorLimits(double lo, double hi);
    bool hasColorLimits() const { return m_fixed; }
    /// Место самой карты на рисунке.
    QRectF plotRect() const;
    /// Место шкалы на рисунке.
    QRectF scaleRect() const;
    /// Величина, для которой выбирается шкала.
    colorscale::Use use() const;
    /// @brief Шкала, выбранная для величины; одна для всех картин программ просмотра, запоминается.
    static colorscale::Choice choice(colorscale::Use use);
    /// @brief Меняет шкалу: картины всех открытых окон перерисовываются.
    static void setChoice(colorscale::Use use, const colorscale::Choice &c);
    /// @brief Окно «Свойства шкалы».
    void openScale();
    /// @brief Меню правой кнопки: на шкале — список шкал и «Свойства».
    QMenu *createMenu(const QPointF &at) override;
    /// @brief Таблица для буфера обмена: первая строка — ось X, дальше — ось Y и значения.
    QString dataAsText() const override;

signals:
    /// Мышь над ячейкой картины.
    void cursorMoved(double x, double y, double value);
    /// Щелчок по картине.
    void picked(double x, double y);

protected:
    void paintChart(QPainter &p) override;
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
    double place(double v) const;       ///< место на шкале, 0…1
    QRgb color(double v) const;
    void drawScale(QPainter &p, const QRectF &r) const;
    void drawMap(QPainter &p);
    void drawSurface(QPainter &p);
    bool cell(const QPointF &at, int *i, int *j) const;
    /// Низ шкалы по данным.
    double lowest() const { return m_scale == Scale::Levels ? m_top - m_depth : m_scale == Scale::Positive ? 0 : -m_top; }
    void colorize();        ///< таблица цветов и картина по нынешней шкале
    /// Точка экрана по значениям осей.
    QPointF screen(double x, double y) const;

    tmcsens::Grid m_grid, m_coarse;
    Scale m_scale = Scale::Signed;
    double m_depth = 40, m_top = 0;
    QString m_x, m_y, m_v;
    QRectF m_range;         ///< видимый участок картины, значения осей; top — низ
    bool m_zoomed = false, m_smooth = false;
    QImage m_image;
    std::vector<QRgb> m_colors;     ///< цвета шкалы снизу вверх
    bool m_fixed = false;           ///< пределы шкалы закреплены
    double m_lo = 0, m_hi = 0;      ///< закреплённые пределы
    bool m_surface = false;
    double m_azimuth = -35, m_elevation = 30, m_zoom = 1;
    QPointF m_pressed;
};

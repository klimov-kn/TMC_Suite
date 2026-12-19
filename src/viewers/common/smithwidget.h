// smithwidget.h — круговая диаграмма (диаграмма Смита) для коэффициентов отражения.

/// @file smithwidget.h
/// @brief Рисование диаграммы Смита: сетки Z и Y, кривые по частоте, маркеры, окружность КСВ.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Диаграмма с легендой всегда
/// вписана в окно. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#smith
#pragma once

#include <QColor>
#include <QList>
#include <QWidget>

#include <vector>

#include "smithtools.h"

/// @brief Кривая диаграммы: коэффициент отражения по частоте.
struct SmithCurve
{
    /// Постоянный номер кривой в документе: по нему маркер находит свою кривую после обновления данных.
    int id = 0;
    /// Имя в легенде.
    QString name;
    /// Цвет линии.
    QColor color;
    /// Частоты, ГГц.
    std::vector<double> freq;
    /// Коэффициент отражения, столько же точек; NaN — значения нет, линия рвётся.
    std::vector<tmcsmith::Complex> gamma;
};

/// @brief Маркер: точка кривой на заданной частоте.
struct SmithMarker
{
    /// Номер кривой (`SmithCurve::id`).
    int curve = 0;
    /// Частота, ГГц.
    double freq = 0;
};

/// @brief Сетка диаграммы. Числа хранятся в настройках — менять нельзя.
enum SmithGrid
{
    /// Линии постоянных r и x.
    SMITH_GRID_Z = 0,
    /// Линии постоянных g и b.
    SMITH_GRID_Y = 1,
    /// Обе сетки.
    SMITH_GRID_ZY = 2
};

/// @brief Виджет диаграммы Смита.
///
/// Щелчок по кривой ставит маркер, перетаскивание ведёт его по кривой, стрелки влево и вправо
/// сдвигают выбранный маркер на точку, правый щелчок убирает. Колесо — масштаб около указателя,
/// перетаскивание пустого места — сдвиг, двойной щелчок — вся диаграмма.
class SmithWidget : public QWidget
{
    Q_OBJECT

public:
    /// @brief Создаёт пустую диаграмму.
    /// @param[in] parent  родитель
    explicit SmithWidget(QWidget *parent = nullptr);

    /// @brief Заменяет кривые; маркеры и масштаб сохраняются.
    /// @param[in] curves  кривые
    void setCurves(const QList<SmithCurve> &curves);
    /// @brief Возвращает показанные кривые.
    /// @return Кривые в порядке легенды.
    const QList<SmithCurve> &curves() const { return m_curves; }
    /// @brief Выбирает сетку.
    /// @param[in] grid  вид сетки
    void setGrid(SmithGrid grid);
    /// @brief Задаёт окружность постоянного КСВ.
    /// @param[in] vswr  КСВ; не больше 1 — окружности нет
    void setVswr(double vswr);

    /// @brief Ставит маркер в ближайшую по частоте точку кривой и выбирает его.
    /// @param[in] curve  номер кривой (`SmithCurve::id`)
    /// @param[in] freq   частота, ГГц
    void addMarker(int curve, double freq);
    /// @brief Убирает все маркеры.
    void clearMarkers();
    /// @brief Возвращает маркеры.
    /// @return Маркеры в порядке номеров; маркер кривой, данных которой сейчас нет, тоже в списке.
    const QList<SmithMarker> &markers() const { return m_markers; }
    /// @brief Находит точку маркера в нынешних данных.
    /// @param[in]  marker  маркер
    /// @param[out] curve   кривая; может быть NULL
    /// @return Номер точки; -1 — кривой или значения нет.
    int pointOf(const SmithMarker &marker, const SmithCurve **curve = nullptr) const;

    /// @brief Переводит коэффициент отражения в точку виджета.
    /// @param[in] gamma  коэффициент отражения
    /// @return Точка экрана.
    QPointF toScreen(tmcsmith::Complex gamma) const;
    /// @brief Переводит точку виджета в коэффициент отражения.
    /// @param[in] p  точка экрана
    /// @return Коэффициент отражения.
    tmcsmith::Complex toGamma(const QPointF &p) const;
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
    /// @param[in] re  действительная часть коэффициента отражения
    /// @param[in] im  мнимая часть
    void cursorMoved(double re, double im);
    /// @brief Маркер поставлен, сдвинут или убран.
    void markersChanged();

protected:
    /// @brief Рисует диаграмму на экране.
    void paintEvent(QPaintEvent *) override;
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
    /// @brief Находит маркер под указателем.
    /// @param[in] p  точка виджета
    /// @return Номер в списке; -1 — маркера нет.
    int markerAt(const QPointF &p) const;
    /// @brief Шрифт подписей диаграммы.
    /// @return Шрифт с размером в точках экрана.
    QFont chartFont() const;

    /// Кривые.
    QList<SmithCurve> m_curves;
    /// Маркеры.
    QList<SmithMarker> m_markers;
    /// Выбранный маркер; -1 — нет.
    int m_selected = -1;
    /// Сетка.
    SmithGrid m_grid = SMITH_GRID_Z;
    /// КСВ окружности.
    double m_vswr = 0;
    /// Увеличение; 1 — вся диаграмма.
    double m_zoom = 1;
    /// Коэффициент отражения в центре экрана.
    tmcsmith::Complex m_middle;
    /// Маркер ведут мышью.
    bool m_dragMarker = false;
    /// Диаграмму сдвигают мышью.
    bool m_pan = false;
    /// Последнее нажатие поставило новый маркер.
    bool m_justAdded = false;
    /// Последняя точка сдвига.
    QPointF m_last;
};

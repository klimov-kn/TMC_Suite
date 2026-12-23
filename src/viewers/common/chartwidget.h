// chartwidget.h — общая основа графиков дополнительных окон: единицы и пределы осей, маркеры, цвета.
/// @file chartwidget.h
/// @brief То, что умеет любой график дополнительного окна: маркеры, пределы и единицы осей, логарифм, цвета, меню.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Кривые рисует `PlotWidget`, картины —
/// `MapWidget`, круглые диаграммы — `RoundWidget`; окно настройки — `chartsettings.h`. Только поток интерфейса.
#pragma once

#include <QColor>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <utility>

#include "chartexport.h"

QT_BEGIN_NAMESPACE
class QMenu;
QT_END_NAMESPACE

/// Вид всех графиков дополнительных окон; хранится в `%APPDATA%/TMC_Suite_Qt/Charts.ini`.
struct ChartLook
{
    ChartLook();            ///< цвета оформления программы
    QColor back;            ///< фон
    QColor grid;            ///< сетка
    QColor axes;            ///< рамка и числа осей
    QColor text;            ///< названия осей и подписи
    double width = 1.6;     ///< толщина кривых, точки
};
/// Нынешний вид.
const ChartLook &chartLook();
/// @brief Меняет вид: графики всех открытых окон перерисовываются, выбор запоминается.
void setChartLook(const ChartLook &look);

/// Единица оси.
struct AxisUnit
{
    QString name;       ///< подпись
    double factor = 1;  ///< показанное = значение графика × factor
};
/// @brief Единицы, в которых можно показать ось; первая — родная.
/// @param[in] axis  название оси с единицей после последней запятой: «Время, нс»
QList<AxisUnit> axisUnits(const QString &axis);
/// @brief Название оси с другой единицей.
QString axisWithUnit(const QString &axis, const QString &unit);

/// Маркер. Хранит место, а не номер точки: после нового расчёта он остаётся на своём месте.
struct ChartMarker
{
    QString quantity;   ///< величины осей: на графике другой величины маркер скрыт
    QString curve;      ///< имя кривой; у картины пусто
    double x = 0;       ///< значение оси X; у кривой с повторами X — номер точки
    double y = 0;       ///< значение оси Y (картина)
};

/// Отсчёт маркера в показанных единицах.
struct ChartReading
{
    bool valid = false; ///< false — кривой или величины сейчас нет на графике
    QString curve;      ///< имя кривой
    double x = 0, y = 0;    ///< координаты
    double value = 0;   ///< значение картины
    bool right = false; ///< значение Y относится к правой оси: у неё своя единица
};

/// Основа графика.
class ChartWidget : public QWidget
{
    Q_OBJECT

public:
    enum Axis { X = 0, Y = 1 };

    explicit ChartWidget(QWidget *parent);

    /// @name Возможности: от них зависят части окна настройки
    ///@{
    virtual bool hasAxes() const { return true; }       ///< пределы и единицы осей
    virtual bool hasLog() const { return false; }       ///< логарифмический масштаб
    virtual bool hasMarkers() const { return true; }    ///< маркеры этого класса
    ///@}

    /// @brief Задаёт названия осей с единицами. Единица, выбранная для этой величины раньше, возвращается.
    void setAxisNames(const QString &x, const QString &y);
    /// Название оси в выбранных единицах.
    QString axisName(Axis a) const;
    /// Единицы оси.
    const QList<AxisUnit> &units(Axis a) const { return m_axis[a].units; }
    /// Выбранная единица.
    int unit(Axis a) const { return m_axis[a].unit; }
    void setUnit(Axis a, int index);
    /// Показанное значение = значение графика × factor.
    double factor(Axis a) const { return m_axis[a].units.value(m_axis[a].unit).factor; }
    bool log(Axis a) const { return hasLog() && m_axis[a].log; }
    /// @brief Включает логарифмический масштаб.
    /// @param[in] remember  запомнить для этой величины во всех окнах; false — окно хранит выбор само
    void setLog(Axis a, bool on, bool remember = true);
    /// @brief Закрепляет пределы оси (значения графика); у каждой величины — свои.
    void setLimits(Axis a, double lo, double hi);
    /// @brief Возвращает автоматические пределы.
    void clearLimits(Axis a);
    bool hasLimits(Axis a) const { return m_axis[a].limits.contains(m_axis[a].name); }
    /// Закреплённые пределы.
    std::pair<double, double> limits(Axis a) const { return m_axis[a].limits.value(m_axis[a].name); }
    /// @brief Видимый участок оси, значения графика.
    virtual std::pair<double, double> visible(Axis a) const = 0;
    /// @brief Показывает всё: по закреплённым пределам, а где их нет — по данным.
    virtual void resetRange() = 0;

    /// @name Кривые
    ///@{
    virtual QStringList curveNames() const { return {}; }
    /// Цвет кривой, заданный окном.
    virtual QColor ownColor(int) const { return {}; }
    /// Показанный цвет: выбранный пользователем или заданный окном.
    QColor shownColor(int curve) const;
    /// @brief Меняет цвет кривой; недействительный — вернуть заданный окном. Запоминается для окон этого вида.
    void setCurveColor(int curve, const QColor &color);
    bool curveHidden(int curve) const;
    void setCurveHidden(int curve, bool on);
    ///@}

    /// @name Маркеры
    ///@{
    int markerCount() const { return int(m_markers.size()); }
    int selectedMarker() const { return m_selected; }
    void selectMarker(int index);
    void removeMarker(int index);
    void clearMarkers();
    /// @brief Ставит маркер в ближайшую к точке экрана точку данных.
    /// @param[in] index  какой переставить; -1 — новый
    /// @return false — ставить некуда.
    bool placeMarker(const QPointF &at, int index = -1);
    /// @brief Ставит маркер в наибольшее или наименьшее значение на видимом участке.
    bool addExtreme(int curve, bool maximum);
    /// Отсчёты всех маркеров.
    QList<ChartReading> readings() const;
    /// Отсчёты строками, как под графиком: у второго и следующих — разность с первым.
    QStringList markerLines() const;
    ///@}

    /// @brief Текст «X = …;  Y = …» в показанных единицах.
    virtual QString cursorText(double x, double y) const;

    /// @brief Рисунок для SVG и PDF: то же, что на экране, линиями и текстом, на белом фоне.
    /// @return Рисунок размером с график; действителен, пока график существует.
    VectorPicture vectorPicture();
    /// @brief Таблица данных для буфера обмена.
    virtual QString dataAsText() const = 0;
    /// @brief Открывает окно настройки графика.
    void openSettings();
    /// @brief Меню правой кнопки.
    /// @param[in] at  точка виджета
    virtual QMenu *createMenu(const QPointF &at);
    /// @brief Показывает график во весь экран или возвращает окно; то же — F11 в окне графика.
    void toggleFullScreen();

signals:
    /// Изменились маркеры или их отсчёты.
    void markersChanged();
    /// Изменились оси, кривые или цвета.
    void optionsChanged();

protected:
    /// @brief Добавляет окну графика клавишу F11.
    void showEvent(QShowEvent *e) override;
    /// @brief Рисует график на экране.
    void paintEvent(QPaintEvent *) override;
    /// @brief Рисует весь график: фон, оси, кривые, подписи; место — `width()` x `height()`, цвета — `chartLook()`.
    /// @param[in,out] p  кисть; шрифт уже выбран
    virtual void paintChart(QPainter &p) = 0;
    /// @brief То же для бумаги: `chartLook()` на это время — белый фон и тёмные надписи, светлые кривые темнее.
    /// @param[in,out] p  кисть; единица — точка экрана
    virtual void paintPaper(QPainter &p);
    /// true — рисуется файл SVG или PDF: обрезки по рамке там нет, лишнее отсекает сам график.
    static bool onPaper();
    /// Единица правой оси.
    virtual QString rightUnit() const { return {}; }

    /// @brief Находит точку данных рядом с точкой экрана.
    virtual bool findPoint(const QPointF &, ChartMarker *) const { return false; }
    virtual bool findExtreme(int, bool, ChartMarker *) const { return false; }
    /// @brief Соседняя точка данных.
    virtual bool stepPoint(ChartMarker *, int, int) const { return false; }
    virtual ChartReading read(const ChartMarker &) const { return {}; }
    /// @brief Точка экрана маркера; false — маркер не виден.
    virtual bool markerPoint(const ChartMarker &, QPointF *) const { return false; }
    /// Величины осей, к которым относятся новые маркеры.
    virtual QString quantity() const { return m_axis[X].name; }
    /// Подпись кривой под точкой экрана; -1 — нет.
    virtual int legendAt(const QPointF &) const { return -1; }

    /// @brief Действия с маркерами и меню. true — событие обработано.
    bool pressed(QMouseEvent *e);
    bool moved(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

    /// @brief Рисует маркеры с номерами.
    void drawMarkers(QPainter &p) const;
    /// Строк отсчётов, которым есть место.
    int markerRows() const;
    /// @brief Рисует отсчёты строками, начиная с точки.
    void drawReadings(QPainter &p, double x, double y, double width) const;
    /// Данные изменились: отсчёты маркеров — тоже.
    void dataChanged();

    QString unitName(Axis a) const { return m_axis[a].units.value(m_axis[a].unit).name; }
    /// Имя кривой без чисел, меняющихся с данными: по нему её узнают цвет и маркер.
    static QString curveKey(const QString &name);

private:
    struct AxisState
    {
        QString name;
        QList<AxisUnit> units;
        int unit = 0;
        bool log = false;
        QMap<QString, std::pair<double, double>> limits;
    };
    QString colorKey(int curve) const;
    int markerAt(const QPointF &at) const;

    AxisState m_axis[2];
    QSet<QString> m_hidden;
    QList<ChartMarker> m_markers;
    int m_selected = -1;
    bool m_drag = false;
};

/// @brief Круглый шаг делений: 1, 2 или 5 на степень десяти; 0 — участок вырожден.
double chartTickStep(double span, int count);

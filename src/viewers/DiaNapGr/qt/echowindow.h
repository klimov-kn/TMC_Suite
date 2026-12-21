// echowindow.h — окно «ЭПР объекта».

/// @file echowindow.h
/// @brief Погонная ЭПР по файлам `.t`: полярная диаграмма, график от угла, график от частоты, сводная таблица.
///
/// Часть модуля «Вьювер TMC_DN». Файлы только читаются; пока ядро считает, окно дополняется раз в секунду.
/// Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#echo
#pragma once

#include <functional>

#include "echoseries.h"
#include "echoshape.h"
#include "polarwidget.h"
#include "roundwindow.h"

QT_BEGIN_NAMESPACE
class QComboBox;
class QDoubleSpinBox;
QT_END_NAMESPACE

/// @brief Настройки окна, которые запоминаются между запусками. Числа хранятся в настройках — менять нельзя.
struct EchoSettings
{
    /// Вид для целей с углами: 0 — полярная диаграмма, 1 — график от угла, 2 — график от частоты.
    int view = 0;
    /// Единицы: 0 — дБ·м, 1 — метры.
    int unit = 0;
    /// Уровень в центре полярной диаграммы, дБ ниже внешней окружности.
    double range = 40;
    /// Показывать геометрию цели в центре полярной диаграммы.
    bool geometry = true;
};

/// @brief Окно «ЭПР объекта».
class EchoWindow : public RoundWindow
{
    Q_OBJECT

public:
    /// @brief Строит окно и включает слежение за файлами.
    /// @param[in] series    набор с хотя бы одной целью
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    EchoWindow(const EchoSeries &series, const EchoSettings &settings, const std::function<void(const EchoSettings &)> &save, QWidget *parent);

    /// @brief Спрашивает файл серии.
    /// @param[in] parent  окно программы
    /// @param[in] folder  начальная папка
    /// @return Путь; пусто — отказ.
    static QString chooseFile(QWidget *parent, const QString &folder = QString());
    /// @brief Добавляет цель; если пустая сцена не найдена, просит указать её файл. Ошибки показывает сообщением.
    /// @param[in,out] series  набор
    /// @param[in]     path    файл серии
    /// @param[in]     parent  окно, к которому относятся вопросы
    /// @return true — цель добавлена.
    static bool addTo(EchoSeries &series, const QString &path, QWidget *parent);

    /// @brief Возвращает цели с их ЭПР.
    /// @return Цели.
    const QList<EchoTarget> &targets() const { return m_series.targets(); }
    /// @brief Возвращает полярную диаграмму.
    /// @return Виджет; принадлежит окну.
    PolarWidget *chart() const { return m_chart; }
    /// @brief Возвращает график от угла или от частоты.
    /// @return Виджет; принадлежит окну.
    PlotWidget *plot() const { return m_plot; }
    /// @brief Возвращает геометрию, показанную на полярной диаграмме.
    /// @return Геометрия цели, выбранной в списке; `nullptr` — геометрия выключена или задания `.tpl` рядом нет.
    const EchoShape *shape() const;

private:
    /// @brief Кривая: ЭПР цели от угла или от частоты.
    struct Curve
    {
        /// Имя цели.
        QString name;
        /// Цвет.
        QColor color;
        /// Углы, градусы, или частоты, ГГц.
        std::vector<double> x;
        /// ЭПР, м.
        std::vector<double> sigma;
    };

    /// @brief Просит файл и добавляет цель.
    void addTarget();
    /// @brief Просит файл пустой сцены и назначает его выбранной цели.
    void chooseEmpty();
    /// @brief Перечитывает файлы; масштаб, маркеры и выбор сохраняются.
    void reload();
    /// @brief Обновляет списки видов, частот и углов по данным.
    void updateChoices();
    /// @brief Читает геометрию новых целей и обновляет список «Геометрия».
    void updateShapes();
    /// @brief Строит кривые выбранного вида, таблицу и замечание.
    /// @param[in] keepZoom  true — сохранить масштаб, выбранный колесом
    void rebuild(bool keepZoom);
    /// @brief Собирает кривые.
    /// @param[in] byAngle  true — от угла, false — от частоты
    /// @return Кривые в порядке целей; у цели без углов кривая от угла пуста.
    QList<Curve> curves(bool byAngle) const;
    /// @brief Заполняет таблицу.
    /// @param[in] curves   кривые
    /// @param[in] byAngle  true — от угла
    void fillSummary(const QList<Curve> &curves, bool byAngle);
    /// @brief Составляет замечание под графиком.
    /// @param[in] byAngle  true — показана зависимость от угла
    void fillNote(bool byAngle);
    /// @brief Применяет и запоминает настройки после изменения пользователем.
    void settingsChanged();
    /// @brief Переводит ЭПР в выбранные единицы.
    /// @param[in] sigma  ЭПР, м
    /// @return дБ·м или метры.
    double shownValue(double sigma) const;
    /// @brief Записывает ЭПР для таблицы.
    /// @param[in] sigma   ЭПР, м
    /// @param[in] digits  значащих цифр
    /// @return Число в выбранных единицах.
    QString valueText(double sigma, int digits) const;
    /// @brief Подпись единиц.
    /// @return «дБ·м» или «м» на языке интерфейса.
    QString unitText() const;
    /// @brief Показывает угол и ЭПР под указателем полярной диаграммы.
    /// @param[in] re  координата X точки диаграммы
    /// @param[in] im  координата Y
    void showCursor(double re, double im);
    /// @brief Заголовки столбцов таблицы маркеров и таблицы данных.
    /// @return Цель, угол, ЭПР в метрах, ЭПР в дБ·м.
    QStringList headers() const override;
    /// @brief Значения одной точки по столбцам `headers()` после имени цели.
    /// @param[in] curve   кривая
    /// @param[in] i       номер точки
    /// @param[in] digits  значащих цифр
    /// @return Тексты.
    QStringList cells(const RoundCurve &curve, int i, int digits) const override;

    /// Файлы и ЭПР.
    EchoSeries m_series;
    /// @brief Прочитанная геометрия цели.
    struct Shape
    {
        /// Папка, имя и файлы, по которым она прочитана.
        QString key;
        /// Геометрия.
        EchoShape shape;
    };
    /// Геометрия целей, в том же порядке.
    QList<Shape> m_shapes;
    /// Настройки.
    EchoSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const EchoSettings &)> m_save;
    /// Показанные кривые.
    QList<Curve> m_curves;
    /// Величина внешней окружности: дБ·м или метры.
    double m_rim = 0;
    /// Полоса усреднения выбрана пользователем: новые данные её не расширяют.
    bool m_bandChosen = false;
    /// Полярная диаграмма.
    PolarWidget *m_chart;
    /// График.
    PlotWidget *m_plot;
    /// Вид.
    QComboBox *m_view;
    /// Единицы.
    QComboBox *m_unit;
    /// Строка полосы усреднения.
    QWidget *m_bandRow;
    /// Начало полосы, ГГц.
    QDoubleSpinBox *m_from;
    /// Конец полосы, ГГц.
    QDoubleSpinBox *m_to;
    /// Строка выбора угла.
    QWidget *m_angleRow;
    /// Угол для графика от частоты.
    QComboBox *m_angle;
    /// Уровень в центре полярной диаграммы с подписью.
    QWidget *m_rangeBox;
    /// Уровень в центре, дБ.
    QDoubleSpinBox *m_range;
    /// Выбор цели, геометрия которой показана, с подписью.
    QWidget *m_shapeBox;
    /// Список: не показывать, цели с геометрией.
    QComboBox *m_shape;
    /// Сводная таблица.
    QTableWidget *m_summary;
};

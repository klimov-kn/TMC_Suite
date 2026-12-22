// spectrogramwindow.h — окна «Спектрограмма» и «Резонансы по звону».
/// @file spectrogramwindow.h
/// @brief Картина «время — частота» цветом и список резонансов по затуханию сигнала (ROADMAP 6.2).
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Вычисления — в `timefreqtools.h`.
/// Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#spectrum
#pragma once

#include "spectrumwindow.h"
#include "timefreqtools.h"

#include <QDialog>
#include <QImage>

QT_BEGIN_NAMESPACE
class QSpinBox;
QT_END_NAMESPACE

/// @brief Цвет шкалы уровней: от тёмно-фиолетового к светло-жёлтому (палитра типа «inferno»).
/// @param[in] x  место на шкале, 0…1
/// @return Цвет.
QRgb levelColor(double x);

/// @brief Настройки спектрограммы; хранит их программа.
struct SpectrogramSettings
{
    /// Окно кадра (`tmcspec::Taper`).
    int taper = tmcspec::TAPER_HANN;
    /// Перекрытие соседних кадров, %.
    double overlap = 75;
    /// Диапазон цвета ниже наибольшего значения, дБ.
    double depth = 60;
};

/// @brief Картина спектрограммы: время по горизонтали, частота по вертикали, уровень цветом.
///
/// Цвет — от наибольшего значения вниз на `depth` дБ, справа — шкала. Значения — в дБ относительно единичной
/// амплитуды, как в окне «Спектр сигнала».
class SpectrogramWidget : public QWidget
{
    Q_OBJECT

public:
    /// @brief Пустая картина.
    /// @param[in] parent  окно
    explicit SpectrogramWidget(QWidget *parent);

    /// @brief Ставит данные.
    /// @param[in] s      спектрограмма; frames = 0 — картина пуста
    /// @param[in] depth  диапазон цвета, дБ, больше нуля
    void setData(const tmcspec::Spectrogram &s, double depth);

    /// @brief Показанная спектрограмма.
    /// @return Данные последнего `setData`.
    const tmcspec::Spectrogram &data() const { return m_data; }

    /// @brief Верх шкалы цвета.
    /// @return Наибольшее значение, дБ; NaN — картина пуста.
    double top() const { return m_top; }

    /// @brief Таблица для буфера обмена: первая строка — частоты, ГГц; дальше — время кадра, нс, и уровни, дБ.
    /// @return Текст с табуляциями.
    QString dataAsText() const;

signals:
    /// @brief Указатель над картиной.
    /// @param[in] tNs   время, нс
    /// @param[in] fGHz  частота, ГГц
    /// @param[in] db    уровень, дБ; NaN — вне картины
    void cursorMoved(double tNs, double fGHz, double db);

protected:
    /// @brief Рисует оси, картину и шкалу.
    void paintEvent(QPaintEvent *) override;
    /// @brief Сообщает значение под указателем.
    void mouseMoveEvent(QMouseEvent *e) override;

private:
    /// @brief Прямоугольник картины.
    /// @return Область без подписей и шкалы.
    QRectF plotRect() const;
    /// Данные.
    tmcspec::Spectrogram m_data;
    /// Картина: столбец — кадр, строка — частота (верхняя строка — наибольшая частота).
    QImage m_image;
    /// Верх шкалы, дБ.
    double m_top = 0;
    /// Диапазон шкалы, дБ.
    double m_depth = 60;
};

/// @brief Окно «Спектрограмма».
///
/// Один сигнал документа, участок, длина кадра, перекрытие, окно и диапазон цвета. Немодальное; удаляется при
/// закрытии; следит за данными расчёта.
class SpectrogramWindow : public QDialog
{
    Q_OBJECT

public:
    /// @brief Строит окно.
    /// @param[in] source    сигналы документа
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] interval  участок между маркерами графика
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    SpectrogramWindow(const SpectrumWindow::Source &source, const std::function<size_t()> &stamp,
                      const SpectrumWindow::Interval &interval, const SpectrogramSettings &settings,
                      const std::function<void(const SpectrogramSettings &)> &save, QWidget *parent);

    /// @brief Картина.
    /// @return Виджет картины.
    SpectrogramWidget *picture() const { return m_picture; }

    /// @brief Замечание под картиной.
    /// @return Текст.
    QString note() const;

private:
    /// @brief Перечитывает сигналы; выбор сигнала сохраняется.
    void reload();
    /// @brief Считает и показывает спектрограмму.
    void rebuild();
    /// @brief Сохраняет настройки и пересчитывает.
    void settingsChanged();
    /// Источник сигналов.
    SpectrumWindow::Source m_source;
    /// Участок между маркерами.
    SpectrumWindow::Interval m_interval;
    /// Настройки.
    SpectrogramSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const SpectrogramSettings &)> m_save;
    /// Сигналы.
    std::vector<SignalCurve> m_curves;
    /// Выбор сигнала; данные элемента — `SignalCurve::id`.
    QComboBox *m_curve;
    /// Окно кадра.
    QComboBox *m_taper;
    /// Длина кадра, нс; 0 — автоматически.
    QDoubleSpinBox *m_frame;
    /// Перекрытие, %.
    QDoubleSpinBox *m_overlap;
    /// Диапазон цвета, дБ.
    QDoubleSpinBox *m_depth;
    /// Начало участка, нс; 0 — начало сигнала.
    QDoubleSpinBox *m_from;
    /// Конец участка, нс; 0 — конец сигнала.
    QDoubleSpinBox *m_to;
    /// Верхняя частота, ГГц; 0 — по спектру.
    QDoubleSpinBox *m_limit;
    /// Картина.
    SpectrogramWidget *m_picture;
    /// Замечание.
    QLabel *m_note;
};

/// @brief Настройки поиска резонансов; хранит их программа.
struct RingSettings
{
    /// Порог пиков относительно наибольшего, дБ.
    double floor = -40;
    /// Наибольшее число резонансов.
    int most = 10;
};

/// @brief Окно «Резонансы по звону».
///
/// Спектр участка после импульса (дБ, окно Блэкмана) с отмеченными резонансами и таблица: частота, добротность,
/// скорость затухания, время спада, уровень, качество подгонки.
class ResonanceWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// @brief Строит окно.
    /// @param[in] source    сигналы документа
    /// @param[in] stamp     отпечаток данных
    /// @param[in] interval  участок между маркерами графика
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    ResonanceWindow(const SpectrumWindow::Source &source, const std::function<size_t()> &stamp,
                    const SpectrumWindow::Interval &interval, const RingSettings &settings,
                    const std::function<void(const RingSettings &)> &save, QWidget *parent);

    /// @brief Найденные резонансы.
    /// @return Результат последнего расчёта.
    const std::vector<tmcspec::Resonance> &found() const { return m_found; }

private:
    /// @brief Перечитывает сигналы.
    void reload();
    /// @brief Ищет резонансы и строит график и таблицу.
    void rebuild();
    /// Источник сигналов.
    SpectrumWindow::Source m_source;
    /// Участок между маркерами.
    SpectrumWindow::Interval m_interval;
    /// Сохранение настроек.
    std::function<void(const RingSettings &)> m_save;
    /// Сигналы.
    std::vector<SignalCurve> m_curves;
    /// Найденное.
    std::vector<tmcspec::Resonance> m_found;
    /// Выбор сигнала.
    QComboBox *m_curve;
    /// Порог, дБ.
    QDoubleSpinBox *m_floor;
    /// Наибольшее число.
    QSpinBox *m_most;
    /// Начало участка, нс; 0 — после максимума сигнала.
    QDoubleSpinBox *m_from;
    /// Конец, нс; 0 — конец сигнала.
    QDoubleSpinBox *m_to;
    /// Верхняя частота, ГГц; 0 — по спектру.
    QDoubleSpinBox *m_limit;
    /// Таблица.
    QTableWidget *m_table;
};

// matchwindow.h — окно «Анализ согласования».

/// @file matchwindow.h
/// @brief Окно анализа элемента S: резонансы и полоса, Re и Im, сопротивление z(f), баланс мощности, согласующая цепь.
///
/// Часть модуля «Общие средства вьюверов», библиотека `tmc_viewer_ui`. Окно только читает данные и
/// следит за ними: пока ядро считает, график и таблица достраиваются. Только поток интерфейса.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#match
#pragma once

#include "curvewindow.h"
#include "matchtools.h"

QT_BEGIN_NAMESPACE
class QDoubleSpinBox;
QT_END_NAMESPACE

/// @brief Кривая для анализа: один элемент S.
struct MatchCurve
{
    /// Постоянный номер кривой в документе: по нему сохраняется выбор после обновления данных.
    int id = 0;
    /// Имя кривой.
    QString name;
    /// Цвет линии.
    QColor color;
    /// true — отражение: вход и мода приёмника совпадают с возбуждёнными.
    bool reflection = false;
    /// Возбуждённый вход, с 1.
    int input = 1;
    /// Возбуждённая мода, с 1.
    int mode = 1;
    /// true — элемент есть в файле, но среди кривых документа его нет.
    bool extra = false;
    /// Частоты, ГГц.
    std::vector<double> freq;
    /// Элемент S, столько же точек; нерассчитанные точки — как в файле.
    std::vector<tmcmatch::Complex> s;
    /// Сумма |S|^2 по всем входам и модам при этом возбуждении, столько же точек; NaN — не рассчитана;
    /// пусто — полной матрицы в файле нет.
    std::vector<double> power;
};

/// @brief Что показывает окно. Числа хранятся в настройках — менять нельзя.
enum MatchView
{
    /// |S| в дБ, резонансы и полоса по уровню.
    MATCH_VIEW_BAND = 0,
    /// Действительная и мнимая части S.
    MATCH_VIEW_REIM = 1,
    /// Нормированное сопротивление r и x.
    MATCH_VIEW_Z = 2,
    /// Доля мощности, не вышедшей через входы.
    MATCH_VIEW_BALANCE = 3,
    /// Согласующая цепь: |S| до и после.
    MATCH_VIEW_NETWORK = 4
};

/// @brief Настройки окна; хранит их программа.
struct MatchSettings
{
    /// Вид (`MatchView`).
    int view = MATCH_VIEW_BAND;
    /// Уровень полосы отражения, дБ.
    double levelReflection = -10;
    /// Уровень полосы передачи, дБ.
    double levelTransmission = -3;
    /// Линия уровня на графике.
    bool marks = true;
    /// Ширина подводящего волновода, мм; 0 — волна ТЕМ.
    double width = 0;
    /// Проницаемость заполнения подводящей линии.
    double eps = 1;
};

/// @brief Окно «Анализ согласования».
///
/// Немодальное; удаляется при закрытии.
class MatchWindow : public CurveWindow
{
    Q_OBJECT

public:
    /// Источник данных: читает кривые документа заново.
    using Source = std::function<std::vector<MatchCurve>()>;

    /// @brief Строит окно и включает слежение за данными.
    /// @param[in] source    источник данных
    /// @param[in] stamp     отпечаток данных (см. `followData`)
    /// @param[in] settings  начальные настройки
    /// @param[in] save      вызывается при каждом изменении настроек
    /// @param[in] parent    окно программы
    MatchWindow(const Source &source, const std::function<size_t()> &stamp, const MatchSettings &settings,
                const std::function<void(const MatchSettings &)> &save, QWidget *parent);

private:
    /// @brief Перечитывает кривые; выбранная кривая сохраняется.
    void reload();
    /// @brief Перестраивает график, таблицу и замечание для выбранного вида.
    /// @param[in] keepZoom  true — сохранить масштаб, выбранный колесом
    void rebuild(bool keepZoom);
    /// @brief Применяет и сохраняет настройки после изменения пользователем.
    void settingsChanged();
    /// @brief Показывает элементы управления, нужные выбранному виду.
    /// @param[in] curve  выбранная кривая; NULL — кривых нет
    void showControls(const MatchCurve *curve);
    /// @brief Строит |S|, уровень и таблицу резонансов.
    /// @param[in] c         кривая
    /// @param[in] keepZoom  сохранить масштаб
    void showBand(const MatchCurve &c, bool keepZoom);
    /// @brief Строит Re и Im элемента S.
    /// @param[in] c         кривая
    /// @param[in] keepZoom  сохранить масштаб
    void showReIm(const MatchCurve &c, bool keepZoom);
    /// @brief Строит r и x.
    /// @param[in] c         кривая отражения
    /// @param[in] keepZoom  сохранить масштаб
    void showImpedance(const MatchCurve &c, bool keepZoom);
    /// @brief Строит долю мощности, не вышедшей через входы.
    /// @param[in] c         кривая
    /// @param[in] keepZoom  сохранить масштаб
    void showBalance(const MatchCurve &c, bool keepZoom);
    /// @brief Подбирает цепи, заполняет таблицу и строит |S| до и после.
    /// @param[in] c         кривая отражения
    /// @param[in] keepZoom  сохранить масштаб
    void showNetwork(const MatchCurve &c, bool keepZoom);
    /// @brief Возвращает S с учётом флажка X-ядра.
    /// @param[in] c  кривая
    /// @return Отражение; нерассчитанные точки — NaN.
    std::vector<tmcmatch::Complex> reflectionOf(const MatchCurve &c) const;

    /// Источник данных.
    Source m_source;
    /// Настройки.
    MatchSettings m_settings;
    /// Сохранение настроек.
    std::function<void(const MatchSettings &)> m_save;
    /// Прочитанные кривые.
    std::vector<MatchCurve> m_curves;
    /// Выбор кривой; данные элемента — `MatchCurve::id`.
    QComboBox *m_curve;
    /// Выбор вида.
    QComboBox *m_view;
    /// Подпись уровня.
    QLabel *m_levelLabel;
    /// Уровень полосы, дБ.
    QDoubleSpinBox *m_level;
    /// Флажок «Отметки уровня».
    QCheckBox *m_marks;
    /// Данные рассчитаны X-ядром.
    QCheckBox *m_xKernel;
    /// Строка параметров согласующей цепи.
    QWidget *m_lineRow;
    /// Частота согласования, ГГц.
    QDoubleSpinBox *m_freq;
    /// Ширина волновода, мм.
    QDoubleSpinBox *m_width;
    /// Проницаемость заполнения.
    QDoubleSpinBox *m_eps;
    /// Таблица резонансов или цепей.
    QTableWidget *m_table;
    /// Частоту согласования задал пользователь; false — берётся середина графика.
    bool m_freqChosen = false;
};

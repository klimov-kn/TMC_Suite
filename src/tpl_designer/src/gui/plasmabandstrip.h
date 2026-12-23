/// @file plasmabandstrip.h
/// @brief Полоса частот с зонами плазмы: «проходит», «не проходит», резонанс.
///
/// Часть интерфейса TPL Designer. Стоит в «Калькуляторе среды и волновода». Границы зон — те же
/// частоты f_L, f_UH, f_R, что у проверки задания (`tpl::plasmaBands`).
/// @see https://www.tamic.ru/docs/theory/plasma.html#cutoffs
#pragma once

#include "physics.h"

#include <QWidget>

/// @brief Виджет-полоса: ось частот, зоны X-волны, верхний гибридный резонанс, рабочая частота.
///
/// Зоны подписаны словами: цвет — не единственное отличие. Столкновения в границах не учтены:
/// они размывают края зон, но не сдвигают их.
class PlasmaBandStrip : public QWidget
{
    Q_OBJECT
public:
    /// @brief Создаёт пустую полосу (имя объекта `plasmaBandStrip`).
    /// @param[in] parent  родительский виджет.
    explicit PlasmaBandStrip(QWidget *parent = nullptr);

    /// @brief Одна зона полосы.
    struct Zone {
        double lo = 0.0;     ///< нижний край, ГГц
        double hi = 0.0;     ///< верхний край, ГГц
        bool opaque = false; ///< true — волна не проходит
    };

    /// @brief Делит полосу частот на зоны.
    /// @param[in] pb  характерные частоты плазмы.
    /// @param[in] lo  начало полосы, ГГц.
    /// @param[in] hi  конец полосы, ГГц (> lo).
    /// @return Зоны по возрастанию частоты без пропусков; пусто при `hi <= lo`.
    static QVector<Zone> zones(const tpl::PlasmaBands &pb, double lo, double hi);

    /// @brief Задаёт данные и перерисовывает полосу.
    /// @param[in] pb   характерные частоты плазмы, ГГц.
    /// @param[in] lo   начало полосы, ГГц.
    /// @param[in] hi   конец полосы, ГГц.
    /// @param[in] f    рабочая частота, ГГц; вне полосы не рисуется.
    void setData(const tpl::PlasmaBands &pb, double lo, double hi, double f);

    /// @brief Желаемый размер. @return 420x64 пикселя.
    QSize sizeHint() const override { return {420, 64}; }
    /// @brief Наименьший размер. @return 240x64 пикселя.
    QSize minimumSizeHint() const override { return {240, 64}; }

protected:
    /// @brief Рисует зоны, подписи, резонанс и рабочую частоту.
    void paintEvent(QPaintEvent *) override;

private:
    tpl::PlasmaBands m_pb; ///< частоты плазмы, ГГц
    double m_lo = 0.0;     ///< начало полосы, ГГц
    double m_hi = 0.0;     ///< конец полосы, ГГц
    double m_f = 0.0;      ///< рабочая частота, ГГц
};

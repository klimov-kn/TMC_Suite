// Карта максимумов: наибольшее |поле| каждого узла за всё время — там, где импульсы сложились, видно пятно.
/// @file maximumdocument.h
/// @brief Документы с одним кадром по всем тактам другого документа: max |поле| и поглощённая мощность.
///
/// Такты учитываются по мере поступления, поэтому прежние, уже вытесненные из памяти такты в карту входят.
#pragma once

#include "fielddocument.h"

#include <vector>

namespace fieldview {

class MaximumDocument : public FieldDocument
{
    Q_OBJECT
public:
    /// @param[in] source  документ с тактами
    /// @param[in] suffix  окончание имени, под которым предлагается сохранить картинку
    explicit MaximumDocument(std::shared_ptr<FieldDocument> source, const QString &suffix = QStringLiteral("_max"));
    ~MaximumDocument() override;

    /// Документ, по тактам которого строится карта.
    std::shared_ptr<FieldDocument> source() const { return m_source; }
    /// Сколько тактов учтено.
    int counted() const { return m_count; }

    QString fileName() const override;
    bool isMaximum() const override { return true; }
    QString emptyReason() const override;
    QString frameNote(int i) const override;
    std::vector<double> nodeHistory(size_t node) const override;
    void setSyncEnabled(bool on) override { m_source->setSyncEnabled(on); }
    void setRecordHistory(bool on) override { m_source->setRecordHistory(on); }
    void reload() override { m_source->reload(); }
    void clearHistory() override { m_source->clearHistory(); }

protected:
    bool loadFrame(int i, FieldFrame *out, QString *error) override;
    QString topologySource() const override { return m_source->path(); }
    /// Учитывает такт; у первого `m_count` = 0.
    virtual void take(const std::vector<float> &values, const FieldHeader &h);
    /// Готовит `m_most` к показу.
    virtual void finish() {}
    void show();

private:
    void follow();
    void addNext();
    void restart();
    /// Значения карты в точечных датчиках.
    QString atSensors() const;

protected:
    std::shared_ptr<FieldDocument> m_source;
    std::vector<float> m_most;      ///< наибольшее |значение| узла
    FieldHeader m_first, m_last;    ///< первый и последний учтённые такты
    int m_count = 0;
    double m_peak = 0;              ///< наибольшее значение карты
    size_t m_peakNode = 0;
private:
    QTimer m_work;
};

/// @brief Карта потерь: sigma |E|^2 / 2 по файлу амплитуды либо энергия, поглощённая за показанные такты.
///
/// Проводимость узла — из сетки потерь топологии, её пишет только ядро X. Берётся то поле, которое хранит узел, поэтому сумма
/// по карте равна мощности, потерянной в расчёте (баланс 1 - |S|^2).
class LossDocument : public MaximumDocument
{
    Q_OBJECT
public:
    explicit LossDocument(std::shared_ptr<FieldDocument> source);
    /// Можно ли построить карту: в топологии есть потери, а файл — поле или амплитуда.
    static bool possible(const FieldDocument &d);
    /// Мощность, Вт/м (по амплитуде), или энергия, Дж/м (по тактам), во всей сетке.
    double total() const { return m_total; }

    QString fileName() const override;
    QString frameNote(int i) const override;
    QString valueName() const override;

protected:
    void take(const std::vector<float> &values, const FieldHeader &h) override;
    void finish() override;

private:
    bool m_amplitude;               ///< источник — файл .AMP
    std::vector<double> m_sum;      ///< |u|^2 / 2 либо интеграл u^2 dt
    double m_total = 0;
};

} // namespace fieldview

// Карта максимумов: наибольшее |поле| каждого узла за всё время — там, где импульсы сложились, видно пятно.
/// @file maximumdocument.h
/// @brief Документ с одним кадром: max |поле| по всем тактам другого документа.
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
    explicit MaximumDocument(std::shared_ptr<FieldDocument> source);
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

private:
    void follow();
    void addNext();
    void restart();
    void show();
    /// Значения карты в точечных датчиках.
    QString atSensors() const;

    std::shared_ptr<FieldDocument> m_source;
    std::vector<float> m_most;      ///< наибольшее |значение| узла
    FieldHeader m_first, m_last;    ///< первый и последний учтённые такты
    int m_count = 0;
    double m_peak = 0;              ///< наибольшее значение карты
    size_t m_peakNode = 0;
    QTimer m_work;
};

} // namespace fieldview

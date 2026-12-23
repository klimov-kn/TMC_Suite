/// @file variantsdocument.h
/// @brief Документ, такты которого — одно и то же поле в разных вариантах серии: например, при растущей концентрации.
///
/// Если рядом с каждым `.AMP` лежит `.FAZ`, поле можно показать волной: E(t) = A·cos(ωt − φ); фаза ядра — запаздывание, вдоль пути волны она растёт.
/// Топология у каждого такта своя, поэтому вместе с полем меняются карта среды и линия отсечки.
#pragma once

#include "fielddocument.h"

#include <vector>

namespace fieldview {

/// @brief Файл серии.
struct VariantField
{
    QString path;      ///< файл поля
    QString caption;   ///< чем вариант отличается: «N = 2e+17 м⁻³»
};

class VariantsDocument : public FieldDocument
{
    Q_OBJECT
public:
    /// @param[in] files  файлы в порядке показа; с другой сеткой, чем у первого, пропускаются
    explicit VariantsDocument(const std::vector<VariantField> &files);
    ~VariantsDocument() override;

    QString fileName() const override;
    bool isVariants() const override { return true; }
    QString emptyReason() const override;
    QString frameNote(int i) const override;
    void select(int i) override;
    void reload() override;
    bool hasWave() const override { return m_hasPhase; }
    bool isWave() const override { return m_wave; }
    void setWave(bool on) override;
    void advance(double turns) override;

protected:
    bool loadFrame(int i, FieldFrame *out, QString *error) override;
    QString topologySource() const override;

private:
    void read();

    std::vector<VariantField> m_files;   ///< все файлы
    std::vector<size_t> m_shown;         ///< файл каждого такта
    int m_current = 0;

    bool m_hasPhase = false;             ///< у всех вариантов есть файл фазы
    bool m_wave = false;                 ///< показывается волна, а не амплитуда
    double m_time = 0;                   ///< время волны, периодов: 0 … 1
    int m_loaded = -1;                   ///< вариант, прочитанный в m_cos и m_sin
    FieldFrame m_amp;
    std::vector<float> m_cos, m_sin;     ///< A·cos φ и A·sin φ
};

} // namespace fieldview

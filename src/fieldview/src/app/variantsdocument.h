/// @file variantsdocument.h
/// @brief Документ, такты которого — одно и то же поле в разных вариантах серии: например, при растущей концентрации.
///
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

protected:
    bool loadFrame(int i, FieldFrame *out, QString *error) override;
    QString topologySource() const override;

private:
    void read();

    std::vector<VariantField> m_files;   ///< все файлы
    std::vector<size_t> m_shown;         ///< файл каждого такта
    int m_current = 0;
};

} // namespace fieldview

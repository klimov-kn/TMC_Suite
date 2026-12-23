/// @file variantsdocument.cpp
/// @brief Реализация variantsdocument.h.
#include "variantsdocument.h"
#include "uitext.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>

namespace fieldview {

VariantsDocument::VariantsDocument(const std::vector<VariantField> &files) : m_files(files)
{
    if (!m_files.empty()) {
        // Такого файла нет: имя нужно, чтобы предложить его при записи картинки или анимации.
        const QFileInfo f(m_files.front().path);
        m_path = f.absoluteDir().filePath(f.completeBaseName() + QStringLiteral("_series.") + f.suffix());
    }
    m_sync = m_record = false;
    read();
}

VariantsDocument::~VariantsDocument()
{
    m_path.clear();     // путь придуман: базовый класс не должен менять атрибуты случайно так названного файла
}

void VariantsDocument::read()
{
    m_frames.clear();
    m_shown.clear();
    dropCache();
    QString error;
    for (size_t k = 0; k < m_files.size(); ++k) {
        FieldFrame f;
        if (!readFieldFile(m_files[k].path, &f, &error))
            continue;
        if (!m_frames.empty()) {
            const FieldHeader &h = m_frames.front().header;
            if (f.header.nX != h.nX || f.header.nY != h.nY || f.header.delta != h.delta || f.header.xMin != h.xMin || f.header.yMin != h.yMin)
                continue;
        }
        Slot s;
        s.header = f.header;
        s.stats = f.stats;
        s.statsKnown = true;
        m_frames.push_back(s);
        m_shown.push_back(k);
    }
    setError(m_frames.empty() ? error : QString());
    m_current = std::clamp(m_current, 0, std::max(0, int(m_frames.size()) - 1));
    readTopology(true);
}

void VariantsDocument::reload()
{
    read();
    Q_EMIT framesChanged();
}

void VariantsDocument::select(int i)
{
    if (i == m_current || i < 0 || size_t(i) >= m_shown.size())
        return;
    m_current = i;
    readTopology(true);
}

QString VariantsDocument::topologySource() const
{
    return m_shown.empty() ? QString() : m_files[m_shown[size_t(m_current)]].path;
}

bool VariantsDocument::loadFrame(int i, FieldFrame *out, QString *error)
{
    return readFieldFile(m_files[m_shown[size_t(i)]].path, out, error);
}

QString VariantsDocument::fileName() const
{
    return m_files.empty() ? QString() : uiText("серия: %1 … %2", "series: %1 … %2")
                                             .arg(QFileInfo(m_files.front().path).fileName(), QFileInfo(m_files.back().path).fileName());
}

QString VariantsDocument::emptyReason() const
{
    return m_frames.empty() ? uiText("Файлы серии не прочитаны", "The files of the series cannot be read") : QString();
}

QString VariantsDocument::frameNote(int i) const
{
    return size_t(i) < m_shown.size() ? m_files[m_shown[size_t(i)]].caption : QString();
}

} // namespace fieldview

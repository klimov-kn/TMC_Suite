/// @file variantsdocument.cpp
/// @brief Реализация variantsdocument.h.
#include "variantsdocument.h"
#include "fieldtools.h"
#include "uitext.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace fieldview {

namespace {
QString phaseFile(const QString &amp)
{
    const QFileInfo f(amp);
    return f.suffix().compare(QLatin1String("AMP"), Qt::CaseInsensitive) == 0
               ? f.absoluteDir().filePath(f.completeBaseName() + QStringLiteral(".FAZ")) : QString();
}
} // namespace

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
    m_loaded = -1;
    m_hasPhase = !m_shown.empty() && std::all_of(m_shown.begin(), m_shown.end(), [this](size_t k) {
        const QString faz = phaseFile(m_files[k].path);
        return !faz.isEmpty() && QFileInfo::exists(faz);
    });
    m_wave = m_wave && m_hasPhase;
    if (m_wave)
        for (Slot &s : m_frames)
            s.stats.min = -(s.stats.max = s.stats.maxAbs);
    setError(m_frames.empty() ? error : QString());
    m_current = std::clamp(m_current, 0, std::max(0, int(m_frames.size()) - 1));
    readTopology(true);
}

void VariantsDocument::reload()
{
    read();
    Q_EMIT framesChanged();
}

void VariantsDocument::setWave(bool on)
{
    if (on == m_wave || (on && !m_hasPhase))
        return;
    m_wave = on;
    read();
    Q_EMIT framesChanged();
}

void VariantsDocument::advance(double turns)
{
    m_time += turns;
    m_time -= std::floor(m_time);
    dropCache();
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
    const QString path = m_files[m_shown[size_t(i)]].path;
    if (!m_wave)
        return readFieldFile(path, out, error);
    if (m_loaded != i) {
        FieldFrame faz;
        m_loaded = -1;
        if (!readFieldFile(path, &m_amp, error) || !readFieldFile(phaseFile(path), &faz, error))
            return false;
        if (faz.values.size() != m_amp.values.size()) {
            if (error)
                *error = uiText("Файл фазы не подходит к файлу амплитуды", "The phase file does not match the amplitude file");
            return false;
        }
        const double k = 2 * M_PI / phaseTurn(0, faz.stats.maxAbs);
        m_cos.resize(faz.values.size());
        m_sin.resize(faz.values.size());
        for (size_t n = 0; n < faz.values.size(); ++n) {
            m_cos[n] = float(m_amp.values[n] * std::cos(k * faz.values[n]));
            m_sin[n] = float(m_amp.values[n] * std::sin(k * faz.values[n]));
        }
        m_loaded = i;
    }
    *out = m_amp;
    const float c = float(std::cos(2 * M_PI * m_time)), s = float(std::sin(2 * M_PI * m_time));
    for (size_t n = 0; n < out->values.size(); ++n)
        out->values[n] = c * m_cos[n] + s * m_sin[n];
    out->stats.max = m_amp.stats.maxAbs;    // пределы шкалы — по амплитуде: иначе они прыгали бы за период
    out->stats.min = -m_amp.stats.maxAbs;
    return true;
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

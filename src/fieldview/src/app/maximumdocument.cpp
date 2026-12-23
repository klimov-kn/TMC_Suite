/// @file maximumdocument.cpp
/// @brief Реализация maximumdocument.h.
#include "maximumdocument.h"
#include "uitext.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace fieldview {

MaximumDocument::MaximumDocument(std::shared_ptr<FieldDocument> source, const QString &suffix) : m_source(std::move(source))
{
    // Такого файла нет: имя нужно, чтобы предложить его при сохранении картинки.
    QString name = m_source->path();
    if (name.endsWith(QLatin1String(".frames"), Qt::CaseInsensitive))
        name.chop(7);
    const QFileInfo f(name);
    m_path = f.absoluteDir().filePath(f.completeBaseName() + suffix + QLatin1Char('.') + f.suffix());
    m_sync = m_source->syncEnabled();
    m_record = m_source->recordHistory();
    m_work.setInterval(0);
    connect(&m_work, &QTimer::timeout, this, &MaximumDocument::addNext);
    connect(m_source.get(), &FieldDocument::framesChanged, this, &MaximumDocument::follow);
    connect(m_source.get(), &FieldDocument::errorChanged, this, [this]() { setError(m_source->error()); });
    connect(m_source.get(), &FieldDocument::syncChanged, this, [this]() {
        m_sync = m_source->syncEnabled();
        m_record = m_source->recordHistory();
        Q_EMIT syncChanged();
    });
    follow();
}

MaximumDocument::~MaximumDocument()
{
    // Путь карты придуман: файлу, который случайно так назван, базовый класс не должен менять атрибуты.
    m_path.clear();
}

QString MaximumDocument::fileName() const
{
    return uiText("максимум |%1|", "maximum of |%1|").arg(m_source->fileName());
}

QString MaximumDocument::emptyReason() const
{
    return m_frames.empty() ? uiText("Нет данных в файле %1", "No data in file %1").arg(m_source->fileName()) : QString();
}

void MaximumDocument::restart()
{
    m_most.clear();
    m_count = 0;
    m_peak = 0;
    m_peakNode = 0;
}

void MaximumDocument::follow()
{
    const int n = m_source->frameCount();
    if (n > 0 && m_count > 0) {
        // Счёт начали заново или сетка другая — карта строится с начала.
        const FieldHeader &h = m_source->header(n - 1);
        if (h.nT < m_last.nT || h.nX != m_last.nX || h.nY != m_last.nY || h.delta != m_last.delta)
            restart();
    }
    if (n > 0)
        m_work.start();
    readTopology(false);
}

void MaximumDocument::addNext()
{
    // Порциями: у длинной серии окно не замирает.
    QElapsedTimer clock;
    clock.start();
    bool changed = false;
    const int n = m_source->frameCount();
    // История хранит и прежний расчёт: номер такта в ней тогда падает. Карта — только по последнему.
    int k = std::max(0, n - 1);
    while (k > 0 && m_source->header(k - 1).nT < m_source->header(k).nT && (m_count == 0 || m_source->header(k - 1).nT > m_last.nT))
        --k;
    if (n > 0 && m_count > 0 && m_source->header(k).nT <= m_last.nT)
        k = n;
    for (; k < n; ++k) {
        const auto f = m_source->frame(k);
        const FieldHeader h = m_source->header(k);
        if (!f || f->values.size() != size_t(h.nX) * size_t(h.nY)) {
            m_last = h;         // такт не прочитан: причину показывает исходное окно
            continue;
        }
        if (m_count == 0 || m_most.size() != f->values.size()) {
            restart();
            m_most.assign(f->values.size(), 0.0f);
            m_first = h;
        }
        take(f->values, h);
        m_last = h;
        ++m_count;
        changed = true;
        if (clock.elapsed() > 30)
            break;
    }
    if (k >= n)
        m_work.stop();
    if (changed)
        show();
}

void MaximumDocument::take(const std::vector<float> &values, const FieldHeader &)
{
    for (size_t i = 0; i < m_most.size(); ++i) {
        const float v = std::fabs(values[i]);
        if (v > m_most[i] && std::isfinite(v))
            m_most[i] = v;
    }
}

void MaximumDocument::show()
{
    finish();
    const auto top = std::max_element(m_most.begin(), m_most.end());
    m_peak = double(*top);
    m_peakNode = size_t(top - m_most.begin());
    m_liveFrames = m_source->liveFramesRead();
    dropCache();
    m_frames.clear();
    Slot s;
    s.header = m_last;
    s.stats.min = double(*std::min_element(m_most.begin(), m_most.end()));
    s.stats.max = s.stats.maxAbs = m_peak;
    s.statsKnown = true;
    m_frames.push_back(s);
    readTopology(false);
    Q_EMIT framesChanged();
    Q_EMIT statsChanged();
}

bool MaximumDocument::loadFrame(int, FieldFrame *out, QString *)
{
    out->header = m_last;
    out->values = m_most;
    out->stats = m_frames[0].stats;
    return true;
}

QString MaximumDocument::frameNote(int) const
{
    if (m_count == 0 || m_last.nX < 1)
        return QString();
    const double lu = m_last.longUnitValue > 0 ? m_last.longUnitValue : 1, tu = m_last.timeUnitValue > 0 ? m_last.timeUnitValue : 1;
    const double x = m_last.xMin + double(m_peakNode % size_t(m_last.nX)) * m_last.delta, y = m_last.yMin + double(m_peakNode / size_t(m_last.nX)) * m_last.delta;
    // Без синхронного вывода ядро не ждёт чтения, и часть тактов проходит мимо: пик между ними в карту не попал.
    const int all = m_last.nT - m_first.nT + 1;
    const QString frames = m_count < all ? uiText("учтено %1 тактов из %2 (все — при синхронном выводе поля в ядре)", "%1 of %2 time steps counted (all of them with synchronized field output in the kernel)").arg(m_count).arg(all)
                                         : uiText("тактов %1", "%1 frames").arg(m_count);
    return frames + uiText(", t = %1 … %2 %3; наибольшее %4 в точке (%5; %6) %7", ", t = %1 … %2 %3; the largest %4 at (%5; %6) %7")
        .arg(m_first.time / tu, 0, 'g', 5).arg(m_last.time / tu, 0, 'g', 5).arg(m_last.timeUnit)
        .arg(m_peak, 0, 'g', 4).arg(x / lu, 0, 'g', 5).arg(y / lu, 0, 'g', 5).arg(m_last.longUnit) + atSensors();
}

QString MaximumDocument::atSensors() const
{
    // У раскрывов поле всегда сильнее, поэтому пик в точке сложения назван отдельно.
    QStringList out;
    for (const TopSensor &s : sensors()) {
        if (s.kind != TopSensor::Point || s.x.empty() || out.size() >= 6)
            continue;
        const long i = std::lround((s.x[0] - m_last.xMin) / m_last.delta), j = std::lround((s.y[0] - m_last.yMin) / m_last.delta);
        if (i >= 0 && j >= 0 && i < m_last.nX && j < m_last.nY)
            out << QStringLiteral("%1 %2").arg(s.name).arg(double(m_most[size_t(j) * size_t(m_last.nX) + size_t(i)]), 0, 'g', 4);
    }
    return out.isEmpty() ? QString() : uiText("; у датчиков: ", "; at the sensors: ") + out.join(QStringLiteral(", "));
}

std::vector<double> MaximumDocument::nodeHistory(size_t node) const
{
    return node < m_most.size() ? std::vector<double>{double(m_most[node])} : std::vector<double>();
}

LossDocument::LossDocument(std::shared_ptr<FieldDocument> source)
    : MaximumDocument(source, QStringLiteral("_loss")), m_amplitude(source->path().endsWith(QLatin1String(".AMP"), Qt::CaseInsensitive))
{
    // Потери читаются из топологии: новая топология — новая карта по тем же тактам.
    connect(this, &FieldDocument::topologyChanged, this, [this]() {
        if (m_count > 0)
            show();
    });
}

bool LossDocument::possible(const FieldDocument &d)
{
    const QString p = d.path();
    return d.hasData() && !d.isMaximum() && !d.isDifference() && !d.isVariants() && !p.endsWith(QLatin1String(".FAZ"), Qt::CaseInsensitive)
           && d.topologyMatchesGrid() && d.topology().hasGrid(kGridSigma);
}

void LossDocument::take(const std::vector<float> &values, const FieldHeader &h)
{
    if (m_count == 0)
        m_sum.assign(values.size(), 0.0);
    const double weight = m_amplitude ? 0.5 : m_count > 0 ? h.time - m_last.time : 0.0;
    for (size_t i = 0; i < m_sum.size(); ++i)
        if (std::isfinite(values[i]))
            m_sum[i] += weight * double(values[i]) * double(values[i]);
}

void LossDocument::finish()
{
    m_total = 0;
    std::fill(m_most.begin(), m_most.end(), 0.0f);
    if (!m_hasTopology || !m_topology.hasGrid(kGridSigma) || m_topology.grid(kGridSigma).size() != m_sum.size())
        return;
    // Поле узла: E = U sqrt(sqrt(2) Z0 Delta) — тогда волна с амплитудой Up несёт Up^2/2 Вт/м (TmcSensorField.h).
    const double delta = m_first.delta, g2 = 1.4142135623730951 * 376.730313 * delta;
    const std::vector<double> &sigma = m_topology.grid(kGridSigma);
    double sum = 0;
    for (size_t i = 0; i < m_sum.size(); ++i) {
        const double p = sigma[i] * g2 * m_sum[i];
        m_most[i] = float(p);
        sum += p;
    }
    m_total = sum * delta * delta;
}

QString LossDocument::fileName() const
{
    return (m_amplitude ? uiText("поглощаемая мощность: %1", "absorbed power: %1") : uiText("поглощённая энергия: %1", "absorbed energy: %1"))
        .arg(m_source->fileName());
}

QString LossDocument::valueName() const
{
    return m_amplitude ? uiText("p, Вт/м²", "p, W/m²") : uiText("w, Дж/м²", "w, J/m²");
}

QString LossDocument::frameNote(int) const
{
    if (m_count == 0 || m_last.nX < 1)
        return QString();
    const double lu = m_last.longUnitValue > 0 ? m_last.longUnitValue : 1, tu = m_last.timeUnitValue > 0 ? m_last.timeUnitValue : 1;
    const double x = m_last.xMin + double(m_peakNode % size_t(m_last.nX)) * m_last.delta, y = m_last.yMin + double(m_peakNode / size_t(m_last.nX)) * m_last.delta;
    const QString peak = uiText("; наибольшая плотность в точке (%1; %2) %3", "; the highest density at (%1; %2) %3")
                             .arg(x / lu, 0, 'g', 5).arg(y / lu, 0, 'g', 5).arg(m_last.longUnit);
    if (m_amplitude)
        return uiText("поглощено %1 Вт/м — %2 % мощности входа, если он один и его амплитуда 1", "absorbed %1 W/m — %2 % of the input power for a single input of amplitude 1")
                   .arg(m_total, 0, 'g', 4).arg(200 * m_total, 0, 'g', 3) + peak;
    const double span = m_last.time - m_first.time;
    return uiText("поглощено %1 Дж/м за t = %2 … %3 %4, в среднем %5 Вт/м (тактов %6)", "absorbed %1 J/m over t = %2 … %3 %4, on average %5 W/m (%6 frames)")
               .arg(m_total, 0, 'g', 4).arg(m_first.time / tu, 0, 'g', 5).arg(m_last.time / tu, 0, 'g', 5).arg(m_last.timeUnit)
               .arg(span > 0 ? m_total / span : 0, 0, 'g', 4).arg(m_count) + peak;
}

} // namespace fieldview

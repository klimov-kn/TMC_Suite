// Разность двух расчётов — описание в differencedocument.h.
/// @file differencedocument.cpp
/// @brief Подбор тактов с одинаковыми номерами, вычитание, сведения о расхождении.
///
/// Часть модуля FieldView (слой `app`). Описание методов — в `differencedocument.h`.
/// @see https://www.tamic.ru/docs/code/fieldview.html#difference
#include "differencedocument.h"
#include "fieldtools.h"
#include "uitext.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>

#include <algorithm>
#include <cmath>

namespace fieldview {

namespace {

/// @brief Возвращает имя файла без расширений кадра и серии.
/// @param[in] path  путь к файлу поля
/// @return Имя без папки.
QString baseName(QString path)
{
    if (path.endsWith(QLatin1String(".frames"), Qt::CaseInsensitive))
        path.chop(7);
    return QFileInfo(path).completeBaseName();
}

/// @brief Возвращает расширение файла поля; у серии — расширение её кадров.
/// @param[in] path  путь к файлу поля
/// @return Расширение без точки.
QString fieldSuffix(QString path)
{
    if (path.endsWith(QLatin1String(".frames"), Qt::CaseInsensitive))
        path.chop(7);
    return QFileInfo(path).suffix();
}

/// @brief Возвращает вид файла: итог расчёта (амплитуда, фаза) или поле в такт.
/// @param[in] path  путь к файлу поля
/// @return «AMP», «FAZ»; пусто — поле в такт.
QString resultKind(const QString &path)
{
    const QString s = fieldSuffix(path).toUpper();
    return s == QLatin1String("AMP") || s == QLatin1String("FAZ") ? s : QString();
}

} // namespace

DifferenceDocument::DifferenceDocument(std::shared_ptr<FieldDocument> a, std::shared_ptr<FieldDocument> b)
    : m_a(std::move(a)), m_b(std::move(b))
{
    // Такого файла нет: имя нужно, чтобы предложить его при сохранении картинки или серии.
    m_path = QFileInfo(m_a->path()).absoluteDir().filePath(
        baseName(m_a->path()) + QStringLiteral("_minus_") + baseName(m_b->path()) + QLatin1Char('.') + fieldSuffix(m_a->path()));
    m_measure.setInterval(0);
    connect(&m_measure, &QTimer::timeout, this, &DifferenceDocument::measureNext);
    const auto follow = [this]() {
        m_sync = m_a->syncEnabled() || m_b->syncEnabled();
        m_record = m_a->recordHistory() || m_b->recordHistory();
    };
    follow();
    for (const auto &d : {m_a, m_b}) {
        connect(d.get(), &FieldDocument::framesChanged, this, &DifferenceDocument::rebuild);
        connect(d.get(), &FieldDocument::errorChanged, this, [this]() {
            setError(!m_a->error().isEmpty() ? m_a->error() : m_b->error());
        });
        connect(d.get(), &FieldDocument::syncChanged, this, [this, follow]() {
            follow();
            Q_EMIT syncChanged();
        });
    }
    rebuild();
}

DifferenceDocument::~DifferenceDocument()
{
    // Путь разности придуман: файлу, который случайно так назван, базовый класс не должен менять атрибуты.
    m_path.clear();
}

QString DifferenceDocument::fileName() const
{
    QString a = m_a->fileName(), b = m_b->fileName();
    if (a == b) {
        a = QFileInfo(m_a->path()).absoluteDir().dirName() + QLatin1Char('/') + a;
        b = QFileInfo(m_b->path()).absoluteDir().dirName() + QLatin1Char('/') + b;
    }
    return a + QStringLiteral(" − ") + b;
}

double DifferenceDocument::knownTurn() const
{
    if (resultKind(m_a->path()) != QLatin1String("FAZ"))
        return 0;
    FieldStats a, b;
    m_a->totalStats(&a);
    m_b->totalStats(&b);
    return phaseTurn(m_units, std::max(a.maxAbs, b.maxAbs));
}

void DifferenceDocument::setPhaseUnits(int units)
{
    if (units == m_units)
        return;
    m_units = units;
    dropCache();
    for (Slot &s : m_frames)
        s.statsKnown = false;
    if (!m_frames.empty())
        m_measure.start();
}

void DifferenceDocument::rebuild()
{
    const std::vector<Pair> before = m_pairs;
    const std::vector<Slot> slotsBefore = m_frames;
    m_pairs.clear();
    m_frames.clear();
    dropCache();
    m_liveFrames = m_a->liveFramesRead() + m_b->liveFramesRead();
    const int na = m_a->frameCount(), nb = m_b->frameCount();
    if (na > 0 && nb > 0 && resultKind(m_a->path()) == resultKind(m_b->path())
        && gridMismatch(m_a->header(na - 1), m_b->header(nb - 1)).isEmpty()) {
        if (!resultKind(m_a->path()).isEmpty()) {
            m_pairs.push_back({na - 1, nb - 1});
        } else {
            QHash<int, int> byNumber;
            for (int k = 0; k < nb; ++k)
                byNumber.insert(m_b->header(k).nT, k);
            for (int k = 0; k < na; ++k) {
                const FieldHeader &h = m_a->header(k);
                const auto it = byNumber.constFind(h.nT);
                // Время записано с 6 значащими цифрами.
                if (it != byNumber.constEnd()
                    && std::fabs(h.time - m_b->header(*it).time) <= 1e-5 * std::max(std::fabs(h.time), std::fabs(m_b->header(*it).time)))
                    m_pairs.push_back({k, *it});
            }
        }
    }
    for (size_t k = 0; k < m_pairs.size(); ++k) {
        Slot s;
        s.header = m_a->header(m_pairs[k].a);
        // Размах прежних тактов известен. Последний такт могли записать заново — он измеряется снова.
        if (k + 1 < before.size() && k + 1 < m_pairs.size() && before[k].a == m_pairs[k].a && before[k].b == m_pairs[k].b
            && slotsBefore[k].header.nT == s.header.nT
            && slotsBefore[k].header.time == s.header.time) {
            s.stats = slotsBefore[k].stats;
            s.statsKnown = slotsBefore[k].statsKnown;
        }
        m_frames.push_back(s);
    }
    if (!m_pairs.empty())
        m_measure.start();
    readTopology(false);
    Q_EMIT framesChanged();
    if (m_pairs.size() > before.size())
        Q_EMIT frameArrived(frameCount() - 1);
}

QString DifferenceDocument::emptyReason() const
{
    if (!m_pairs.empty())
        return QString();
    const int na = m_a->frameCount(), nb = m_b->frameCount();
    if (na == 0 || nb == 0)
        return uiText("Нет данных в файле %1", "No data in file %1").arg((na == 0 ? m_a : m_b)->fileName());
    if (resultKind(m_a->path()) != resultKind(m_b->path()))
        return uiText("Вычитать можно только файлы одного вида: поле и поле, .AMP и .AMP, .FAZ и .FAZ",
                      "Only files of the same kind can be subtracted: field and field, .AMP and .AMP, .FAZ and .FAZ");
    const QString grids = gridMismatch(m_a->header(na - 1), m_b->header(nb - 1));
    if (!grids.isEmpty())
        return uiText("Сетки расчётов разные: %1", "The calculations have different grids: %1").arg(grids);
    return uiText("Нет общих тактов: в %1 — nT от %2 до %3, в %4 — от %5 до %6. Чтобы ядро не пропускало такты, "
                  "включите в его меню «Настройки» пункты «Поле» и «Синхронизация».",
                  "No common frames: %1 has nT from %2 to %3, %4 has nT from %5 to %6. To keep the kernel from skipping frames, "
                  "turn on “Field” and “Synchronization” in its “Config” menu.")
        .arg(m_a->fileName()).arg(m_a->header(0).nT).arg(m_a->header(na - 1).nT)
        .arg(m_b->fileName()).arg(m_b->header(0).nT).arg(m_b->header(nb - 1).nT);
}

void DifferenceDocument::measureNext()
{
    for (size_t k = 0; k < m_frames.size(); ++k) {
        if (m_frames[k].statsKnown)
            continue;
        FieldFrame f;
        QString err;
        if (loadFrame(int(k), &f, &err))
            m_frames[k].stats = f.stats;
        m_frames[k].statsKnown = true;   // и при ошибке: второй раз такт не читается
        return;
    }
    m_measure.stop();
    Q_EMIT statsChanged();
}

bool DifferenceDocument::loadFrame(int i, FieldFrame *out, QString *error)
{
    Pair &p = m_pairs[size_t(i)];
    std::vector<double> a, b;
    if (!m_a->readExact(p.a, &a) || !m_b->readExact(p.b, &b)) {
        *error = !m_a->error().isEmpty() ? m_a->error() : m_b->error();
        return false;
    }
    const std::vector<double> d = fieldDifference(a, b, knownTurn());
    out->header = m_a->header(p.a);
    out->values.assign(d.begin(), d.end());
    double sum = 0;
    qint64 count = 0;
    p.reference = 0;
    FieldStats &st = out->stats;
    for (size_t k = 0; k < d.size(); ++k) {
        if (std::isfinite(a[k]))
            p.reference = std::max(p.reference, std::fabs(a[k]));
        if (!std::isfinite(d[k])) {
            ++st.nonFinite;
            continue;
        }
        st.min = count ? std::min(st.min, d[k]) : d[k];
        st.max = count ? std::max(st.max, d[k]) : d[k];
        sum += d[k] * d[k];
        ++count;
    }
    st.maxAbs = std::max(std::fabs(st.min), std::fabs(st.max));
    p.rms = count ? std::sqrt(sum / double(count)) : 0;
    return true;
}

QString DifferenceDocument::frameNote(int i) const
{
    if (i < 0 || i >= int(m_pairs.size()) || m_pairs[size_t(i)].reference < 0)
        return QString();
    const Pair &p = m_pairs[size_t(i)];
    const double most = m_frames[size_t(i)].stats.maxAbs;
    QString text = uiText("max |A − B| = %1", "max |A − B| = %1").arg(most, 0, 'g', 4);
    if (knownTurn() == 0 && p.reference > 0)
        text += uiText(" (%1 % от max |A|)", " (%1 % of max |A|)").arg(100 * most / p.reference, 0, 'g', 3);
    return text + uiText(", СКО %1", ", RMS %1").arg(p.rms, 0, 'g', 4);
}

std::vector<double> DifferenceDocument::nodeHistory(size_t node) const
{
    const std::vector<double> a = m_a->nodeHistory(node), b = m_b->nodeHistory(node);
    std::vector<double> pa, pb;
    for (const Pair &p : m_pairs) {
        pa.push_back(a[size_t(p.a)]);
        pb.push_back(b[size_t(p.b)]);
    }
    return fieldDifference(pa, pb, knownTurn());
}

void DifferenceDocument::setSyncEnabled(bool on)
{
    m_a->setSyncEnabled(on);
    m_b->setSyncEnabled(on);
}

void DifferenceDocument::setRecordHistory(bool on)
{
    m_a->setRecordHistory(on);
    m_b->setRecordHistory(on);
}

void DifferenceDocument::reload()
{
    m_a->reload();
    m_b->reload();
}

void DifferenceDocument::clearHistory()
{
    m_a->clearHistory();
    m_b->clearHistory();
}

} // namespace fieldview

// Файлы датчиков рядом с файлами сигналов — описание в sensorfiles.h.
/// @file sensorfiles.cpp
/// @brief Реализация `sensorfiles.h`.
#include "sensorfiles.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kCheck = 256;     ///< столько последних байт сверяется перед дочитыванием
constexpr qint64 kPart = 8 << 20;   ///< порция чтения

} // namespace

bool SensorStore::update(SensorItem &item, Tail &tail)
{
    const QFileInfo info(item.path);
    const qint64 time = info.lastModified().toMSecsSinceEpoch();
    if (tail.version && info.size() == tail.read && time == tail.time)
        return false;
    QFile f(item.path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    bool same = item.data && f.size() >= tail.read;
    if (same && tail.read) {
        f.seek(tail.read - tail.last.size());
        same = f.read(tail.last.size()) == tail.last;
    }
    if (!same) {
        item.data = std::make_shared<tmcsens::Sensor>();
        tail.read = 0;
        tail.last.clear();
    }
    f.seek(tail.read);
    const qint64 before = tail.read;
    for (;;) {
        const QByteArray part = f.read(kPart);
        if (part.isEmpty())
            break;
        item.data->feed(part.constData(), size_t(part.size()));
        tail.read += part.size();
        tail.last = (tail.last + part).right(kCheck);
    }
    tail.time = time;
    const bool changed = !same || tail.read != before || !tail.version;
    tail.version += changed;
    return changed;
}

size_t SensorStore::refresh()
{
    std::vector<SensorItem> items;
    std::vector<Tail> tails;
    std::vector<std::shared_ptr<SensorRun>> runs;
    std::vector<Tail> runTails;
    bool changed = false;

    const QStringList files = m_files();
    for (const QString &file : files) {
        const QFileInfo t(file);
        std::shared_ptr<SensorRun> run;
        Tail runTail;
        for (size_t i = 0; i < m_runs.size(); ++i)
            if (m_runs[i]->signalFile == file) {
                run = m_runs[i];
                runTail = m_runTails[i];
            }
        const qint64 time = t.lastModified().toMSecsSinceEpoch();
        if (!run || runTail.read != t.size() || runTail.time != time) {
            // Новый объект: окна могут держать прежний.
            run = std::make_shared<SensorRun>();
            run->signalFile = file;
            QFile f(file);
            if (f.open(QIODevice::ReadOnly)) {
                const QByteArray text = f.readAll();
                run->ports = tmcsens::readPorts(text.constData(), size_t(text.size()));
                run->source = run->ports.source();
                if (run->source >= 0)
                    for (const double v : run->ports.port[size_t(run->source)].up)
                        run->peak = (std::max)(run->peak, std::fabs(v));
                runTail.read = text.size();
            }
            runTail.time = time;
            changed = true;
        }
        runs.push_back(run);
        runTails.push_back(runTail);

        const QString base = t.completeBaseName() + QLatin1Char('_');
        // Имена с «[» и «*» фильтр понял бы как шаблон, поэтому сравнение — своё.
        const QStringList names = t.dir().entryList({QStringLiteral("*") + QLatin1String(TMC_SENSOR_FILE_EXT)}, QDir::Files, QDir::Name);
        for (const QString &name : names) {
            if (!name.startsWith(base, Qt::CaseInsensitive))
                continue;
            SensorItem item;
            item.path = t.dir().filePath(name);
            Tail tail;
            for (size_t i = 0; i < m_items.size(); ++i)
                if (m_items[i].path == item.path) {
                    item = m_items[i];
                    tail = m_tails[i];
                }
            item.run = run;
            changed = update(item, tail) || changed;
            // «a_b.t» и датчик «c» дают то же имя, что «a.t» и датчик «b_c»: решает имя внутри файла.
            if (!item.data || !item.data->valid()
                || QString::fromStdString(item.data->name).compare(QFileInfo(name).completeBaseName().mid(base.size()), Qt::CaseInsensitive))
                continue;
            item.label = (files.size() > 1 ? t.completeBaseName() + QStringLiteral(": ") : QString()) + QString::fromStdString(item.data->name);
            items.push_back(item);
            tails.push_back(tail);
        }
    }
    changed = changed || items.size() != m_items.size();
    m_items = std::move(items);
    m_tails = std::move(tails);
    m_runs = std::move(runs);
    m_runTails = std::move(runTails);
    m_version += changed;
    return m_version + 1;
}

// Серия файлов ЭПР — описание в echoseries.h.
/// @file echoseries.cpp
/// @brief Разбор имён, поиск пустой сцены, чтение файлов в несколько потоков, ЭПР по углам и частотам.
///
/// Часть модуля «Вьювер TMC_DN». Описание методов — в `echoseries.h`.
/// @see https://www.tamic.ru/docs/code/tmc-dn.html#echo
#include "echoseries.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>

namespace {

/// Допустимое расхождение длительности записи с пустой сценой.
constexpr double kSameTime = 0.005;
/// Допустимое расхождение частоты и ширины входа: в файле шесть и больше значащих цифр.
constexpr double kSameValue = 1e-5;

/// @brief Сравнивает величины из файлов.
/// @param[in] a     первая
/// @param[in] b     вторая
/// @param[in] part  допустимая относительная разница
/// @return true — равны.
bool same(double a, double b, double part)
{
    return std::fabs(a - b) <= part * (std::max)(std::fabs(a), std::fabs(b));
}

/// @brief Проверяет, имя ли это пустой сцены.
/// @param[in] target  имя цели
/// @return true — `empty` или `…_ref`.
bool isEmptyName(const QString &target)
{
    return target.compare(QLatin1String("empty"), Qt::CaseInsensitive) == 0 || target.endsWith(QLatin1String("_ref"), Qt::CaseInsensitive);
}

} // namespace

EchoName echoName(const QString &stem)
{
    static const QRegularExpression frequency(QStringLiteral("^(.+)_f\\d+(?:p\\d+)?$"));
    static const QRegularExpression angle(QStringLiteral("^(.+)_a(m?)(\\d+(?:p\\d+)?)$"));
    static const QRegularExpression hundredths(QStringLiteral("^(.+)_(\\d{5})$"));
    EchoName out{stem, qQNaN()};
    if (const QRegularExpressionMatch m = frequency.match(out.target); m.hasMatch())
        out.target = m.captured(1);
    if (const QRegularExpressionMatch m = angle.match(out.target); m.hasMatch()) {
        out.angle = m.captured(3).replace(QLatin1Char('p'), QLatin1Char('.')).toDouble() * (m.capturedLength(2) ? -1 : 1);
        out.target = m.captured(1);
    } else if (const QRegularExpressionMatch h = hundredths.match(out.target); h.hasMatch()) {
        out.angle = h.captured(2).toInt() / 100.0;
        out.target = h.captured(1);
    }
    return out;
}

QList<EchoSeries::File> EchoSeries::list(const QString &folder)
{
    QList<File> out;
    for (const QFileInfo &f : QDir(folder).entryInfoList({QStringLiteral("*.t")}, QDir::Files, QDir::Name))
        out << File{f.absoluteFilePath(), echoName(f.completeBaseName()), f.size(), f.lastModified()};
    return out;
}

QString EchoSeries::findEmpty(const QString &folder, const QList<File> &files, const QString &target, QString *where)
{
    // Своя опора: `strip_ref` для цели `strip`, `cyl_ref` для цели `cyl_body`. Самое длинное имя подходит точнее.
    QString best;
    *where = folder;
    for (const File &f : files) {
        const QString &name = f.name.target;
        if (!name.endsWith(QLatin1String("_ref"), Qt::CaseInsensitive) || !std::isnan(f.name.angle))
            continue;
        const QString base = name.chopped(4);
        if ((target == base || target.startsWith(base + QLatin1Char('_'))) && name.size() > best.size())
            best = name;
    }
    if (!best.isEmpty())
        return best;
    for (const char *place : {".", "calib", "../calib"}) {
        const QFileInfo f(QDir(folder).filePath(QLatin1String(place) + QStringLiteral("/empty.t")));
        if (f.isFile()) {
            *where = QDir::cleanPath(f.absolutePath());
            return f.completeBaseName();
        }
    }
    return QString();
}

EchoSeries::Result EchoSeries::add(const QString &path, const QString &empty)
{
    const QFileInfo chosen(path);
    const QString folder = QDir::cleanPath(chosen.absolutePath());
    const QString target = echoName(chosen.completeBaseName()).target;
    if (!load(File{chosen.absoluteFilePath(), {}, 0, {}}, {}).valid)
        return NotEcho;

    QList<EchoTarget> found;
    if (!empty.isEmpty()) {
        const QFileInfo e(empty);
        EchoTarget t;
        t.name = target;
        t.folder = folder;
        t.emptyFolder = QDir::cleanPath(e.absolutePath());
        t.emptyName = echoName(e.completeBaseName()).target;
        found << t;
    } else {
        const QList<File> files = list(folder);
        QString where = folder;
        const QString own = isEmptyName(target) ? target : findEmpty(folder, files, target, &where);
        QSet<QString> seen;
        for (const File &f : files) {
            const QString &name = f.name.target;
            if (own.isEmpty() || isEmptyName(name) || seen.contains(name))
                continue;
            seen.insert(name);
            EchoTarget t;
            t.name = name;
            t.folder = folder;
            t.emptyName = findEmpty(folder, files, name, &t.emptyFolder);
            if (t.emptyName == own && t.emptyFolder == where)
                found << t;
        }
        if (found.isEmpty())
            return NeedsEmpty;
        // Цель выбранного файла — первой: её цвет и геометрия видны сразу.
        std::stable_partition(found.begin(), found.end(), [&target](const EchoTarget &t) { return t.name == target; });
    }
    for (const EchoTarget &t : found) {
        const auto old = std::find_if(m_targets.begin(), m_targets.end(),
                                      [&t](const EchoTarget &o) { return o.name == t.name && o.folder == t.folder; });
        if (old != m_targets.end())
            *old = t;
        else
            m_targets << t;
    }
    refresh();
    return Added;
}

bool EchoSeries::setEmpty(qsizetype index, const QString &empty)
{
    const QFileInfo e(empty);
    if (!load(File{e.absoluteFilePath(), {}, 0, {}}, {}).valid)
        return false;
    m_targets[index].emptyFolder = QDir::cleanPath(e.absolutePath());
    m_targets[index].emptyName = echoName(e.completeBaseName()).target;
    refresh();
    return true;
}

size_t EchoSeries::stamp() const
{
    QMap<QString, QSet<QString>> wanted;   // папка -> имена целей и пустых сцен
    for (const EchoTarget &t : m_targets) {
        wanted[t.folder] << t.name;
        wanted[t.emptyFolder] << t.emptyName;
    }
    size_t h = 1;
    for (auto it = wanted.cbegin(); it != wanted.cend(); ++it)
        for (const File &f : list(it.key()))
            if (it.value().contains(f.name.target))
                h = qHashMulti(h, f.path, f.size, f.time.toMSecsSinceEpoch());
    return h ? h : 1;
}

EchoSeries::Loaded EchoSeries::load(const File &file, const tmcecho::Values &grid)
{
    Loaded out;
    out.size = file.size;
    out.time = file.time;
    QFile f(file.path);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QByteArray text = f.readAll();
    const tmcecho::Signal s = tmcecho::parse(text.constData(), size_t(text.size()));
    out.valid = s.valid();
    if (!out.valid)
        return out;
    out.freq = s.freq;
    out.width = s.width;
    out.duration = s.duration();
    out.low = s.low;
    out.high = s.high;
    out.wideband = s.wideband;
    out.grid = s.wideband && !grid.empty() ? grid : tmcecho::frequencies(s);
    out.reflection = tmcecho::reflection(s, out.grid);
    return out;
}

void EchoSeries::loadAll(const QList<File> &files, const tmcecho::Values &grid)
{
    QList<File> changed;
    for (const File &f : files) {
        const auto old = m_loaded.constFind(f.path);
        const bool ready = old != m_loaded.constEnd() && old->size == f.size && old->time == f.time
                           && (grid.empty() || !old->wideband || old->grid == grid);
        if (!ready)
            changed << f;
    }
    std::vector<Loaded> done(size_t(changed.size()));
    std::atomic<size_t> turn{0};
    const auto work = [&]() {
        for (size_t i = turn++; i < done.size(); i = turn++)
            done[i] = load(changed.at(qsizetype(i)), grid);
    };
    // Половина ядер процессора: рядом может идти расчёт.
    const size_t count = std::min<size_t>(done.size(), std::clamp(int(std::thread::hardware_concurrency()) / 2, 1, 8));
    // QThread, а не std::thread: поток читает файлы средствами Qt, а чужой поток Qt при завершении даёт ошибку памяти (MinGW).
    std::vector<std::thread> pool;
    for (size_t i = 1; i < count; ++i) {
        pool.emplace_back(work);
    }
    work();
    for (std::thread &t : pool)
        t.join();
    for (size_t i = 0; i < done.size(); ++i)
        m_loaded.insert(changed.at(qsizetype(i)).path, done[i]);
}

void EchoSeries::rebuild(EchoTarget &t, const QList<File> &files, const QList<File> &empties)
{
    QList<File> own, reference;
    for (const File &f : files)
        if (f.name.target == t.name)
            own << f;
    for (const File &f : empties)
        if (f.name.target == t.emptyName)
            reference << f;
    loadAll(reference, {});
    t.emptyFile = reference.isEmpty() ? QString() : QFileInfo(reference.constFirst().path).completeBaseName();
    tmcecho::Values grid;
    for (const File &f : reference) {
        const Loaded &e = *m_loaded.constFind(f.path);
        if (e.valid && e.wideband)
            grid = e.grid;
    }
    loadAll(own, grid);

    t.unfinished = t.unusable = 0;
    t.singleTone = false;
    t.width = t.low = t.high = 0;
    constexpr double kNoAngle = -1e9;            // NaN ключом быть не может
    QMap<double, QMap<double, double>> points;   // угол -> частота, ГГц -> ЭПР, м
    QMap<double, QString> names;                 // угол -> первый файл
    QSet<double> freqs;
    for (const File &f : own) {
        const Loaded &o = *m_loaded.constFind(f.path);
        const Loaded *e = nullptr;
        for (const File &r : reference) {
            const Loaded &c = *m_loaded.constFind(r.path);
            if (o.valid && c.valid && c.wideband == o.wideband && same(c.width, o.width, kSameValue)
                && (o.wideband || same(c.freq, o.freq, kSameValue)))
                e = &c;
        }
        if (!e) {
            ++t.unusable;
            continue;
        }
        if (!same(e->duration, o.duration, kSameTime)) {
            ++t.unfinished;
            continue;
        }
        t.singleTone = t.singleTone || !o.wideband;
        t.width = o.width;
        t.low = o.low / 1e9;
        t.high = o.high / 1e9;
        const double key = std::isnan(f.name.angle) ? kNoAngle : f.name.angle;
        if (!names.contains(key))
            names.insert(key, QFileInfo(f.path).completeBaseName());
        QMap<double, double> &row = points[key];
        for (size_t i = 0; i < (std::min)(o.grid.size(), e->grid.size()); ++i) {
            const double ghz = std::round(o.grid[i] / 1e3) / 1e6;   // одна частота разных файлов — один ключ
            row[ghz] = tmcecho::echoWidth(o.grid[i], o.width, o.reflection[i], e->reflection[i]);
            freqs.insert(ghz);
        }
    }
    t.freq.assign(freqs.cbegin(), freqs.cend());
    std::sort(t.freq.begin(), t.freq.end());
    t.angle.clear();
    t.sigma.clear();
    t.files = names.values();
    for (auto it = points.cbegin(); it != points.cend(); ++it) {
        t.angle.push_back(it.key() == kNoAngle ? qQNaN() : it.key());
        std::vector<double> row;
        for (const double f : t.freq)
            row.push_back(it.value().value(f, qQNaN()));
        t.sigma.push_back(row);
    }
}

void EchoSeries::refresh()
{
    QHash<QString, QList<File>> folders;
    for (const EchoTarget &t : m_targets)
        for (const QString &folder : {t.folder, t.emptyFolder})
            if (!folders.contains(folder))
                folders.insert(folder, list(folder));
    for (EchoTarget &t : m_targets)
        rebuild(t, folders.value(t.folder), folders.value(t.emptyFolder));
}

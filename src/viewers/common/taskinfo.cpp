// Данные задания для подписей — описание в taskinfo.h.
/// @file taskinfo.cpp
/// @brief Реализация `taskinfo.h`.
#include "taskinfo.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>

#include <algorithm>
#include <cmath>

#include "curvelabel.h"
#include "plasmaprofile.h"
#include "tplreader.h"

namespace {

/// Задание крупнее не читается: это сотни явных шагов, а нужны три числа.
constexpr qint64 kMaxTask = 4 << 20;

/// @brief Прочитанное задание.
struct Task
{
    QDateTime time;
    tpl::Project project;
    bool ok = false;
};

/// @brief Возвращает задание; повторно читает файл, только если он изменился.
const Task &readTask(const QString &path)
{
    static QHash<QString, Task> cache;
    Task &t = cache[path];
    const QDateTime time = QFileInfo(path).lastModified();
    if (t.time != time) {
        const tpl::ReadResult r = tpl::readTplFile(path);
        t = Task{time, r.project, r.ok()};
    }
    return t;
}

/// @brief Относится ли файл результатов к заданию; находит вариант геометрии.
/// @param[in]  base     имя файла результатов без хвоста частоты
/// @param[in]  p        задание
/// @param[out] variant  номер варианта; -1 — вариантов нет или файл общий
bool belongs(const tpl::Project &p, const QString &base, int *variant)
{
    *variant = -1;
    for (const QString &out : {p.output.sMatrixFile, p.output.signalFile, p.output.patternFile}) {
        if (out.isEmpty() || !base.startsWith(out, Qt::CaseInsensitive))
            continue;
        const QString rest = base.mid(out.size());
        for (int i = 0; i < p.variants.size(); ++i) {
            const QString tag = QLatin1Char('_') + p.variants[i].tag;
            if (rest.compare(tag, Qt::CaseInsensitive) == 0 || rest.startsWith(tag + QLatin1Char('_'), Qt::CaseInsensitive)) {
                *variant = i;
                return true;
            }
        }
        // Хвосты _p2 (вход) и _a30 (угол) данных плазмы не меняют.
        if (rest.isEmpty() || rest.startsWith(QLatin1Char('_')))
            return true;
    }
    return false;
}

} // namespace

TaskFile taskOf(const QString &dataFile)
{
    const QFileInfo file(dataFile);
    const QString base = QString::fromStdString(tmclabel::baseName(dataFile.toStdString()));
    if (base.isEmpty())
        return {};
    for (const QString &folder : {file.absolutePath(), QFileInfo(file.absolutePath()).absolutePath()}) {
        QStringList names = QDir(folder).entryList({QStringLiteral("*.tpl")}, QDir::Files, QDir::Name);
        // Сначала — задание с самым похожим именем.
        std::stable_sort(names.begin(), names.end(), [&base](const QString &a, const QString &b) {
            const auto score = [&base](const QString &n) {
                const QString s = QFileInfo(n).completeBaseName();
                return base.startsWith(s, Qt::CaseInsensitive) ? int(s.size()) : 0;
            };
            return score(a) > score(b);
        });
        for (const QString &n : names) {
            const QString path = QDir(folder).filePath(n);
            QFile f(path);
            if (f.size() > kMaxTask || !f.open(QIODevice::ReadOnly))
                continue;
            // Дешёвая проверка до разбора: первая часть имени обязана встречаться в тексте.
            const QByteArray head = base.section(QLatin1Char('_'), 0, 0).toLower().toLocal8Bit();
            if (!f.readAll().toLower().contains(head))
                continue;
            f.close();
            const Task &t = readTask(path);
            int variant = -1;
            if (!t.ok || !belongs(t.project, base, &variant))
                continue;
            return {path, t.project, variant};
        }
    }
    return {};
}

QStringList seriesFiles(const QString &dataFile)
{
    const TaskFile task = taskOf(dataFile);
    if (task.variant < 0)
        return {};
    const QFileInfo file(dataFile);
    const tpl::OutputSettings &o = task.project.output;
    const QString tag = QLatin1Char('_') + task.project.variants[task.variant].tag;
    for (const QString &stem : {o.sMatrixFile, o.signalFile, o.patternFile}) {
        if (stem.isEmpty() || !file.fileName().startsWith(stem + tag, Qt::CaseInsensitive))
            continue;
        // Хвост после тега (вход _p2, частота _f6) у всей серии один.
        const QString tail = file.fileName().mid(stem.size() + tag.size());
        QStringList out;
        for (const tpl::Variant &v : task.project.variants)
            if (const QString other = file.dir().filePath(stem + QLatin1Char('_') + v.tag + tail); QFileInfo::exists(other))
                out << other;
        return out;
    }
    return {};
}

namespace {

/// @brief Выбирает из задания данные для подписи.
TaskInfo find(const QString &dataFile)
{
    TaskInfo info;
    const TaskFile t = taskOf(dataFile);
    if (t.path.isEmpty())
        return info;
    info.path = t.path;
    info.delta = t.project.delta;
    const auto top = [](double *to, double v) {
        if (std::isfinite(v) && !(std::fabs(v) <= std::fabs(*to)))
            *to = v;
    };
    const auto &variants = t.project.variants;
    const auto read = [&](bool own) {
        TaskInfo r;
        for (const tpl::Shape &s : t.project.shapes) {
            if (t.variant >= 0 && !variants[t.variant].isEnabled(s.id))
                continue;
            if (own && std::all_of(variants.begin(), variants.end(), [&s](const tpl::Variant &v) { return v.isEnabled(s.id); }))
                continue;
            const tpl::Plasma &pl = s.plasma;
            if (pl.hasN && pl.nFile.isEmpty())
                top(&r.n, tpl::plasmaPeak(s, pl.n, pl.nFormula));
            if (pl.collides())
                top(&r.nu, pl.nu);
            if (pl.hasB && pl.bFile.isEmpty())
                top(&r.b, tpl::plasmaPeak(s, pl.b, pl.bFormula));
            if (s.material == tpl::Material::Dielectric && !pl.any() && !s.hasEpsProfile() && !tpl::hasEpsTable(s))
                top(&r.eps, s.eps);
        }
        return r;
    };
    // Чем вариант отличается от других, важнее общей для всех среды.
    const TaskInfo own = read(true), all = read(false);
    const auto pick = [](double a, double b) { return std::isfinite(a) ? a : b; };
    info.n = pick(own.n, all.n);
    info.nu = pick(own.nu, all.nu);
    info.b = pick(own.b, all.b);
    info.eps = pick(own.eps, all.eps);
    return info;
}

} // namespace

TaskInfo taskInfo(const QString &dataFile)
{
    struct Entry
    {
        TaskInfo info;
        QElapsedTimer age;
    };
    static QHash<QString, Entry> cache;
    if (dataFile.isEmpty())
        return {};
    Entry &e = cache[dataFile];
    if (!e.age.isValid() || e.age.hasExpired(3000)) {
        e.info = find(dataFile);
        e.age.start();
    }
    return e.info;
}

std::string taskField(const std::string &dataFile, int field)
{
    const TaskInfo t = taskInfo(QString::fromLocal8Bit(dataFile.c_str()));
    if (t.path.isEmpty())
        return {};
    const auto text = [](const char *name, double v, const char *unit) {
        return std::isfinite(v) ? QStringLiteral("%1=%2 %3").arg(QLatin1String(name)).arg(v, 0, 'g', 4).arg(QLatin1String(unit)).toStdString()
                                : std::string();
    };
    switch (field) {
    case tmclabel::TASK:  return QFileInfo(t.path).fileName().toLocal8Bit().toStdString();
    case tmclabel::N:     return text("N", t.n, "m^-3");
    case tmclabel::NU:    return text("nu", t.nu, "1/s");
    case tmclabel::B:     return text("B", t.b, "T");
    case tmclabel::DELTA: return text("DELTA", t.delta, "mm");
    default:              return {};
    }
}

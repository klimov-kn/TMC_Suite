/// @file recenttasks.cpp
/// @brief Реализация списка недавних заданий.
#include "recenttasks.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace recenttasks {
namespace {

const char *kKey = "recent/files";

bool same(const QString &a, const QString &b)
{
#ifdef Q_OS_WIN
    return a.compare(b, Qt::CaseInsensitive) == 0;
#else
    return a == b;
#endif
}

QString full(const QString &path) { return QDir::cleanPath(QFileInfo(path).absoluteFilePath()); }

QStringList without(QStringList list, const QString &path)
{
    const QString f = full(path);
    list.removeIf([&f](const QString &x) { return same(x, f); });
    return list;
}

} // namespace

QStringList files() { return QSettings().value(QLatin1String(kKey)).toStringList().mid(0, kMax); }

void add(const QString &path)
{
    if (path.isEmpty())
        return;
    QStringList list = without(files(), path);
    list.prepend(full(path));
    QSettings().setValue(QLatin1String(kKey), QStringList(list.mid(0, kMax)));
}

void remove(const QString &path) { QSettings().setValue(QLatin1String(kKey), without(files(), path)); }

void clear() { QSettings().remove(QLatin1String(kKey)); }

} // namespace recenttasks

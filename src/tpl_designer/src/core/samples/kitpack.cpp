/// @file kitpack.cpp
/// @brief Чтение файлов комплектов `*.tkit` и запись комплекта в папку.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-samples
#include "kitpack.h"

#include "lang.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QtEndian>

#include <algorithm>

namespace tpl::samples {
namespace {

/// Подпись файла комплекта.
const char kMagic[] = "TMCKIT1\n";
/// Длина подписи вместе с длиной манифеста, байт.
constexpr qint64 kHead = 12;

/// @brief Берёт из пары [русский, английский] текст на действующем языке.
QString pick(const QJsonValue &v)
{
    const QJsonArray a = v.toArray();
    return a.at(english() ? 1 : 0).toString();
}

/// @brief Читает паспорт одного файла.
/// @return false — файл не читается или это не комплект.
bool readKit(const QString &path, Kit &k)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray head = f.read(kHead);
    if (head.size() != kHead || !head.startsWith(kMagic))
        return false;
    const qint64 n = qFromLittleEndian<quint32>(head.constData() + 8);
    if (n <= 4 || n > f.size() - kHead)
        return false;
    const QJsonObject o = QJsonDocument::fromJson(qUncompress(f.read(n))).object();
    if (o.isEmpty())
        return false;
    const qint64 base = kHead + n;
    const bool en = english();

    k.path = path;
    k.id = o.value(QLatin1String("id")).toString();
    k.folder = o.value(QLatin1String("folder")).toString(k.id);
    k.kernels = o.value(QLatin1String("kernel")).toString();
    k.title = pick(o.value(QLatin1String("title")));
    k.summary = pick(o.value(QLatin1String("summary")));
    k.view = pick(o.value(QLatin1String("view")));
    k.note = pick(o.value(QLatin1String("note")));
    for (const QJsonValue &v : o.value(QLatin1String("groups")).toArray()) {
        const QJsonObject g = v.toObject();
        k.groups << KitGroup{g.value(QLatin1String("dir")).toString(),
                             g.value(en ? QLatin1String("en") : QLatin1String("ru")).toString(),
                             g.value(QLatin1String("n")).toInt(), g.value(QLatin1String("sec")).toInt()};
    }
    for (const QJsonValue &v : o.value(QLatin1String("rows")).toArray()) {
        // [подпись ru, en, ролик ru, en, расчёт ru, en]
        const QJsonArray r = v.toArray();
        const int i = en ? 1 : 0;
        k.rows << KitResult{r.at(i).toString(), r.at(2 + i).toString(), r.at(4 + i).toString()};
    }
    for (const QJsonValue &v : o.value(QLatin1String("tasks")).toArray())
        k.tasks << v.toString();
    for (const QJsonValue &v : o.value(QLatin1String("blocks")).toArray()) {
        const QJsonObject b = v.toObject();
        Kit::Block q;
        q.offset = base + b.value(QLatin1String("o")).toInteger();
        q.size = b.value(QLatin1String("n")).toInteger();
        q.eps = b.value(QLatin1String("t")).toString() == QLatin1String("eps");
        if (q.offset < base || q.size <= 4 || q.offset + q.size > f.size())
            return false;
        k.blocks << q;
    }
    for (const QJsonValue &v : o.value(QLatin1String("files")).toArray()) {
        const QJsonObject b = v.toObject();
        Kit::File q;
        q.path = b.value(QLatin1String("p")).toString();
        q.block = b.value(QLatin1String("b")).toInt();
        q.offset = b.value(QLatin1String("o")).toInteger();
        q.size = b.value(QLatin1String("n")).toInteger();
        if (q.path.isEmpty() || QDir::isAbsolutePath(q.path) || q.path.contains(QLatin1String(".."))
            || q.block < 0 || q.block >= k.blocks.size())
            return false;
        k.files << q;
    }
    for (const QJsonValue &v : o.value(QLatin1String("pictures")).toArray()) {
        const QJsonObject b = v.toObject();
        const int ru = b.value(QLatin1String("b")).toInt(-1);
        const int q = en ? b.value(QLatin1String("en")).toInt(ru) : ru;
        if (q < 0 || q >= k.blocks.size())
            return false;
        k.pictureBlock << q;
    }
    k.pictures = int(k.pictureBlock.size());
    return !k.id.isEmpty() && !k.tasks.isEmpty();
}

/// @brief Восстанавливает файл `.eps`: значения лежат разностями по строкам, байты переставлены.
QByteArray restoreEps(const QByteArray &b)
{
    if (b.size() < 8)
        return {};
    const qint64 head = qFromLittleEndian<quint32>(b.constData());
    const qint64 nx = qFromLittleEndian<quint32>(b.constData() + 4);
    const qint64 n = (b.size() - 8 - head) / 4;
    if (nx <= 0 || n <= 0 || b.size() != 8 + head + 4 * n)
        return {};
    const auto *src = reinterpret_cast<const uchar *>(b.constData()) + 8 + head;
    QByteArray out(head + 8 * n, Qt::Uninitialized);
    std::copy_n(b.constData() + 8, head, out.data());
    uchar *dst = reinterpret_cast<uchar *>(out.data()) + head;
    for (qint64 i = 0; i < n; ++i) {
        quint32 v = quint32(src[i]) | quint32(src[n + i]) << 8 | quint32(src[2 * n + i]) << 16
                    | quint32(src[3 * n + i]) << 24;
        if (i >= nx)
            v += qFromLittleEndian<quint32>(dst + 8 * (i - nx));
        qToLittleEndian<quint32>(v, dst + 8 * i);
        qToLittleEndian<quint32>(quint32(i), dst + 8 * i + 4);
    }
    return out;
}

/// @brief Распаковывает кусок файла комплекта.
QByteArray readBlock(QFile &f, const Kit::Block &b)
{
    if (!f.seek(b.offset))
        return {};
    const QByteArray raw = qUncompress(f.read(b.size));
    return b.eps ? restoreEps(raw) : raw;
}

/// @brief Записывает файл, создавая папку.
/// @return Текст ошибки; пусто — записано.
QString put(const QString &path, const QByteArray &data)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return tpl::tr("Не удалось создать папку %1", "Could not create folder %1")
            .arg(QDir::toNativeSeparators(QFileInfo(path).absolutePath()));
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit())
        return QStringLiteral("%1: %2").arg(QDir::toNativeSeparators(path), f.errorString());
    return {};
}

/// @brief Читает пакетный файл, который лежит рядом с комплектами.
QString script(const Kit &k, const QString &name)
{
    QFile f(QFileInfo(k.path).dir().filePath(name));
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).remove(QLatin1Char('\r')) : QString();
}

} // namespace

QVector<Kit> loadKits(const QString &dir)
{
    const QDir d(dir);
    QStringList names = d.entryList({QStringLiteral("*.tkit")}, QDir::Files, QDir::Name);
    QFile of(d.filePath(QStringLiteral("order.txt")));
    QStringList order;
    if (of.open(QIODevice::ReadOnly))
        order = QString::fromUtf8(of.readAll()).split(QLatin1Char('\n'));
    for (QString &s : order)
        s = s.trimmed() + QStringLiteral(".tkit");
    std::stable_sort(names.begin(), names.end(), [&order](const QString &a, const QString &b) {
        const auto place = [&order](const QString &s) {
            const qsizetype i = order.indexOf(s);
            return i < 0 ? order.size() : i;
        };
        return place(a) < place(b);
    });
    QVector<Kit> out;
    for (const QString &n : std::as_const(names)) {
        Kit k;
        if (readKit(d.filePath(n), k))
            out << k;
    }
    return out;
}

QByteArray kitPicture(const Kit &k, int index)
{
    if (index < 0 || index >= k.pictureBlock.size())
        return {};
    QFile f(k.path);
    return f.open(QIODevice::ReadOnly) ? readBlock(f, k.blocks.at(k.pictureBlock.at(index))) : QByteArray();
}

QString kitTime(int s)
{
    if (s < 90)
        return tpl::tr("%1 с", "%1 s").arg(std::max(1, s));
    if (s < 90 * 60)
        return tpl::tr("%1 мин", "%1 min").arg((s + 30) / 60);
    QString h = QString::number(s / 3600.0, 'f', 1);
    if (!english())
        h.replace(QLatin1Char('.'), QLatin1Char(','));
    return tpl::tr("%1 ч", "%1 h").arg(h);
}

QString kitRunCommand(const QString &dir)
{
#if defined(Q_OS_WIN)
    if (dir.isEmpty())
        return QStringLiteral("run_all.bat");
    // Путь в кавычках PowerShell не запускает, а печатает, поэтому для путей с пробелами и
    // особыми знаками — вызов, который одинаково работает в cmd и в PowerShell.
    const QString path = QDir::toNativeSeparators(QDir(dir).filePath(QStringLiteral("run_all")));
    static const QRegularExpression plain(QStringLiteral("^[\\w:.\\\\-]+$"), QRegularExpression::UseUnicodePropertiesOption);
    return plain.match(path).hasMatch()
               ? path + QStringLiteral(".bat")
               : QStringLiteral("powershell -ExecutionPolicy Bypass -File \"%1.ps1\"").arg(path);
#else
    return dir.isEmpty() ? QStringLiteral("sh run_all.sh")
                         : QStringLiteral("sh \"%1\"").arg(QDir(dir).filePath(QStringLiteral("run_all.sh")));
#endif
}

QString kitReadme(const Kit &k)
{
    QString t = k.title + QStringLiteral("\n") + QString(k.title.size(), QLatin1Char('=')) + QStringLiteral("\n\n")
                + k.summary + QStringLiteral("\n\n");
    t += tpl::tr("Расчёт всего комплекта\n----------------------\n"
                 "Windows:       run_all.bat\n"
                 "Linux, macOS:  sh run_all.sh\n\n"
                 "Прерванный расчёт продолжается с места остановки. Только одна папка: run_all.bat имя_папки.\n"
                 "Журнал — run_log.csv: задание; код возврата (0 — успешно); секунды.\n"
                 "Остальные ключи описаны в начале файлов run_all.ps1 и run_all.sh.\n\n",
                 "Computing the whole kit\n-----------------------\n"
                 "Windows:       run_all.bat\n"
                 "Linux, macOS:  sh run_all.sh\n\n"
                 "An interrupted run continues from where it stopped. One folder only: run_all.bat folder_name.\n"
                 "Log: run_log.csv with the task, the exit code (0 means success) and seconds.\n"
                 "The other keys are described at the top of run_all.ps1 and run_all.sh.\n\n");
    t += tpl::tr("Задания\n-------\n", "Tasks\n-----\n");
    for (const KitGroup &g : k.groups) {
        t += QStringLiteral("tasks/%1: %2. ").arg(g.dir, g.text) + tpl::tr("Заданий: %1", "Tasks: %1").arg(g.count);
        if (g.seconds > 0)
            t += QStringLiteral(", ") + kitTime(g.seconds);
        t += QLatin1Char('\n');
    }
    t += tpl::tr("\nРезультаты\n----------\n", "\nResults\n-------\n");
    for (const KitResult &r : k.rows) {
        t += r.label + QStringLiteral(": ") + r.kernel;
        if (!r.video.isEmpty())
            t += tpl::tr(" (в ролике: %1)", " (in the video: %1)").arg(r.video);
        t += QLatin1Char('\n');
    }
    if (!k.note.isEmpty())
        t += QLatin1Char('\n') + k.note + QLatin1Char('\n');
    t += tpl::tr("\nГде смотреть\n------------\n", "\nWhere to look\n-------------\n") + k.view + QLatin1Char('\n');
    const bool scripts = std::any_of(k.files.cbegin(), k.files.cend(),
                                     [](const Kit::File &f) { return f.path.startsWith(QLatin1String("scripts/")); });
    if (scripts) {
        t += tpl::tr("\nФайлы scripts/*.py необязательны: это обработка из ролика (Python 3, numpy, matplotlib).\n"
                     "Порядок вызова — в начале каждого файла.\n",
                     "\nThe scripts/*.py files are optional: they are the processing used in the video (Python 3, numpy,\n"
                     "matplotlib). How to call each one is written at its top.\n");
    }
    return t;
}

QString writeKit(const Kit &k, const QString &dir, const QString &binDir, const QString &group)
{
    QFile f(k.path);
    if (!f.open(QIODevice::ReadOnly))
        return f.errorString();
    const QDir d(dir);
    const QString only = group.isEmpty() ? QString() : QStringLiteral("tasks/%1/").arg(group);
    int have = -1; // номер распакованного куска: файлы одной папки лежат в одном куске подряд
    QByteArray data;
    for (const Kit::File &q : k.files) {
        if (!only.isEmpty() && !q.path.startsWith(only))
            continue;
        if (q.block != have) {
            data = readBlock(f, k.blocks.at(q.block));
            have = q.block;
        }
        if (q.offset < 0 || q.size < 0 || q.offset + q.size > data.size())
            return tpl::tr("Файл комплекта повреждён: %1", "The kit file is damaged: %1").arg(q.path);
        const QString e = put(d.filePath(q.path), data.mid(q.offset, q.size));
        if (!e.isEmpty())
            return e;
    }
    if (!only.isEmpty())
        return {};

    const QByteArray bom("\xEF\xBB\xBF");
    QString crlf = kitReadme(k);
    crlf.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    const QString native = QDir::toNativeSeparators(binDir);
    // PowerShell 5.1 без метки порядка байтов читает файл в системной кодировке.
    QString ps = script(k, QStringLiteral("run_all.ps1"));
    ps.replace(QLatin1String("@BIN@"), QString(native).replace(QLatin1Char('\''), QLatin1String("''")));
    ps.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    QString bat = script(k, QStringLiteral("run_all.bat"));
    bat.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    QString sh = script(k, QStringLiteral("run_all.sh"));
    sh.replace(QLatin1String("@BIN@"), QString(binDir).replace(QLatin1Char('\''), QLatin1String("'\\''")));
    if (ps.isEmpty() || bat.isEmpty() || sh.isEmpty())
        return tpl::tr("В программе нет пакетных файлов комплекта.", "The kit scripts are missing from the program.");

    const QList<std::pair<QString, QByteArray>> texts = {
        {QStringLiteral("README.txt"), bom + crlf.toUtf8()},
        {QStringLiteral("tasks.txt"), (QStringLiteral("# ядро;задание;файлы .s / kernel;task;.s files\n") + k.tasks.join(QLatin1Char('\n'))
                                       + QLatin1Char('\n')).toUtf8()},
        {QStringLiteral("run_all.ps1"), bom + ps.toUtf8()},
        {QStringLiteral("run_all.bat"), bat.toUtf8()},
        {QStringLiteral("run_all.sh"), sh.toUtf8()},
    };
    for (const auto &[name, bytes] : texts) {
        const QString e = put(d.filePath(name), bytes);
        if (!e.isEmpty())
            return e;
    }
    QFile::setPermissions(d.filePath(QStringLiteral("run_all.sh")),
                          QFile::permissions(d.filePath(QStringLiteral("run_all.sh"))) | QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther);
    return {};
}

} // namespace tpl::samples

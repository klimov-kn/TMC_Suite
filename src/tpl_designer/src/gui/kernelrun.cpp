/// @file kernelrun.cpp
/// @brief Реализация запуска расчёта из TPL Designer: новое ядро, пакетный файл, ключи ядра-хозяина.
/// @see https://www.tamic.ru/docs/code/tpl-designer.html#gui-run
#include "kernelrun.h"

#include "kernellink.h"
#include "kernelnames.h"
#include "lang.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace kernelrun {

namespace {
/// Ядро, из которого запущен TPL Designer; живёт всю работу программы (окна мастера
/// пересоздаются при смене языка, а ключи командной строки — нет).
struct Caller {
    QString server;
    tpl::Kernel kernel = tpl::Kernel::H;
};
Caller &caller()
{
    static Caller c;
    return c;
}
} // namespace

void setCaller(const QString &server, tpl::Kernel kernel)
{
    caller().server = server;
    caller().kernel = kernel;
}

QStringList takeCallerOptions(const QStringList &args)
{
    const QString linkKey = QString::fromLatin1(kernellink::kLinkOption);
    const QString kernelKey = QString::fromLatin1(kernellink::kKernelOption);
    QString server;
    tpl::Kernel kernel = tpl::Kernel::H;
    QStringList rest;
    for (int i = 0; i < args.size(); ++i) {
        if (args.at(i) == linkKey && i + 1 < args.size()) {
            server = args.at(++i);
        } else if (args.at(i) == kernelKey && i + 1 < args.size()) {
            kernel = args.at(++i).compare(QLatin1String("X"), Qt::CaseInsensitive) == 0 ? tpl::Kernel::X
                                                                                         : tpl::Kernel::H;
        } else {
            rest << args.at(i);
        }
    }
    setCaller(server, kernel);
    return rest;
}

bool hasCaller()
{
    return !caller().server.isEmpty();
}

tpl::Kernel callerKernel()
{
    return caller().kernel;
}

QString callerServer()
{
    return caller().server;
}

kernellink::SendResult sendToCaller(const QString &tplPath, QString *detail)
{
#ifdef Q_OS_WIN
    AllowSetForegroundWindow(ASFW_ANY);
#endif
    return kernellink::sendTask(caller().server, tplPath, detail);
}

QString kernelExecutable(tpl::Kernel k)
{
    QDir dir(QCoreApplication::applicationDirPath());
#if defined(Q_OS_MACOS)
    // TplDesigner.app/Contents/MacOS -> папка, где лежат пакеты программ.
    dir.cd(QStringLiteral("../../.."));
#endif
    const QString path = dir.filePath(kernelProgram(k));
    return QFileInfo::exists(path) ? QFileInfo(path).absoluteFilePath() : QString();
}

bool startStepWithField(tpl::Kernel k, const QString &tplPath, int step, const QString &field, QString *error)
{
    const QString exe = kernelExecutable(k), dir = QFileInfo(tplPath).absolutePath();
#if defined(Q_OS_WIN)
    const QString viewer = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("fieldview.exe"));
#else
    const QString viewer = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("fieldview"));
#endif
    if (exe.isEmpty()) {
        *error = tpl::tr("Рядом с TPL Designer нет программы %1.", "There is no %1 next to TPL Designer.").arg(kernelProgram(k));
        return false;
    }
    if (QFileInfo::exists(viewer))
        QProcess::startDetached(viewer, {field}, dir);
    if (QProcess::startDetached(exe, {tplPath, QString::fromLatin1(kernellink::kStepOption) + QString::number(step)}, dir))
        return true;
    *error = tpl::tr("Не удалось запустить %1.", "Could not start %1.").arg(QDir::toNativeSeparators(exe));
    return false;
}

bool startKernel(tpl::Kernel k, const QString &tplPath, bool timing, QString *error)
{
    const QString exe = kernelExecutable(k);
    if (exe.isEmpty()) {
        if (error)
            *error = tpl::tr("Рядом с TPL Designer нет программы %1 (папка %2).",
                             "There is no %1 next to TPL Designer (folder %2).")
                         .arg(kernelProgram(k), QDir::toNativeSeparators(QCoreApplication::applicationDirPath()));
        return false;
    }
#if defined(Q_OS_WIN)
    const QString timeKey = QStringLiteral("/Time");
#else
    const QString timeKey = QStringLiteral("-Time");
#endif
    QStringList args{tplPath, QString::fromLatin1(kernellink::kRunOption)};
    if (timing)
        args << timeKey;
    const QString workDir = QFileInfo(tplPath).absolutePath();
    bool ok = false;
#if defined(Q_OS_MACOS)
    ok = QProcess::startDetached(QStringLiteral("open"),
                                 QStringList{QStringLiteral("-n"), QStringLiteral("-a"), exe, QStringLiteral("--args")} + args,
                                 workDir);
#else
    ok = QProcess::startDetached(exe, args, workDir);
#endif
    if (!ok && error)
        *error = tpl::tr("Не удалось запустить %1.", "Could not start %1.").arg(QDir::toNativeSeparators(exe));
    return ok;
}

bool startBatch(tpl::Kernel k, const QString &dir, const QString &script, QString *error)
{
    const QString exe = kernelExecutable(k);
    QProcess p;
    p.setWorkingDirectory(dir);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!exe.isEmpty())
        env.insert(QStringLiteral("KERNEL"), QDir::toNativeSeparators(exe));
    p.setProcessEnvironment(env);
#if defined(Q_OS_WIN)
    // /k — окно консоли остаётся после «Готово.», чтобы было видно, чем кончилось.
    p.setProgram(QStringLiteral("cmd.exe"));
    p.setArguments({QStringLiteral("/k"), script});
#else
    p.setProgram(QStringLiteral("sh"));
    p.setArguments({script});
#endif
    const bool ok = p.startDetached();
    if (!ok && error)
        *error = tpl::tr("Не удалось запустить %1.", "Could not start %1.").arg(script);
    return ok;
}

} // namespace kernelrun

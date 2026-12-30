/// @file taskreport.cpp
/// @brief Проверка задания: ошибки ядра -> места в исходных файлах -> консоль и окно.
#ifdef TMC_QTLITE
#include "stdafx.h"
#endif
#include "taskreport.h"

#include "resource.h"
#include "Pl_iofor.h"

#include <TmcTaskCheck.h>

#include <QFileInfo>
#include <QMutex>

#include <algorithm>

namespace {

/// Больше строк в консоль не пишется.
const int kConsoleLines = 50;

QMutex g_lock;
QVector<errorhelp::Found> g_errors;

} // namespace

int TmcReportTaskErrors(const char *pszFile, int nFirstStep, bool bConsole)
{
    std::vector<TmcTaskError> raw;
    TmcCheckTask(pszFile, nFirstStep, raw);
    QVector<errorhelp::Message> messages;
    for (const TmcTaskError &e : raw) {
        errorhelp::Message m;
        m.kind = errorhelp::Kind::Error;
        m.step = e.nStep;
        m.text = QString::fromLocal8Bit((LPCSTR)e.csText).simplified();
        m.row = e.nRow;
        m.rowEnd = e.nRowEnd;
        m.rowText = QString::fromLocal8Bit((LPCSTR)e.csRow);
        m.prepr = e.bPrepr;
        messages << m;
    }
    const QVector<errorhelp::Found> found = errorhelp::locateAll(QString::fromLocal8Bit(pszFile), messages);
    {
        QMutexLocker lock(&g_lock);
        g_errors = found;
    }
    if (found.isEmpty())
        return 0;

    if (bConsole && found.size() > 1)
        ConsolePrint("ERROR in .tpl: %d errors", int(found.size()));
    for (int i = 0; bConsole && i < qMin(int(found.size()), kConsoleLines); ++i) {
        const errorhelp::Found &f = found[i];
        QStringList where;
        if (f.message.step > 0)
            where << QStringLiteral("step %1").arg(f.message.step);
        if (f.place.found())
            where << QStringLiteral("%1 line %2").arg(QFileInfo(f.place.file).fileName()).arg(f.place.line);
        const QString text = (where.isEmpty() ? QString() : QStringLiteral(" (") + where.join(QStringLiteral(", ")) + QLatin1Char(')'))
            + QStringLiteral(": ") + f.message.text;
        ConsolePrint("ERROR in .tpl%s", text.toLocal8Bit().constData());
    }
    if (bConsole && found.size() > kConsoleLines)
        ConsolePrint("ERROR in .tpl: ... and %d more", int(found.size()) - kConsoleLines);
    PutTrace((char *)QByteArray(kTaskErrorsMark + QByteArray::number(found.size())).constData());
    return int(found.size());
}

bool TmcTaskStepHasError(int nStep)
{
    QMutexLocker lock(&g_lock);
    return std::any_of(g_errors.cbegin(), g_errors.cend(), [nStep](const errorhelp::Found &f) { return f.message.step == nStep; });
}

QVector<errorhelp::Found> TmcTaskErrors()
{
    QMutexLocker lock(&g_lock);
    return g_errors;
}

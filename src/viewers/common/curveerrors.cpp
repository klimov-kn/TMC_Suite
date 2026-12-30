/// @file curveerrors.cpp
/// @brief Окно «Почему нет кривой» (MFC); тексты — общие с Qt6-версией (curveerror).
#include "stdafx.h"
#include "curveerrors.h"

#include "i18n/tmci18n.h"

void TmcShowCurveFaults(CWnd *pParent, const QList<CurveFault> &faults, int curve)
{
    using tmci18n::tr;
    const QString nl("\r\n");
    QString text;
    const auto add = [&](const tmcerr::Fault &f) {
        const tmcerr::Report r = tmcerr::explain(f);
        if (!text.isEmpty())
            text += nl + nl;
        text += r.title + nl + nl + r.meaning;
        if (!r.fix.isEmpty())
            text += nl + nl + tr("Как исправить: ", "How to fix it: ") + r.fix;
        if (!r.path.isEmpty())
            text += nl + nl + tr("Файл: ", "File: ") + r.path;
        if (!r.note.isEmpty())
            text += nl + r.note;
    };
    for (const CurveFault &f : faults)      // сначала та, на которой щёлкнули
        if (f.fault.curve == curve)
            add(f.fault);
    for (const CurveFault &f : faults)
        if (f.fault.curve != curve)
            add(f.fault);
    ::MessageBoxW(pParent->GetSafeHwnd(), text.w(), tr("Почему нет кривой", "Why the curve is missing").w(), MB_OK | MB_ICONINFORMATION);
}

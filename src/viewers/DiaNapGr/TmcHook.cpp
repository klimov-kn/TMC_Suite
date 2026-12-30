/// @file TmcHook.cpp
/// @brief Меню «Графики», маркеры и пояснение ошибок кривых этой программы (общая часть — viewhook.h).
#include "stdafx.h"
#include "TMCGROUT.h"
#include <tmcgrviw.h>

#include "..\\DiaNapr\\c2DArray.h"
#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "TmcCharts.h"
#include "TmcFileCharts.h"

#include "viewhook.h"

using tmci18n::tr;

namespace {
enum { ALL = ID_TMC_OWN, ECHO, FAR_SENSOR };

std::vector<TmcMenuItem> TmcOwnItems()
{
    return { { 0, "" }, { ALL, tr("Открыть все частоты...", "Open all frequencies...") }, { ECHO, tr("ЭПР по файлам .t...", "RCS from .t files...") }, { FAR_SENSOR, tr("Датчик на большом расстоянии...", "Far sensor...") } };
}
void TmcOwnCommand(CTMCGROUTView *, UINT id)
{
    if (id == ALL)
        TmcOpenAllFrequencies();
    else if (id == ECHO)
        TmcOpenEcho();
    else if (id == FAR_SENSOR)
        TmcOpenFar();
}
void TmcOwnUpdate(CTMCGROUTView *, CCmdUI *) {}
QString TmcOwnWanted(CTMCGROUTView *, int) { return QString(); }
} // namespace

#include "viewhook_impl.h"

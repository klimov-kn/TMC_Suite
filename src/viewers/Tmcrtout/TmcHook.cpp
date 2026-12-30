/// @file TmcHook.cpp
/// @brief Меню «Графики», маркеры и пояснение ошибок кривых этой программы (общая часть — viewhook.h).
#include "stdafx.h"
#include "TMCGROUT.h"
#include <tmcgrviw.h>

#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "TmcCharts.h"

#include "viewhook.h"

using tmci18n::tr;

extern int g_nTmcPhaseUnwrap;

namespace {
std::vector<TmcMenuItem> TmcOwnItems()
{
    g_nTmcPhaseUnwrap = AfxGetApp()->GetProfileInt("Settings", "PhaseUnwrap", g_nTmcPhaseUnwrap) ? 1 : 0;
    return { { 0, "" }, { ID_TMC_OWN, tr("Непрерывная фаза сигнала", "Continuous signal phase") } };
}
void TmcOwnCommand(CTMCGROUTView *v, UINT id)
{
    if (id != ID_TMC_OWN)
        return;
    g_nTmcPhaseUnwrap = !g_nTmcPhaseUnwrap;
    AfxGetApp()->WriteProfileInt("Settings", "PhaseUnwrap", g_nTmcPhaseUnwrap);
    TmcMarkerAccess::Redraw(v);
}
void TmcOwnUpdate(CTMCGROUTView *, CCmdUI *ui)
{
    if (ui->m_nID == ID_TMC_OWN)
        ui->SetCheck(g_nTmcPhaseUnwrap);
}
QString TmcOwnWanted(CTMCGROUTView *, int) { return QString(); }
} // namespace

#include "viewhook_impl.h"

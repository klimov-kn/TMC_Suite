/// @file TmcHook.cpp
/// @brief Меню «Графики», маркеры и пояснение ошибок кривых этой программы (общая часть — viewhook.h).
#include "stdafx.h"
#include "TMCGROUT.h"
#include <tmcgrviw.h>

#include "TMCGROUTDoc.h"
#include "TMCGROUTView.h"
#include "TmcCharts.h"
#include "TmcPhaseView.h"

#include "viewhook.h"

using tmci18n::tr;

extern int g_nTmcPhaseUnwrap;

namespace {
enum { UNWRAP = ID_TMC_OWN + 10 };

std::vector<TmcMenuItem> TmcOwnItems()
{
    g_nTmcPhaseView = qMax(0, qMin(int(TMC_PHASE_DEVIATION), int(AfxGetApp()->GetProfileInt("Settings", "PhaseView", TMC_PHASE_LEGACY))));
    g_nTmcPhaseUnwrap = AfxGetApp()->GetProfileInt("Settings", "PhaseUnwrap", g_nTmcPhaseUnwrap) ? 1 : 0;
    return { { 0, "" }, { ID_TMC_OWN + TMC_PHASE_LEGACY, tr("Фаза: как раньше", "Phase: as before") }, { ID_TMC_OWN + TMC_PHASE_WRAPPED, tr("Фаза: ±180°", "Phase: ±180°") },
             { ID_TMC_OWN + TMC_PHASE_CONTINUOUS, tr("Фаза: непрерывная", "Phase: continuous") }, { ID_TMC_OWN + TMC_PHASE_DELAY, tr("Фаза: групповая задержка, нс", "Phase: group delay, ns") },
             { ID_TMC_OWN + TMC_PHASE_DEVIATION, tr("Фаза: отклонение от линейной", "Phase: deviation from linear") }, { UNWRAP, tr("Обычный разворот фазы выражений (порог 180°)", "Standard unwrapping of expression phase (threshold 180°)") } };
}
void TmcOwnCommand(CTMCGROUTView *v, UINT id)
{
    if (id == UNWRAP) {
        g_nTmcPhaseUnwrap = !g_nTmcPhaseUnwrap;
        AfxGetApp()->WriteProfileInt("Settings", "PhaseUnwrap", g_nTmcPhaseUnwrap);
        v->TmcPhaseViewChanged(FALSE);
    } else if (id >= ID_TMC_OWN && id <= ID_TMC_OWN + TMC_PHASE_DEVIATION) {
        g_nTmcPhaseView = int(id - ID_TMC_OWN);
        AfxGetApp()->WriteProfileInt("Settings", "PhaseView", g_nTmcPhaseView);
        v->TmcPhaseViewChanged(g_nTmcPhaseView != TMC_PHASE_LEGACY);
    }
}
void TmcOwnUpdate(CTMCGROUTView *, CCmdUI *ui)
{
    if (ui->m_nID == UNWRAP) {
        ui->SetCheck(g_nTmcPhaseUnwrap);
        ui->Enable(g_nTmcPhaseView == TMC_PHASE_LEGACY);
    } else if (ui->m_nID >= ID_TMC_OWN) {
        ui->SetRadio(int(ui->m_nID - ID_TMC_OWN) == g_nTmcPhaseView);
    }
}
QString TmcOwnWanted(CTMCGROUTView *v, int i)
{
    const TMC_GR_DOC1 &g = v->GetDocument()->grdoc.psGraph[i];
    return QString("S%1%2").arg(QString::number(g.nInp1), QString::number(g.nInp2)) + (g.nMod1 > 1 || g.nMod2 > 1 ? tr(", моды %1 и %2", ", modes %1 and %2").arg(QString::number(g.nMod1), QString::number(g.nMod2)) : QString());
}
} // namespace

#include "viewhook_impl.h"

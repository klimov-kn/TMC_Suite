/// @file viewhook_impl.h
/// @brief Тела функций вида, одинаковые у трёх вьюверов; подключается один раз из TmcHook.cpp программы.
///
/// Программа определяет до подключения: `TmcOwnItems()` — свои пункты меню (id от ID_TMC_OWN),
/// `TmcOwnCommand(v, id)` и `TmcOwnUpdate(v, ui)` — их выполнение и отметки.
#pragma once

#include "viewhook.h"

template <> QString TmcWanted<CTMCGROUTView>(CTMCGROUTView *v, int curve) { return TmcOwnWanted(v, curve); }

void TmcHookMenu(CMultiDocTemplate *pTemplate)
{
    TmcLoadGraphSettings();
    std::vector<TmcMenuItem> items;
    for (const tmcchart::Kind &k : TmcCharts(nullptr))
        items.push_back({ UINT(ID_TMC_CHART + k.id), k.title + QString("...") });
    for (const TmcMenuItem &i : TmcOwnItems())
        items.push_back(i);
    TmcAddChartMenu(pTemplate->m_hMenuShared, items);
}

void CTMCGROUTView::TmcHookInit()
{
    TmcViewHook<CTMCGROUTView>::Install(this);
}

void CTMCGROUTView::OnTmcChart(UINT nID)
{
    for (const tmcchart::Kind &k : TmcCharts(this))
        if (k.id == int(nID - ID_TMC_CHART))
            tmcchart::show(AfxGetMainWnd(), m_hWnd, k, QString::fromLocal8Bit(GetDocument()->GetTitle()), [this] { return TmcChartStamp(this); });
}

void CTMCGROUTView::OnUpdateTmcChart(CCmdUI *pCmdUI) { pCmdUI->Enable(TRUE); }

void CTMCGROUTView::OnTmcSet(UINT nID)
{
    if (!TmcSetCommand(this, nID))
        TmcOwnCommand(this, nID);
}

void CTMCGROUTView::OnUpdateTmcSet(CCmdUI *pCmdUI)
{
    TmcUpdateSet(this, pCmdUI);
    TmcOwnUpdate(this, pCmdUI);
}

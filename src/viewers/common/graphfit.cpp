/// @file graphfit.cpp
/// @brief Расчёт области графика под окно.
///
/// Часть модуля «Общие средства вьюверов». Описание методов — в `graphfit.h`.
/// @see https://www.tamic.ru/docs/code/viewers-common.html#fit
#include "graphfit.h"

#include <algorithm>
#include <cstdlib>

int g_nTmcAutoFit = 1;

namespace {

constexpr int kEdge = 200;        ///< Просвет между подписями и краем окна, 0.01 мм.
constexpr int kReadout = 4700;    ///< Место под координаты указателя правее графика, 0.01 мм.
constexpr int kBelow = 900;       ///< Место под числа оси X, 0.01 мм.

} // namespace

void TmcGraphFit::Begin()
{
    m_nLegend = m_nBottom = m_nAxis = 0;
}

void TmcGraphFit::Legend(int nRight, int nLow)
{
    m_nLegend = std::max(m_nLegend, nRight);
    m_nBottom = std::max(m_nBottom, nLow);
}

void TmcGraphFit::Axis(int nRight)
{
    m_nAxis = std::max(m_nAxis, nRight);
}

bool TmcGraphFit::End(bool paper)
{
    if (paper) {
        m_nPaperLegend = m_nLegend;
        m_nPaperAxis = m_nAxis;
        return false;
    }
    // Порог: ширина текста при разном разрешении округляется по-разному.
    const bool changed = std::abs(m_nLegend - nLegend) > 50 || std::abs(m_nBottom - nBottom) > 50 || std::abs(m_nAxis - nAxis) > 50;
    if (changed) {
        nLegend = m_nLegend;
        nBottom = m_nBottom;
        nAxis = m_nAxis;
    }
    return changed;
}

bool TmcGraphFit::Apply(int nWidth, int nHeight, int *pnXmax, int *pnYmax, bool paper) const
{
    if (nWidth <= 0 || nHeight <= 0)
        return false;
    const bool own = paper && m_nPaperLegend >= 0;
    const int legend = own ? m_nPaperLegend : nLegend, axis = own ? m_nPaperAxis : nAxis;
    int nX = std::min({int(0.85 * nWidth), int((nWidth - kEdge - legend) / 1.15), nWidth - kEdge - std::max(axis, kReadout)});
    // Подписи шире окна: график остаётся читаемым, до конца подписей — полоса прокрутки.
    nX = std::max({nX, int(0.35 * nWidth), 1000});
    const int nY = std::max(std::min(int(0.9 * nHeight), nHeight - kBelow), 1000);
    const bool changed = nX != *pnXmax || nY != *pnYmax;
    *pnXmax = nX;
    *pnYmax = nY;
    return changed;
}

int TmcGraphFit::Width(int nXmax) const
{
    return std::max(int(1.15 * nXmax) + nLegend, nXmax + nAxis);
}

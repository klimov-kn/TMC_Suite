// Непрерывная фаза сигнала TMCROS — описание в TmcSignalPhase.h.
/// @file TmcSignalPhase.cpp
/// @brief Разворот фазы на построенном графике и фаза кривой для окна разности.
///
/// Часть модуля «Вьювер TMCROS». Сами операции с фазой — в `viewers/common/phasetools.h`.
/// @see https://www.tamic.ru/docs/code/tmcros.html#phase-unwrap
#include "StdAfx.h"
#include "TmcSignalPhase.h"
#include "phasetools.h"

#include <cfloat>
#include <cmath>

/// Флажок «Разворот фазы» меню Config: 1 — включён (определён в `TMCGrExpression.cpp`).
extern int g_nTmcPhaseUnwrap;

bool TmcSignalUnwrapActive( int nYType )
{
    return g_nTmcPhaseUnwrap == 1 && ( nYType == TMC_GROTS_TYPE_PHAS_R || nYType == TMC_GROTS_TYPE_PHAS_G );
}

void TmcSignalUnwrap( const TMC_GR_DOC &doc, TMC_GR_WINDOW &win, double *pdMin, double *pdMax )
{
    const double period = win.nYType == TMC_GROTS_TYPE_PHAS_R ? 2 * 3.14159265358979323846 : 360.0;
    *pdMin = FLT_MAX;
    *pdMax = -FLT_MAX;
    for( int i = 0; i < win.nGraph; i++ )
    {
        const int n = win.psGraph[i].nPoint;
        if( !doc.psGraph[i].OutFlag || n <= 0 ) continue;
        TMC_POINT *pt = win.psGraph[i].pPoint;
        int first = 0;
        while( first < n && pt[first].y == 0.0 ) first++;
        if( first < n )
        {
            tmcphase::Values p;
            for( int j = first; j < n; j++ ) p.push_back( pt[j].y );
            const double last = p.back();
            tmcphase::unwrap( p, period );
            // Сдвиг — целое число оборотов; округление убирает накопленную погрешность сложений.
            const double shift = std::isfinite( last ) ? period * std::round( ( last - p.back() ) / period ) : 0.0;
            for( int j = first; j < n; j++ ) pt[j].y = p[size_t( j - first )] + shift;
        }
        for( int j = 0; j < n; j++ )
        {
            if( !win.sGrWin.nAFlagX && ( pt[j].x < win.sGrWin.Xmin || pt[j].x > win.sGrWin.Xmax ) ) continue;
            if( !std::isfinite( pt[j].y ) ) continue;
            if( pt[j].y < *pdMin ) *pdMin = pt[j].y;
            if( pt[j].y > *pdMax ) *pdMax = pt[j].y;
        }
    }
}

std::vector<double> TmcSignalPhaseCurve( const TMC_GR_DOC1 &g )
{
    tmcphase::Values t, u;
    if( g.pSmatr != NULL && g.pFreq != NULL )
    {
        for( int j = 0; j < g.nPoint; j++ )
        {
            t.push_back( g.pFreq[j] );
            u.push_back( double( g.pSmatr[j].x ) );
        }
    }
    tmcphase::Values p = tmcphase::signalPhase( t, u, g.dFreq );
    for( double &v : p ) v = -v;
    return p;
}

// Вид фазы на графике TMCGROUT — описание в TmcPhaseView.h.
/// @file TmcPhaseView.cpp
/// @brief Вид фазы: расчёт ординат по данным документа, подписи оси, замечания.
///
/// Часть модуля «Вьювер TMCGROUT». Сами операции с фазой — в `viewers/common/phasetools.h`.
/// @see https://www.tamic.ru/docs/code/tmcgrout.html#phase-view
#include "StdAfx.h"
#include "TmcPhaseView.h"
#include "TMCGrExpression.h"
#include "phasetools.h"

#include <cfloat>
#include <cmath>
#include <limits>

int g_nTmcPhaseView = TMC_PHASE_LEGACY;

namespace {

/// На последнем построенном графике шаг по частоте слишком велик для разворота.
bool g_bCoarseStep = false;

/// @brief Сообщает, что ось Y показывает фазу.
/// @param[in] nYType  величина оси Y
/// @return true — градусы или радианы.
bool isPhase( int nYType )
{
    return nYType == TMC_GR_TYPE_SFD || nYType == TMC_GR_TYPE_SFR;
}

/// @brief Заменяет точки без значения значением соседней точки, чтобы линия не уходила за край.
/// @param[in,out] v  ординаты; если значений нет совсем, становятся нулями
void fillGaps( tmcphase::Values &v )
{
    double last = std::numeric_limits<double>::quiet_NaN();
    for( const double x : v )
        if( std::isfinite( x ) ) { last = x; break; }
    if( !std::isfinite( last ) ) last = 0.0;
    for( double &x : v )
    {
        if( std::isfinite( x ) ) last = x;
        else x = last;
    }
}

} // namespace

std::vector<double> TmcPhaseCurve( const TMC_GR_DOC1 &g, int nPoint, bool radians, bool user )
{
    tmcphase::Values p( size_t( nPoint ), std::numeric_limits<double>::quiet_NaN() );
    const double period = radians ? 2 * 3.14159265358979323846 : 360.0;
    if( g.pcExpr != NULL )
    {
        // Значение выражения уже сложено из непрерывных фаз файлов; разворачивать его ещё раз
        // нельзя: у выражения вида 3*phi законный шаг бывает больше пол-оборота.
        const int saved = g_nTmcPhaseUnwrap;
        g_nTmcPhaseUnwrap = 1;
        for( int j = 0; j < nPoint; j++ )
        {
            if( radians ) p[size_t( j )] = user ? g.pcExpr->GetExpressionValueSFR_User( j ) : g.pcExpr->GetExpressionValueSFR( j );
            else          p[size_t( j )] = user ? g.pcExpr->GetExpressionValueSFD_User( j ) : g.pcExpr->GetExpressionValueSFD( j );
        }
        g_nTmcPhaseUnwrap = saved;
        return p;
    }
    if( g.pSmatr == NULL ) return p;
    for( int j = 0; j < nPoint; j++ )
    {
        const double x = double( g.pSmatr[j].x ), y = double( g.pSmatr[j].y );
        if( tmcphase::calculated( x, y ) )
            p[size_t( j )] = std::atan2( y, x ) * period / ( 2 * 3.14159265358979323846 );
    }
    tmcphase::unwrap( p, period );
    return p;
}

bool TmcPhaseViewActive( int nYType, int nXType )
{
    if( !isPhase( nYType ) || g_nTmcPhaseView <= TMC_PHASE_LEGACY || g_nTmcPhaseView > TMC_PHASE_DEVIATION )
        return false;
    return nXType != TMC_GR_TYPE_F_USER || g_nTmcPhaseView == TMC_PHASE_WRAPPED;
}

const char *TmcPhaseViewName( const char *pszLegacy, int nYType, int nXType )
{
    if( !TmcPhaseViewActive( nYType, nXType ) ) return pszLegacy;
    const bool radians = nYType == TMC_GR_TYPE_SFR;
    switch( g_nTmcPhaseView )
    {
    case TMC_PHASE_WRAPPED:    return radians ? "Phase S (+/-pi) - rad" : "Phase S (+/-180) - grad";
    case TMC_PHASE_CONTINUOUS: return radians ? "Phase S (continuous) - rad" : "Phase S (continuous) - grad";
    case TMC_PHASE_DELAY:      return "Group delay - ns";
    default:                   return radians ? "Phase S minus linear - rad" : "Phase S minus linear - grad";
    }
}

const char *TmcPhaseViewNote( int nYType, int nXType )
{
    if( !isPhase( nYType ) || g_nTmcPhaseView == TMC_PHASE_LEGACY ) return "";
    if( !TmcPhaseViewActive( nYType, nXType ) ) return "user X unit: phase is not unwrapped";
    return g_nTmcPhaseView != TMC_PHASE_WRAPPED && g_bCoarseStep ? "frequency step is too coarse for unwrapping" : "";
}

void TmcPhaseViewApply( const TMC_GR_DOC &doc, TMC_GR_WINDOW &win, double *pdMin, double *pdMax )
{
    const bool radians = win.nYType == TMC_GR_TYPE_SFR;
    const double period = radians ? 2 * 3.14159265358979323846 : 360.0;
    const auto visible = [&win]( double x ) {
        return win.sGrWin.nAFlagX || ( x >= win.sGrWin.Xmin && x <= win.sGrWin.Xmax );
    };
    *pdMin = FLT_MAX;
    *pdMax = -FLT_MAX;
    g_bCoarseStep = false;
    for( int i = 0; i < win.nGraph; i++ )
    {
        const TMC_GR_DOC1 &g = doc.psGraph[i];
        const int n = win.psGraph[i].nPoint;
        if( !g.OutFlag || n <= 0 || g.pFreq == NULL ) continue;
        TMC_POINT *pt = win.psGraph[i].pPoint;
        const tmcphase::Values f( g.pFreq, g.pFreq + n );
        tmcphase::Values p = TmcPhaseCurve( g, n, radians, win.nXType == TMC_GR_TYPE_F_USER );
        g_bCoarseStep = g_bCoarseStep || tmcphase::stepTooCoarse( p, period );
        switch( g_nTmcPhaseView )
        {
        case TMC_PHASE_WRAPPED:
            for( double &v : p ) v = tmcphase::wrapSigned( v, period );
            break;
        case TMC_PHASE_DELAY:
            p = tmcphase::groupDelay( f, p, period );
            for( double &v : p ) v *= 1e9;
            break;
        case TMC_PHASE_DEVIATION:
            // Прямая — по видимому участку оси X: так оценивают линейность в рабочей полосе.
            for( int j = 0; j < n; j++ )
                if( !visible( pt[j].x ) ) p[size_t( j )] = std::numeric_limits<double>::quiet_NaN();
            p = tmcphase::deviationFromLine( f, p );
            break;
        default:
            break;
        }
        fillGaps( p );
        for( int j = 0; j < n; j++ )
        {
            pt[j].y = p[size_t( j )];
            if( visible( pt[j].x ) )
            {
                if( pt[j].y < *pdMin ) *pdMin = pt[j].y;
                if( pt[j].y > *pdMax ) *pdMax = pt[j].y;
            }
        }
    }
}

/// @file TmcSensor.cpp
/// @brief Датчики поля: разбор строк `SENSOR...` и запись файлов `.sns` (см. TmcSensor.h).
#include "stdafx.h"
#include <math.h>
#include <float.h>
#include <time.h>
#include <string>
#include <algorithm>
#ifndef _WIN32
#include <glob.h>
#endif
#include <Typerth.h>
#include <TmcIdx.h>
#include <TmcRTH_Indan.h>
#include <TmcSensor.h>
#include <EXPR.H>

namespace {

// Делит строку на поля по ';' вне скобок; остаток без ';' — ошибка.
bool Split( const char *p, std::vector<std::string> &v )
{
	int n = 0;
	std::string s;
	for( ; *p; p++ )
	{
		if( strchr( "([{", *p ) ) n++;
		if( strchr( ")]}", *p ) ) n--;
		if( ( *p == ';' )&&( n == 0 ) ) { v.push_back( s ); s.clear(); continue; }
		if( ( *p != ' ' )&&( *p != '\t' )&&( *p != '\n' )&&( *p != '\r' ) ) s += *p;
	}
	return s.empty();
}

bool SameName( const char *a, const char *b )	// без учёта регистра: имена файлов в Windows
{
	for( ; ( *a )&&( tolower( (unsigned char)*a ) == tolower( (unsigned char)*b ) ); a++, b++ ) ;
	return tolower( (unsigned char)*a ) == tolower( (unsigned char)*b );
}

void SetErr( CTmcLibError &cErr, const CString &cs ) { CString c( cs ); cErr.PutErrorMessage( c ); }

}

// Имя файла и строка !NAME в нём совпадают: файл датчика именно этого задания (а не задания с похожим именем).
static BOOL IsSensorOf( const std::string &sFile, const std::string &sName )
{
	char sz[512];
	FILE *fp = fopen( sFile.c_str(), "r" );
	if( fp == NULL ) return FALSE;
	BOOL b = ( fgets( sz, sizeof(sz), fp ) != NULL )&&( strncmp( sz, TMC_SENSOR_FILE_ID, strlen(TMC_SENSOR_FILE_ID) ) == 0 )&&
		( fgets( sz, sizeof(sz), fp ) != NULL )&&( ( "!NAME " + sName + "\n" ) == sz );
	fclose( fp );
	return b;
}

void TmcDeleteSensorFiles( const CString &csFileT )
{
	std::string sBase( (LPCSTR)csFileT );
	if( ( sBase.size() > 2 )&&( sBase.compare( sBase.size() - 2, 2, ".t" ) == 0 ) ) sBase.resize( sBase.size() - 2 );
	sBase += "_";
	const size_t nExt = strlen( TMC_SENSOR_FILE_EXT );
	std::vector<std::string> v;
#ifdef _WIN32
	const size_t nDir = sBase.find_last_of( "\\/" );
	const std::string sDir = ( nDir == std::string::npos ) ? std::string() : sBase.substr( 0, nDir + 1 );
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA( ( sBase + "*" TMC_SENSOR_FILE_EXT ).c_str(), &fd );
	if( h != INVALID_HANDLE_VALUE )
	{
		do v.push_back( sDir + fd.cFileName ); while( FindNextFileA( h, &fd ) );
		FindClose( h );
	}
#else
	glob_t g;
	std::string sPat;
	for( size_t i = 0; i < sBase.size(); i++ ) { if( strchr( "*?[]\\", sBase[i] ) ) sPat += '\\'; sPat += sBase[i]; }
	if( glob( ( sPat + "*" TMC_SENSOR_FILE_EXT ).c_str(), 0, NULL, &g ) == 0 )
		for( size_t i = 0; i < g.gl_pathc; i++ ) v.push_back( g.gl_pathv[i] );
	globfree( &g );
#endif
	for( size_t i = 0; i < v.size(); i++ )
	{
		if( v[i].size() <= sBase.size() + nExt ) continue;
		if( IsSensorOf( v[i], v[i].substr( sBase.size(), v[i].size() - sBase.size() - nExt ) ) ) remove( v[i].c_str() );
	}
}

BOOL TmcReadSensor( const CString &csCh, std::vector<CTmcSensorSpec> &v, CTmcLibError &cErr )
{
	CTmcSensorSpec s;
	const char *p = (LPCSTR)csCh, *pszForm;
	int i, nPar;
	CString cs;

	if( strncmp( p, CTMCRTH_SENSOROUT_ID, strlen(CTMCRTH_SENSOROUT_ID) ) == 0 )
	{ s.nKind = CTmcSensorSpec::POINT; nPar = 2; p += strlen(CTMCRTH_SENSOROUT_ID); pszForm = "SENSOR name; x; y; [values;]"; }
	else if( strncmp( p, CTMCRTH_SENSORARCOUT_ID, strlen(CTMCRTH_SENSORARCOUT_ID) ) == 0 )
	{ s.nKind = CTmcSensorSpec::ARC; nPar = 6; p += strlen(CTMCRTH_SENSORARCOUT_ID); pszForm = "SENSOR_ARC name; xc; yc; R; fi1; fi2; dfi; [values;]"; }
	else if( strncmp( p, CTMCRTH_SENSORLINEOUT_ID, strlen(CTMCRTH_SENSORLINEOUT_ID) ) == 0 )
	{ s.nKind = CTmcSensorSpec::LINE; nPar = 4; p += strlen(CTMCRTH_SENSORLINEOUT_ID); pszForm = "SENSOR_LINE name; x1; y1; x2; y2; [values;]"; }
	else return FALSE;

	std::vector<std::string> f;
	if( ( !Split( p, f ) )||( (int)f.size() < nPar + 1 )||( (int)f.size() > nPar + 2 ) )
	{
		cs.Format( "In {%s}: use %s", (LPCSTR)csCh, pszForm );
		SetErr( cErr, cs );
		return TRUE;
	}
	if( ( f[0].empty() )||( f[0].size() > 64 )||
		( f[0].find_first_not_of( "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-" ) != std::string::npos ) )
	{
		cs.Format( "In {%s}: the name of a sensor is 1-64 latin letters, digits, _ and - (it is a part of the file name)", (LPCSTR)csCh );
		SetErr( cErr, cs );
		return TRUE;
	}
	s.csName = f[0].c_str();
	for( size_t k = 0; k < v.size(); k++ )
		if( SameName( v[k].csName, s.csName ) )
		{
			cs.Format( "In {%s}: a sensor with the name %s already exists", (LPCSTR)csCh, f[0].c_str() );
			SetErr( cErr, cs );
			return TRUE;
		}
	for( i = 0; i < 6; i++ ) s.dPar[i] = 0.0;
	for( i = 0; i < nPar; i++ )
	{
		char szBuf[CTMCRTH_INDANSBUF];
		double r = 0.0;
		strncpy( szBuf, f[i + 1].c_str(), sizeof(szBuf) - 1 );
		szBuf[ sizeof(szBuf) - 1 ] = '\0';
		if( ( szBuf[0] == '\0' )||( i1nte_atof_1( szBuf, &r ) != 0 )||( !( fabs( r ) < DBL_MAX ) ) )
		{
			cs.Format( "In {%s} {%s}: a number is expected. Use %s", (LPCSTR)csCh, f[i + 1].c_str(), pszForm );
			SetErr( cErr, cs );
			return TRUE;
		}
		s.dPar[i] = r;
	}
	if( (int)f.size() > nPar + 1 ) s.csShow = f[nPar + 1].c_str();
	if( ( s.nKind == CTmcSensorSpec::ARC )&&( !( s.dPar[2] > 0.0 )||!( s.dPar[5] > 0.0 )||
		( s.dPar[4] < s.dPar[3] )||( s.dPar[4] - s.dPar[3] > 360.0 + 1e-9 )||( ( s.dPar[4] - s.dPar[3] )/s.dPar[5] > 3600.0 ) ) )
	{
		cs.Format( "In {%s}: R > 0, dfi > 0, fi1 <= fi2 <= fi1 + 360 and at most 3601 points are required", (LPCSTR)csCh );
		SetErr( cErr, cs );
	}
	if( ( s.nKind == CTmcSensorSpec::LINE )&&( s.dPar[0] == s.dPar[2] )&&( s.dPar[1] == s.dPar[3] ) )
	{
		cs.Format( "In {%s}: the ends of the line coincide", (LPCSTR)csCh );
		SetErr( cErr, cs );
	}
	if( !cErr.IsError() ) v.push_back( s );
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CTmcSensorRecorder

CTmcSensorRecorder::CTmcSensorRecorder() : nX1( 0 ), nUStep( 0 ), dDelta1( 0 ), nPLayer( -1 ), nPT( 0 ), dPT( 0 ), tFlush( 0 ) {}
CTmcSensorRecorder::~CTmcSensorRecorder() { Close(); }

void CTmcSensorRecorder::Clear( void )
{
	Close();
	vS.clear();
	vNodes.clear();
	nPLayer = -1;
}

void CTmcSensorRecorder::Close( void )
{
	for( size_t i = 0; i < vS.size(); i++ )
		if( vS[i].fp != NULL ) { fclose( vS[i].fp ); vS[i].fp = NULL; }
}

void CTmcSensorRecorder::Prepare( const std::vector<CTmcSensorSpec> &v, int nX, int nY, double dDelta, double dXmin, double dYmin,
	double dLong, CTmcLibError &cErr, CString &csWarn )
{
	Clear();
	nX1 = nX; dDelta1 = dDelta;
	const double rad = PI___/180.;
	for( size_t i = 0; i < v.size(); i++ )
	{
		Sensor s;
		s.cS = v[i]; s.fp = NULL; s.bStarted = FALSE; s.dNx = s.dNy = 0.0;
		const double *p = v[i].dPar;
		std::vector<Point> all;
		Point q;
		q.dX = q.dY = q.dFi = q.dU = q.dSX = q.dSY = 0.0; q.dW = 1.0; q.n = 0;
		if( v[i].nKind == CTmcSensorSpec::POINT ) { q.dX = p[0]*dLong; q.dY = p[1]*dLong; all.push_back( q ); }
		else if( v[i].nKind == CTmcSensorSpec::ARC )
		{
			int nFi = (int)floor( ( p[4] - p[3] )/p[5] + 1e-6 );
			if( ( p[4] - p[3] > 360. - 1e-9 )&&( fabs( nFi*p[5] - 360. ) < 1e-6 ) ) nFi--;	// полный круг: последняя точка = первая
			for( int k = 0; k <= nFi; k++ )
			{
				q.dFi = p[3] + k*p[5];
				q.dX = ( p[0] + p[2]*cos( q.dFi*rad ) )*dLong;
				q.dY = ( p[1] + p[2]*sin( q.dFi*rad ) )*dLong;
				all.push_back( q );
			}
		}
		else
		{
			const double dx = ( p[2] - p[0] )*dLong, dy = ( p[3] - p[1] )*dLong, L = sqrt( dx*dx + dy*dy );
			const int n = __max( 1, (int)ceil( L/dDelta - 1e-6 ) );
			s.dNx = dy/L; s.dNy = -dx/L;
			for( int k = 0; k <= n; k++ )
			{
				q.dX = p[0]*dLong + dx*k/n;
				q.dY = p[1]*dLong + dy*k/n;
				q.dW = ( L/n )*( ( ( k == 0 )||( k == n ) ) ? 0.5 : 1.0 );	// метод трапеций
				all.push_back( q );
			}
		}
		size_t nOut = 0;
		for( size_t k = 0; k < all.size(); k++ )
		{
			// ближайший узел; у него должны быть все четыре соседа
			const double fx = floor( ( all[k].dX - dXmin )/dDelta + 0.5 ), fy = floor( ( all[k].dY - dYmin )/dDelta + 0.5 );
			if( !( ( fx >= 1 )&&( fx <= nX - 2 )&&( fy >= 1 )&&( fy <= nY - 2 ) ) ) { nOut++; continue; }
			q = all[k];
			q.n = (TmcIdx)fy*nX + (TmcIdx)fx;
			if( v[i].nKind != CTmcSensorSpec::LINE ) { q.dX = dXmin + fx*dDelta; q.dY = dYmin + fy*dDelta; }
			s.vP.push_back( q );
			const TmcIdx nb[5] = { q.n, q.n - 1, q.n + 1, q.n - nX, q.n + nX };
			vNodes.insert( vNodes.end(), nb, nb + 5 );
		}
		if( ( s.vP.empty() )||( ( nOut > 0 )&&( v[i].nKind != CTmcSensorSpec::ARC ) ) )
		{
			CString cs;
			cs.Format( "Sensor %s is outside the calculation area (X: %lg - %lg, Y: %lg - %lg)", (LPCSTR)v[i].csName,
				( dXmin + dDelta )/dLong, ( dXmin + ( nX - 2 )*dDelta )/dLong, ( dYmin + dDelta )/dLong, ( dYmin + ( nY - 2 )*dDelta )/dLong );
			SetErr( cErr, cs );
			return;
		}
		if( nOut > 0 )
		{
			CString cs;
			cs.Format( "%sSensor %s: %d of %d points of the arc are outside the calculation area and are not recorded. ",
				(LPCSTR)csWarn, (LPCSTR)v[i].csName, (int)nOut, (int)all.size() );
			csWarn = cs;
		}
		vS.push_back( s );
	}
	std::sort( vNodes.begin(), vNodes.end() );
	vNodes.erase( std::unique( vNodes.begin(), vNodes.end() ), vNodes.end() );
}

CString CTmcSensorRecorder::GetTopologyList( void ) const
{
	if( vS.empty() ) return CString( "" );
	CString csAll( "\r\n#SensorListBegin" ), cs;
	for( size_t i = 0; i < vS.size(); i++ )
	{
		const Sensor &s = vS[i];
		static const char *kind[3] = { "POINT", "ARC", "LINE" };
		// у точки и дуги — узлы, в которых датчик стоит на самом деле; у линии — её концы
		cs.Format( "\r\n%s %s", kind[s.cS.nKind], (LPCSTR)s.cS.csName );
		csAll += cs;
		const size_t nStep = ( s.cS.nKind == CTmcSensorSpec::LINE ) ? __max( s.vP.size() - 1, (size_t)1 ) : 1;
		for( size_t k = 0; k < s.vP.size(); k += nStep )
		{
			cs.Format( " %.8lg %.8lg", s.vP[k].dX, s.vP[k].dY );
			csAll += cs;
		}
	}
	return csAll + CString( "\r\n#SensorListEnd\r\n" );
}

CString CTmcSensorRecorder::GetNameByNode( TmcIdx n ) const
{
	for( size_t i = 0; i < vS.size(); i++ )
		for( size_t k = 0; k < vS[i].vP.size(); k++ )
		{
			const TmcIdx m = vS[i].vP[k].n;
			if( ( n == m )||( n == m - 1 )||( n == m + 1 )||( n == m - nX1 )||( n == m + nX1 ) ) return vS[i].cS.csName;
		}
	return CString( "" );
}

void CTmcSensorRecorder::Open( const _real *prY, int nStep, const CString &csFileT, double dT, double dFreq,
	const CString &csLong, double dLong, const CString &csTime, double dTime, CTmcLibError &cErr, CString &csWarn )
{
	const BOOL bX = ( nStep == 6 );
	CString csBase( csFileT );
	if( ( csBase.GetLength() > 2 )&&( csBase.Right( 2 ) == ".t" ) ) csBase = csBase.Left( csBase.GetLength() - 2 );
	nUStep = nStep;
	for( size_t i = 0; i < vS.size(); i++ )
	{
		Sensor &s = vS[i];
		BOOL bMedium = FALSE;
		for( size_t k = 0; k < s.vP.size(); k++ )
		{
			Point &q = s.vP[k];
			const double y1 = prY[ q.n*nStep + ( bX ? 1 : 0 ) ];
			q.cM = CTmcSensorMedium();
			if( y1 >= 0.0 ) q.cM.dEps = 1. + y1/4.;		// шлейф холостого хода Y1 = 4*Delta eps
			else q.cM.dPlasma = -y1;
			if( bX ) q.cM.dY = prY[ q.n*nStep + 2 ];
			if( ( !q.cM.IsVacuum() )&&( bX ) ) bMedium = TRUE;
			q.cF = CTmcSensorField( bX != FALSE, C0___*dT/dDelta1, TmcSensorScale( dDelta1 ) );
		}
		if( bMedium )
		{
			CString cs;
			cs.Format( "%sSensor %s of the kernel X is in a dielectric or in a plasma: the energy flow is right, E and H apart are preliminary. ",
				(LPCSTR)csWarn, (LPCSTR)s.cS.csName );
			csWarn = cs;
		}
		s.csFile = csBase + "_" + s.cS.csName + TMC_SENSOR_FILE_EXT;
		if( ( s.fp = fopen( s.csFile, "w" ) ) == NULL )
		{
			CString cs;
			cs.Format( "Can't open file %s of the sensor: the file is used by another program or the folder is read-only", (LPCSTR)s.csFile );
			SetErr( cErr, cs );
			return;
		}
		static const char *apszKind[] = { "POINT", "ARC", "LINE" };
		fprintf( s.fp, "%s\n!NAME %s\n!KIND %s\n!KERNEL %s\n!SHOW %s\n!FREQ %.10lg\n!DELTA %.17lg\n!DT %.17lg\n!SCALE %.17lg\n!LONGUNIT %s %.10lg\n!TIMEUNIT %s %.10lg\n",
			TMC_SENSOR_FILE_ID, (LPCSTR)s.cS.csName, apszKind[s.cS.nKind], bX ? "X" : "H", (LPCSTR)s.cS.csShow, dFreq, dDelta1, dT, TmcSensorScale( dDelta1 ),
			(LPCSTR)csLong, dLong, (LPCSTR)csTime, dTime );
		if( s.cS.nKind == CTmcSensorSpec::ARC )
			fprintf( s.fp, "!ARC %.10lg %.10lg %.10lg\n", s.cS.dPar[0]*dLong, s.cS.dPar[1]*dLong, s.cS.dPar[2]*dLong );
		if( s.cS.nKind == CTmcSensorSpec::LINE )
			fprintf( s.fp, "!LINE %.10lg %.10lg %.10lg %.10lg\n", s.cS.dPar[0]*dLong, s.cS.dPar[1]*dLong, s.cS.dPar[2]*dLong, s.cS.dPar[3]*dLong );
		else
			for( size_t k = 0; k < s.vP.size(); k++ )	// x y [м], угол [град], eps, Y, плазма
				fprintf( s.fp, "!P %.10lg %.10lg %.10lg %.10lg %.10lg %.10lg\n", s.vP[k].dX, s.vP[k].dY, s.vP[k].dFi,
					s.vP[k].cM.dEps, s.vP[k].cM.dY, s.vP[k].cM.dPlasma );
		fprintf( s.fp, "!DATA nT t[s] %s\n", ( s.cS.nKind == CTmcSensorSpec::POINT ) ? "U SX SY" :
			( ( s.cS.nKind == CTmcSensorSpec::ARC ) ? "U of every point" : "P[W/m]" ) );
		fflush( s.fp );
	}
	time( &tFlush );
}

void CTmcSensorRecorder::RecordPending( const _ELEM_VAL_RTH *prU, CTmcLibError &cErr )
{
	if( nPLayer < 0 ) return;
	const int k = nPLayer;
	nPLayer = -1;
	Record( prU, k, nPT, dPT, cErr );
}

void CTmcSensorRecorder::Record( const _ELEM_VAL_RTH *prU, int nLayer, int nT, double dTCur, CTmcLibError &cErr )
{
	if( vS.empty() ) return;
	time_t tNow;
	time( &tNow );
	const BOOL bFlush = ( tNow != tFlush );		// раз в секунду — на диск: графики обновляются во время расчёта
	if( bFlush ) tFlush = tNow;
	const double g = TmcSensorScale( dDelta1 );
	for( size_t i = 0; i < vS.size(); i++ )
	{
		Sensor &s = vS[i];
		double dMax = 0.0, dP = 0.0;
		for( size_t k = 0; k < s.vP.size(); k++ )
		{
			Point &q = s.vP[k];
			const _ELEM_VAL_RTH *u = prU + q.n*nUStep + nLayer;
			q.dU = u[0];
			dMax = __max( dMax, fabs( q.dU ) );
			if( s.cS.nKind == CTmcSensorSpec::ARC ) continue;
			q.dSX += u[nUStep] - u[-nUStep];
			q.dSY += u[(TmcIdx)nX1*nUStep] - u[-(TmcIdx)nX1*nUStep];
			if( s.cS.nKind == CTmcSensorSpec::LINE )
			{
				q.cF.Step( q.dU, q.dSX, q.dSY );
				dP += q.dW*( s.dNx*q.cF.Sx() + s.dNy*q.cF.Sy() );
			}
		}
		if( !s.bStarted )
		{
			if( !( g*dMax >= TMC_SENSOR_THRESHOLD ) ) continue;	// волна ещё не дошла
			s.bStarted = TRUE;
		}
		if( ( s.fp == NULL )&&( ( s.fp = fopen( s.csFile, "a" ) ) == NULL ) )	// продолжение после остановки
		{
			CString cs;
			cs.Format( "Can't open file %s of the sensor", (LPCSTR)s.csFile );
			SetErr( cErr, cs );
			return;
		}
		int nRc = fprintf( s.fp, "%d %.12lg", nT, dTCur );
		if( s.cS.nKind == CTmcSensorSpec::POINT ) nRc = fprintf( s.fp, " %.10lg %.12lg %.12lg", s.vP[0].dU, s.vP[0].dSX, s.vP[0].dSY );
		else if( s.cS.nKind == CTmcSensorSpec::LINE ) nRc = fprintf( s.fp, " %.10lg", dP );
		else for( size_t k = 0; k < s.vP.size(); k++ ) nRc = fprintf( s.fp, " %.6lg", s.vP[k].dU );
		fputc( '\n', s.fp );
		if( bFlush && ( fflush( s.fp ) != 0 ) ) nRc = -1;
		if( nRc < 0 )
		{
			CString cs;
			cs.Format( "Can't write file %s of the sensor: no space on the disk?", (LPCSTR)s.csFile );
			SetErr( cErr, cs );
			return;
		}
	}
}

// TmcTaskCheck.cpp : implementation file
//

/// @file TmcTaskCheck.cpp
/// @brief Проверка всего задания: чтение строк функциями ядра с продолжением после ошибки.
#include "STDAFX.H"
#include <Tmcgrviw.h>
#include <TmcTaskCheck.h>
#include <EXPR.H>

#include <math.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>

namespace
{

/// Больше ошибок не собирается: список такой длины уже не читают.
const size_t MAX_ERRORS = 500;

/// Значимая строка раскрытого задания.
struct Row
{
	std::string sText;	// как её отдаёт CTmcRTH_Indan::GetLine: сжатые пробелы и перевод строки
	bool        bLong;	// длиннее предела ядра
};

/// @brief Начинается ли строка с метки (так метки сравнивает ядро).
bool Is( const Row &r, const char *pszMark ) { return r.sText.compare( 0, strlen(pszMark), pszMark ) == 0; }

/// @brief Метка начала или конца раздела: внутри другого раздела она значит, что тот не закрыт.
bool IsSectionMark( const Row &r )
{
	static const char *apsz[] = { CTMCRTH_INDANMET_PARAM, CTMCRTH_INDANMET_ENDPARAM, CTMCRTH_INDANMET_TOPOLOGY,
		CTMCRTH_INDANMET_ENDTOPOLOGY, CTMCRTH_INDANMET_LINKLIST, CTMCRTH_INDANMET_ENDLINK,
		CTMCRTH_INDANMET_OUTPUT, CTMCRTH_INDANMET_ENDOUTPUT };
	for( size_t i = 0; i < sizeof(apsz)/sizeof(apsz[0]); i++ ) if( Is( r, apsz[i] ) ) return true;
	return false;
}

/// @brief Число после ключевого слова (`BLOCK 5;`, `T 5; …`); 0 — его там нет.
int NumberAfter( const Row &r, const char *pszWord )
{
	return Is( r, pszWord ) ? atoi( r.sText.c_str() + strlen(pszWord) ) : 0;
}

/// @brief Код ошибки говорит о неверной записи формулы, а не о значении в точке.
bool IsSyntaxError( int nCode )
{
	return ( nCode == ERROR_BRACKET )||( nCode == ERROR_FUNCTION )||( nCode == ERROR_EXPRESSION )||( nCode == ERROR_VAR );
}

} // namespace

/// @brief Проход по заданию. Дружественный класс `CTmcRTH_Indan`: пользуется его чтением строк и данными.
class CTmcTaskCheck
{
public:
	CTmcTaskCheck( std::vector<TmcTaskError> &vError1 ) : vError( vError1 ), nStep( 0 ), nFirst( 1 ) {}
	void Run( const CString &csFileName, int nFirstStep );

private:
	/// Границы раздела: [nBegin, nEnd) — строки между метками; nMark — метка начала.
	struct Section { int nMark, nBegin, nEnd; };

	void Add( int nRow, int nRowEnd, const char *pszText );
	void AddError( int nRow, int nRowEnd, CTmcLibError &cErr ) { Add( nRow, nRowEnd, cErr.GetErrorMessage() ); }
	bool ReadRows( void );
	void Steps( void );
	void Step( int nBegin, int nEnd );
	bool FindSection( int nBegin, int nEnd, const char *pszMark, const char *pszEndMark, Section &s );
	void Params( const Section &s );
	void Topology( const Section &s );
	void Block( int nHead, int nEnd, std::set<int> &sSeen );
	bool Polygon( int nHead, int nEnd );
	void Formula( int nRow, int nRowEnd, CTmcRTH_BlockList *pcBl );
	void Links( const Section &s );
	void Output( const Section &s );

	std::vector<TmcTaskError> &vError;
	CTmcRTH_Indan    cIndan;
	std::vector<Row> vRow;
	int  nStep;					// проверяемый шаг
	int  nFirst;				// шаги до него не проверяются
	bool bParamBad;				// в #PARM есть ошибки: размеры области и единицы ненадёжны
	bool bTopologyBad;			// в #TOPOLOGY есть ошибки: сведения о входах неполны
	bool bBlocksUnknown;		// есть блоки, номер которых прочитать не удалось
	std::set<int> sBadBlock;	// номера блоков, не попавших в список из-за ошибки
	std::map<int,int> mHead;	// номер блока -> строка BLOCK n;
};

void CTmcTaskCheck::Add( int nRow, int nRowEnd, const char *pszText )
{
	if( vError.size() >= MAX_ERRORS ) return;
	TmcTaskError e;
	e.nStep = nStep;
	e.nRow = nRow;
	e.nRowEnd = nRowEnd;
	if( nRow >= 0 ) e.csRow.Format( "%s", vRow[nRow].sText.c_str() );
	e.bPrepr = FALSE;
	e.csText.Format( "%s", pszText );
	vError.push_back( e );
}

/// @brief Читает раскрытое задание целиком.
/// @return false — файл не открылся (ошибка записана).
bool CTmcTaskCheck::ReadRows( void )
{
	FILE *pf = fopen( cIndan.csTplFileNamePrepr, "r" );
	if( pf == NULL )
	{
		Add( -1, -1, "Can't open prepr file" );
		return false;
	};
	std::string sLine;
	bool bEof = false, bMarkEof = false;
	std::vector<char> vBuf;
	while( !bEof && !bMarkEof )
	{
		sLine.clear();
		int c;
		while( ( ( c = fgetc( pf ) ) != EOF )&&( c != '\n' ) ) sLine += (char)c;
		if( c == EOF ) bEof = true;
		else sLine += '\n';
		size_t nText = sLine.find_first_not_of( " \t\n" );
		if( ( nText == std::string::npos )||( sLine[nText] == '!' ) ) continue;
		Row r;
		r.bLong = sLine.size() > CTMCRTH_INDAN_LINELEN - 1;
		vBuf.assign( sLine.begin(), sLine.end() );
		vBuf.push_back( '\0' );
		cIndan.del_blanks( &vBuf[0] );
		r.sText = &vBuf[0];
		bMarkEof = Is( r, CTMCRTH_INDANMET_EOF );
		vRow.push_back( r );
	};
	fclose( pf );
	if( !bMarkEof ) Add( (int)vRow.size() - 1, (int)vRow.size() - 1, "Missing " CTMCRTH_INDANMET_EOF );
	return true;
}

void CTmcTaskCheck::Run( const CString &csFileName, int nFirstStep )
{
	nFirst = nFirstStep;
	cIndan.csPreprTag.Format( "c" );	// свой временный файл: у расчёта в этом же процессе — свой
	cIndan.SetTplFileName( csFileName );
	if( cIndan.IsError() )
	{
		Add( -1, -1, cIndan.GetErrorMessage() );
		vError.back().bPrepr = TRUE;
		return;
	};
	if( !ReadRows() ) return;

	// Слишком длинная строка обрывает чтение: дальше ядро её не разбирает.
	for( int i = 0; i < (int)vRow.size(); i++ )
	{
		if( !vRow[i].bLong ) continue;
		CString cs;
		cs.Format( "A line of the task is longer than %d characters: {%.60s...}", CTMCRTH_INDAN_LINELEN - 2, vRow[i].sText.c_str() );
		Add( i, i, cs );
		return;
	};
	Steps();

	// Проверка, которую ядро делает по всему файлу при подсчёте шагов: число частот SMATRIX.
	if( vError.empty() )
	{
		nStep = 0;
		cIndan.GetNStepMax();
		if( cIndan.IsError() ) Add( -1, -1, cIndan.GetErrorMessage() );
	};
	std::stable_sort( vError.begin(), vError.end(),
		[]( const TmcTaskError &a, const TmcTaskError &b ) { return a.nRow < b.nRow; } );
}

/// @brief Делит задание на шаги `#STEP … #END_STEP` и проверяет каждый.
void CTmcTaskCheck::Steps( void )
{
	// Вычислитель формул: свои переменные и код ошибки, начальные значения — как у ядра.
	EXPR_THREAD_CTX cCtx;
	bool bOwn = expr_get_thread_ctx() == NULL;
	if( bOwn ) expr_thread_ctx_begin( &cCtx );

	int nMark = -1;		// строка открытого #STEP; -1 — вне шага
	for( int i = 0; i <= (int)vRow.size(); i++ )
	{
		bool bLast = i == (int)vRow.size();
		bool bStep = !bLast && Is( vRow[i], CTMCRTH_INDANMET_STEP );
		bool bEnd = !bLast && Is( vRow[i], CTMCRTH_INDANMET_ENDSTEP );
		if( !bStep && !bEnd && !bLast ) continue;
		if( nMark >= 0 )
		{
			if( !bEnd ) Add( nMark, nMark, "Missing " CTMCRTH_INDANMET_ENDSTEP );
			Step( nMark, i );
		}
		else if( bEnd ) Add( i, i, "Missing " CTMCRTH_INDANMET_STEP );
		nMark = -1;
		if( bStep )
		{
			nMark = i;
			nStep++;
		};
	};
	if( bOwn ) expr_thread_ctx_end();
}

/// @brief Проверяет шаг: [nBegin, nEnd) — строки от `#STEP` до его конца.
void CTmcTaskCheck::Step( int nBegin, int nEnd )
{
	bParamBad = bTopologyBad = bBlocksUnknown = false;
	sBadBlock.clear();
	mHead.clear();
	cIndan.nStep = nStep;

	Section s;
	size_t nErrors = vError.size();
	if( FindSection( nBegin, nEnd, CTMCRTH_INDANMET_PARAM, CTMCRTH_INDANMET_ENDPARAM, s ) ) Params( s );
	else bParamBad = true;
	if( nStep < nFirst )	// шаг не считается: из него нужны только единицы, ошибки расчёту не мешают
	{
		vError.resize( nErrors );
		return;
	};

	cIndan.cTopology.DeleteData();
	cIndan.cTopology.SetParam( &cIndan.cParam );
	if( FindSection( nBegin, nEnd, CTMCRTH_INDANMET_TOPOLOGY, CTMCRTH_INDANMET_ENDTOPOLOGY, s ) ) Topology( s );
	else bTopologyBad = bBlocksUnknown = true;
	if( FindSection( nBegin, nEnd, CTMCRTH_INDANMET_LINKLIST, CTMCRTH_INDANMET_ENDLINK, s ) ) Links( s );
	if( FindSection( nBegin, nEnd, CTMCRTH_INDANMET_OUTPUT, CTMCRTH_INDANMET_ENDOUTPUT, s ) ) Output( s );
}

/// @brief Ищет раздел шага. Нет раздела или его конца — ошибка.
/// @return false — раздела нет.
bool CTmcTaskCheck::FindSection( int nBegin, int nEnd, const char *pszMark, const char *pszEndMark, Section &s )
{
	int i = nBegin + 1;
	while( ( i < nEnd )&&( !Is( vRow[i], pszMark ) ) ) i++;
	if( i >= nEnd )
	{
		CString cs;
		cs.Format( "Missing section %s in %d step", pszMark, nStep );
		if( ( nStep > 1 )&&( strcmp( pszMark, CTMCRTH_INDANMET_PARAM ) == 0 ) )
			cs += ". Every step is an independent task: write X_MIN, X_MAX, Y_MIN, Y_MAX, DELTA, TIME, FREQ in the section "
				CTMCRTH_INDANMET_PARAM " of every step";
		Add( nBegin, nBegin, cs );
		return false;
	};
	s.nMark = i;
	s.nBegin = i + 1;
	s.nEnd = s.nBegin;
	while( ( s.nEnd < nEnd )&&( !IsSectionMark( vRow[s.nEnd] ) ) ) s.nEnd++;
	if( ( s.nEnd >= nEnd )||( !Is( vRow[s.nEnd], pszEndMark ) ) )
	{
		// Метка конца с опечаткой попадает в раздел отдельной строкой: называем её, а не весь раздел.
		int nBad = s.nMark;
		if( ( s.nEnd > s.nBegin )&&( Is( vRow[s.nEnd-1], "#" ) ) ) nBad = --s.nEnd;
		CString cs;
		cs.Format( "Missing  %s", pszEndMark );
		Add( nBad, nBad, cs );
	};
	return true;
}

/// @brief Раздел `#PARM`; проверка величин между собой — только если все строки верны.
void CTmcTaskCheck::Params( const Section &s )
{
	CTmcRTH_IndanParam &cParam = cIndan.cParam;
	if( nStep == 1 ) cParam.DeleteData();
	cParam.BeginSection();
	for( int i = s.nBegin; i < s.nEnd; i++ )
	{
		CTmcLibError cErr;
		CString cs( vRow[i].sText.c_str() );
		cParam.Read( cs, cErr );
		if( !cErr.IsError() ) continue;
		AddError( i, i, cErr );
		cParam.ClearError();
		bParamBad = true;
	};
	if( bParamBad ) return;
	CTmcLibError cErr;
	cParam.IsCorrectly( cErr );
	if( !cErr.IsError() ) return;
	AddError( s.nMark, s.nEnd - 1, cErr );
	cParam.ClearError();
	bParamBad = true;
}

/// @brief Раздел `#TOPOLOGY`: блоки `BLOCK n; … END_B`.
void CTmcTaskCheck::Topology( const Section &s )
{
	std::set<int> sSeen;
	size_t nErrors = vError.size();
	for( int i = s.nBegin; i < s.nEnd; )
	{
		int nEnd = i + 1;
		while( ( nEnd < s.nEnd )&&( !Is( vRow[nEnd], CTMCRTH_INDANMET_BLOCK ) )&&( !Is( vRow[nEnd], CTMCRTH_INDANMET_ENDBLOCK ) ) ) nEnd++;
		if( !Is( vRow[i], CTMCRTH_INDANMET_BLOCK ) )
		{
			// Строка вне блока; то, что идёт за ней до END_B, — его тело с испорченным началом.
			CString cs;
			cs.Format( "{%s} must {%s} in %s section", vRow[i].sText.c_str(), CTMCRTH_INDANMET_BLOCK, CTMCRTH_INDANMET_TOPOLOGY );
			Add( i, i, cs );
			bBlocksUnknown = true;
		}
		else if( ( nEnd < s.nEnd )&&( Is( vRow[nEnd], CTMCRTH_INDANMET_ENDBLOCK ) ) ) Block( i, nEnd, sSeen );
		else
		{
			Add( i, i, "Missing  " CTMCRTH_INDANMET_ENDBLOCK );
			sBadBlock.insert( NumberAfter( vRow[i], CTMCRTH_INDANMET_BLOCK ) );
		};
		i = nEnd;
		if( ( i < s.nEnd )&&( Is( vRow[i], CTMCRTH_INDANMET_ENDBLOCK ) ) ) i++;
	};
	bTopologyBad = vError.size() > nErrors;
}

/// @brief Один блок: [nHead, nEnd) — строки от `BLOCK n;` до `END_B`.
void CTmcTaskCheck::Block( int nHead, int nEnd, std::set<int> &sSeen )
{
	CString cs;
	for( int i = nHead; i < nEnd; i++ ) cs += vRow[i].sText.c_str();
	int nNumber = NumberAfter( vRow[nHead], CTMCRTH_INDANMET_BLOCK );

	// Повтор номера: блок проверяется отдельно и в список не попадает.
	CTmcRTH_IndanTopology cOther;
	cOther.SetParam( &cIndan.cParam );
	bool bRepeated = ( nNumber > 0 )&&( !sSeen.insert( nNumber ).second );
	CTmcRTH_IndanTopology &cTopology = bRepeated ? cOther : cIndan.cTopology;
	if( bRepeated )
	{
		CString csE;
		csE.Format( "Dublicated %s %d in %s section", CTMCRTH_INDANMET_BLOCK, nNumber, CTMCRTH_INDANMET_TOPOLOGY );
		Add( nHead, nHead, csE );
	}
	else mHead[nNumber] = nHead;

	CTmcLibError cErr;
	cTopology.Read( cs, cErr );
	CTmcRTH_BlockList *pcBl = cTopology.GetBlockList()->FindBlock( -nNumber );
	if( cErr.IsError() )
	{
		if( pcBl == NULL )		// неверна сама строка BLOCK: блока в списке нет
		{
			AddError( nHead, nHead, cErr );
			if( nNumber > 0 ) sBadBlock.insert( nNumber );
			else bBlocksUnknown = true;
		}
		else if( !Polygon( nHead, nEnd ) ) AddError( nHead + 1, nEnd - 1, cErr );
		return;
	};
	if( pcBl != NULL ) Formula( nHead + 1, nEnd - 1, pcBl );
}

/// @brief Многоугольник с ошибкой: проверяет каждую строку вершины отдельно.
/// @return false — это не многоугольник или ошибка не в вершинах; список не изменён.
bool CTmcTaskCheck::Polygon( int nHead, int nEnd )
{
	static const char szHead[] = CTMCRTH_INDANMET_BLOCK "1;\n" CTMCRTH_INDANBLCK_POLYGSTT "1;\n";
	if( ( vRow[nHead+1].sText.compare( 0, 13, "POLYGON_STAT " ) != 0 )&&( vRow[nHead+1].sText.compare( 0, 13, "POLYGON_STAT_" ) != 0 ) )
		return false;
	bool bFound = false;
	for( int i = nHead + 2; i < nEnd; i++ )
	{
		CTmcRTH_IndanTopology cOne;
		cOne.SetParam( &cIndan.cParam );
		CTmcLibError cErr;
		CString cs;
		cs.Format( "%s%s0;0;\n%s1;0;\n%s", szHead, CTMCRTH_INDANBLCK_POLGLINE, CTMCRTH_INDANBLCK_POLGLINE, vRow[i].sText.c_str() );
		cOne.Read( cs, cErr );
		if( !cErr.IsError() ) continue;
		AddError( i, i, cErr );
		bFound = true;
	};
	return bFound;
}

/// @brief Формула среды: проверяется запись, а не значение (оно зависит от точки).
void CTmcTaskCheck::Formula( int nRow, int nRowEnd, CTmcRTH_BlockList *pcBl )
{
	if( pcBl->GetnType() != CTMCRTH_BLCKNTYPE_EPS ) return;
	if( strncmp( pcBl->GetcsBlock(), "FILE", 4 ) == 0 ) return;			// там имя файла
	CString csExpr = pcBl->GetcsEpsExpr();
	int nTail = csExpr.Find( ']' );
	if( ( csExpr.GetLength() > 0 )&&( csExpr[0] == '[' )&&( nTail > 0 ) ) csExpr = csExpr.Mid( nTail + 1 );	// «[имя]формула» — eps ещё и пишется в файл
	if( strstr( csExpr, "while" ) != NULL ) return;		// число повторов зависит от точки
	double dUnit = cIndan.cParam.rGetLongUnit(), x = 0.1, y = 0.1, d;
	if( strncmp( pcBl->GetcsBlock(), "RECT", 4 ) == 0 )
	{
		x = 0.5*( pcBl->GetXmin() + pcBl->GetXmax() )/dUnit;
		y = 0.5*( pcBl->GetYmin() + pcBl->GetYmax() )/dUnit;
	};
	double r = sqrt( x*x + y*y ), f = atan2( y, x )/cIndan.cParam.rAngleUnit;

	static const char aszName[4][2] = { "x", "y", "r", "f" };
	const double adValue[4] = { x, y, r, f };
	_real arOld[4];
	for( int i = 0; i < 4; i++ )
	{
		arOld[i] = expr_get_per( (char *)aszName[i], 1 );
		expr_set_per( (char *)aszName[i], 1, (_real)adValue[i] );
	};
	std::vector<char> vBuf( (const char *)csExpr, (const char *)csExpr + csExpr.GetLength() + 1 );
	int nCode = i1nte_atof_1( &vBuf[0], &d );
	if( IsSyntaxError( nCode ) )
	{
		CString cs;
		cs.Format( "In{%s}%s; r=%lg;f=%lg; x=%lg; y=%lg", (const char *)csExpr, expr_get_error(), r, f, x, y );
		Add( nRow, nRowEnd, cs );
	};
	for( int i = 0; i < 4; i++ ) expr_set_per( (char *)aszName[i], 1, arOld[i] );
}

/// @brief Раздел `#LINK_LIST`: строки `T n; X0; Y0;` и блоки, которые никуда не поставлены.
void CTmcTaskCheck::Links( const Section &s )
{
	std::set<int> sMentioned;		// блоки, названные в неверных строках T
	bool bUnknown = false;
	for( int i = s.nBegin; i < s.nEnd; i++ )
	{
		CTmcLibError cErr;
		CString cs( vRow[i].sText.c_str() );
		cIndan.cTopology.ReadLink( cs, cErr );
		if( !cErr.IsError() ) continue;
		int nNumber = NumberAfter( vRow[i], CTMCRTH_INDANMET_LINK );
		if( nNumber > 0 ) sMentioned.insert( nNumber );
		else bUnknown = true;
		// Следствия ошибок в других разделах.
		CString csE = cErr.GetErrorMessage();
		if( ( strstr( csE, "is absent in " CTMCRTH_INDANMET_TOPOLOGY ) != NULL )&&( bBlocksUnknown || sBadBlock.count( nNumber ) ) ) continue;
		if( ( strstr( csE, "0 must be " ) != NULL )&&( bParamBad ) ) continue;
		Add( i, i, csE );
	};
	if( bUnknown ) return;
	for( CTmcRTH_BlockList *pcBl = cIndan.cTopology.GetBlockList(); pcBl != NULL; pcBl = pcBl->GetNext() )
	{
		int nNumber = -pcBl->GetnBlock();		// размещённый блок — с плюсом
		if( ( nNumber <= 0 )||( sMentioned.count( nNumber ) ) ) continue;
		CString cs;
		cs.Format( "%s %d is absent in %s section", CTMCRTH_INDANMET_BLOCK, nNumber, CTMCRTH_INDANMET_LINKLIST );
		Add( mHead[nNumber], mHead[nNumber], cs );
	};
}

/// @brief Раздел `#OUTPUT`; проверка окна и частоты `SMATRIX` — если верны #PARM и входы.
void CTmcTaskCheck::Output( const Section &s )
{
	CTmcRTH_IndanOutput &cOut = cIndan.cOut;
	cOut.DeleteData();
	cOut.SetFreqAndTimeUnit( cIndan.cParam.rFreqUnit, cIndan.cParam.rTimeUnit );
	bool bBad = false;
	int nSmatrix = s.nMark;
	for( int i = s.nBegin; i < s.nEnd; i++ )
	{
		if( Is( vRow[i], CTMCRTH_SMATRIXOUT_ID ) ) nSmatrix = i;
		CTmcLibError cErr;
		CString cs( vRow[i].sText.c_str() );
		cOut.Read( cs, cErr );
		if( !cErr.IsError() ) continue;
		AddError( i, i, cErr );
		cOut.ClearError();
		bBad = true;
	};
	if( bBad ) return;
	CTmcLibError cErr;
	cOut.IsCorrectly( cErr );
	if( cErr.IsError() )
	{
		AddError( s.nMark, s.nMark, cErr );
		return;
	};
	if( bParamBad || bTopologyBad ) return;
	cIndan.CheckSmatrixWindow( cErr );
	if( cErr.IsError() ) AddError( nSmatrix, nSmatrix, cErr );
}

void TmcCheckTask( const CString &csFileName, int nFirstStep, std::vector<TmcTaskError> &vError )
{
	vError.clear();
	CTmcTaskCheck cCheck( vError );
	cCheck.Run( csFileName, nFirstStep );
}

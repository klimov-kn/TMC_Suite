#pragma once
// TmcViewers.h — программы просмотра и редактор, которые запускают кнопки ядер H и X.
//
// Настройки хранятся в реестре и общие для всех копий пакета. Без установщика в них оставалась
// заглушка «winword.exe», и вместо TMCROS и FieldView открывался Word. Поэтому при каждом запуске
// ядра негодные значения заменяются программами из папки самого ядра. Правило то же, что в
// версии Qt6 (viewerpath.h).
#include <shlwapi.h>
#pragma comment( lib, "shlwapi.lib" )

/// @brief Есть ли такой файл (не папка).
inline BOOL TmcIsFile( const CString &csPath )
{
	DWORD dw = ::GetFileAttributes( csPath );
	return ( dw != INVALID_FILE_ATTRIBUTES )&&( ( dw & FILE_ATTRIBUTE_DIRECTORY ) == 0 );
}

/// @brief Каким путём заменить записанную программу просмотра; пустая строка — менять не нужно.
///
/// Чужая программа, выбранная человеком в Config -> Viewer, остаётся, если она есть на диске.
/// Заменяются: пустое значение, Word и Блокнот, несуществующий файл, имя без папки и та же
/// программа пакета из другой папки.
/// @param[in] csStored  значение из настроек
/// @param[in] csOwn     полный путь программы пакета рядом с ядром
inline CString TmcPackageViewer( const CString &csStored, const CString &csOwn )
{
	if( !TmcIsFile( csOwn ) ) return CString();
	CString csName = ::PathFindFileName( csStored ), csOwnName = ::PathFindFileName( csOwn );
	BOOL bPath = ( csStored.FindOneOf( "\\/" ) >= 0 );
	BOOL bWord = ( csName.CompareNoCase( "winword.exe" ) == 0 )||( csName.CompareNoCase( "winword" ) == 0 )||
		( csName.CompareNoCase( "notepad.exe" ) == 0 )||( csName.CompareNoCase( "notepad" ) == 0 );
	BOOL bSame = ( csName.CompareNoCase( csOwnName ) == 0 )&&( csStored.CompareNoCase( csOwn ) != 0 );
	if( !bPath || bWord || bSame || !TmcIsFile( csStored ) ) return csOwn;
	return CString();
}

/// @brief Есть ли в файле данные.
inline BOOL TmcHasData( const CString &csPath )
{
	WIN32_FILE_ATTRIBUTE_DATA s;
	return ::GetFileAttributesEx( csPath, GetFileExInfoStandard, &s )&&( ( s.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) == 0 )&&
		( ( s.nFileSizeLow != 0 )||( s.nFileSizeHigh != 0 ) );
}

/// @brief Какой файл диаграммы открыть в TMC_DN.
///
/// Многочастотный расчёт пишет диаграммы по частотам: имя_3000MHz.DAT и так далее, а общий имя.DAT
/// остаётся пустым. Тогда открывается файл самой низкой частоты, остальные добавляются в самом TMC_DN.
/// @param[in] csDat  общий файл диаграммы задания
inline CString TmcPatternFile( const CString &csDat )
{
	if( TmcHasData( csDat ) ) return csDat;
	int nDot = csDat.ReverseFind( '.' ), nDir = csDat.ReverseFind( '\\' );
	if( nDot <= nDir ) return csDat;
	CString csBase = csDat.Left( nDot ) + "_", csBest = csDat;
	double dBest = -1.0;
	WIN32_FIND_DATA sFind;
	HANDLE h = ::FindFirstFile( csBase + "*MHz.DAT", &sFind );
	if( h == INVALID_HANDLE_VALUE ) return csDat;
	do
	{
		CString csFile = csDat.Left( nDir + 1 ) + sFind.cFileName;
		char *pEnd = NULL;
		CString csTail = csFile.Mid( csBase.GetLength() );
		double d = strtod( csTail, &pEnd );
		if( ( pEnd == (LPCSTR)csTail )||( _stricmp( pEnd, "MHz.DAT" ) != 0 )||!TmcHasData( csFile ) ) continue;
		if( ( dBest < 0.0 )||( d < dBest ) ) { dBest = d; csBest = csFile; };
	}
	while( ::FindNextFile( h, &sFind ) );
	::FindClose( h );
	return csBest;
}

/// @brief Записывает в настройки программы пакета вместо негодных значений; звать после SetRegistryKey().
/// @param[in] pszSection  раздел настроек ядра (PLANRT_H_RAZDEL_INI)
inline void TmcSeedViewers( LPCTSTR pszSection )
{
	static const struct { LPCTSTR pszKey, pszExe; } sViewer[] = {
		{ "ExternViewerName",          "TMCROS.exe"    },
		{ "ExternFieldViewerName",     "FieldView.exe" },
		{ "ExternSmatrixViewerName",   "TMCGROUT.exe"  },
		{ "ExternDirectPatViewerName", "TMC_DN.exe"    } };
	TCHAR szDir[MAX_PATH] = "";
	DWORD n = ::GetModuleFileName( NULL, szDir, MAX_PATH );
	if( ( n == 0 )||( n >= MAX_PATH ) ) return;
	::PathRemoveFileSpec( szDir );
	CWinApp *pApp = AfxGetApp();
	for( int i = 0; i < 4; i++ )
	{
		CString csNew = TmcPackageViewer( pApp->GetProfileString( pszSection, sViewer[i].pszKey ), CString( szDir ) + "\\" + sViewer[i].pszExe );
		if( !csNew.IsEmpty() ) pApp->WriteProfileString( pszSection, sViewer[i].pszKey, csNew );
	};

	// Редактор задания: выбранный человеком остаётся, если указан полным путём и есть на диске; иначе — Блокнот.
	CString csEditor = pApp->GetProfileString( pszSection, "ExternEditorName" );
	if( ( csEditor.FindOneOf( "\\/" ) < 0 )||!TmcIsFile( csEditor ) )
	{
		n = ::GetSystemDirectory( szDir, MAX_PATH );
		if( ( n > 0 )&&( n < MAX_PATH ) ) pApp->WriteProfileString( pszSection, "ExternEditorName", CString( szDir ) + "\\notepad.exe" );
	};
	return;
}

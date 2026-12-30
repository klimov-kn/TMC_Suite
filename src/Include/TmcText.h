/// @file TmcText.h
/// @brief Чтение текстовых файлов: UTF-8 или старая CP1251 → строки программы.
///
/// Байтовые строки в программах — UTF-8: его назначает манифест (src/resources/tmc.manifest), поэтому
/// `fopen`, `CreateFileA` и `QString::toLocal8Bit` работают с любыми именами файлов. Файлы бывают
/// двух видов: новые — UTF-8, прежние — CP1251. Здесь второй вид переводится при чтении.
/// Windows старше 1903 манифест не выполняет: там строки остаются в кодировке Windows, перевод идёт в неё.
#pragma once

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#if defined(_WIN32) && !defined(_WINDOWS_)	// библиотека без MFC
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

/// Наибольшая длина полного пути, байт (259 знаков, в UTF-8 — до трёх байтов на знак), с запасом.
#define TMC_PATH_BYTES 1024

#ifdef _WIN32
/// @brief Длина пути в знаках Windows: предел системы (259) считается в них, а не в байтах.
inline int TmcPathLength( const char *psz )
{
	return ::MultiByteToWideChar( CP_ACP, 0, psz, -1, NULL, 0 ) - 1;
}

/// @brief Верна ли последовательность байтов как UTF-8 (чистый ASCII — тоже верна).
inline bool TmcIsUtf8( const char *psz, size_t n )
{
	return ( n == 0 )||( ::MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, psz, (int)n, NULL, 0 ) > 0 );
}
#endif

/// @brief Текстовый файл, открытый на чтение: определяет кодировку и отдаёт строки программы.
///
/// Кодировка определяется по всему файлу: без ошибок читается как UTF-8 — UTF-8, иначе CP1251.
/// Метка порядка байтов в начале (её ставят некоторые редакторы) пропускается.
class CTmcTextReader
{
public:
	/// @param[in] fp1  файл, открытый в режиме "r", указатель — в начале; закрывает его вызывающий
	explicit CTmcTextReader( FILE *fp1 ) : fp( fp1 ), nPage( 0 )
	{
		std::string s;
		char sz[65536];
		size_t n;
		while( ( n = fread( sz, 1, sizeof(sz), fp ) ) > 0 ) s.append( sz, n );
		bool bMark = s.compare( 0, 3, "\xEF\xBB\xBF" ) == 0;
#ifdef _WIN32
		bool bAscii = true;
		for( size_t i = 0; ( i < s.size() )&&( bAscii ); i++ ) bAscii = (unsigned char)s[i] < 0x80;
		if( !bAscii ) nPage = TmcIsUtf8( s.data(), s.size() ) ? CP_UTF8 : 1251;
		if( nPage == ::GetACP() ) nPage = 0;		// переводить нечего
#endif
		rewind( fp );
		if( bMark ) n = fread( sz, 1, 3, fp );
	}

	/// @brief Как `fgets`, но строка — в кодировке программы.
	///
	/// Строка, которая после перевода не помещается в буфер, остаётся непереведённой.
	/// @param[out] psz    буфер
	/// @param[in]  nSize  его размер, байт
	/// @return `psz`; NULL — конец файла
	char *Gets( char *psz, int nSize )
	{
		if( fgets( psz, nSize, fp ) == NULL ) return NULL;
#ifdef _WIN32
		if( nPage == 0 ) return psz;
		int n = (int)strlen( psz );
		std::vector<wchar_t> vW( n + 1 );
		std::vector<char> vC( 4*n + 1 );
		int nW = ::MultiByteToWideChar( nPage, 0, psz, n, &vW[0], n );
		int nC = ::WideCharToMultiByte( CP_ACP, 0, &vW[0], nW, &vC[0], 4*n, NULL, NULL );
		if( ( nC > 0 )&&( nC < nSize ) )
		{
			memcpy( psz, &vC[0], nC );
			psz[nC] = '\0';
		};
#endif
		return psz;
	}

private:
	FILE *fp;
	UINT  nPage;		// кодировка файла; 0 — та же, что у строк программы
};

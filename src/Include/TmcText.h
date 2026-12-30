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
#else
/// @brief Длина пути: в Linux и macOS предел (`FILENAME_MAX`) считается в байтах.
inline int TmcPathLength( const char *psz )
{
	return (int)strlen( psz );
}

/// @brief Верна ли последовательность байтов как UTF-8 (чистый ASCII — тоже верна).
inline bool TmcIsUtf8( const char *psz, size_t n )
{
	const unsigned char *p = (const unsigned char *)psz, *e = p + n;
	while( p < e )
	{
		int nMore = *p < 0x80 ? 0 : ( *p >= 0xC2 )&&( *p < 0xE0 ) ? 1 : ( *p & 0xF0 ) == 0xE0 ? 2 : ( *p >= 0xF0 )&&( *p < 0xF5 ) ? 3 : -1;
		if( ( nMore < 0 )||( e - p <= nMore ) ) return false;
		for( p++; nMore > 0; nMore--, p++ ) if( ( *p & 0xC0 ) != 0x80 ) return false;
	};
	return true;
}

/// @brief Строка CP1251 → UTF-8.
inline std::string TmcFrom1251( const char *psz )
{
	static const unsigned short nTable[128] = {
		0x0402,0x0403,0x201A,0x0453,0x201E,0x2026,0x2020,0x2021,
		0x20AC,0x2030,0x0409,0x2039,0x040A,0x040C,0x040B,0x040F,
		0x0452,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,
		0x0098,0x2122,0x0459,0x203A,0x045A,0x045C,0x045B,0x045F,
		0x00A0,0x040E,0x045E,0x0408,0x00A4,0x0490,0x00A6,0x00A7,
		0x0401,0x00A9,0x0404,0x00AB,0x00AC,0x00AD,0x00AE,0x0407,
		0x00B0,0x00B1,0x0406,0x0456,0x0491,0x00B5,0x00B6,0x00B7,
		0x0451,0x2116,0x0454,0x00BB,0x0458,0x0405,0x0455,0x0457,
		0x0410,0x0411,0x0412,0x0413,0x0414,0x0415,0x0416,0x0417,
		0x0418,0x0419,0x041A,0x041B,0x041C,0x041D,0x041E,0x041F,
		0x0420,0x0421,0x0422,0x0423,0x0424,0x0425,0x0426,0x0427,
		0x0428,0x0429,0x042A,0x042B,0x042C,0x042D,0x042E,0x042F,
		0x0430,0x0431,0x0432,0x0433,0x0434,0x0435,0x0436,0x0437,
		0x0438,0x0439,0x043A,0x043B,0x043C,0x043D,0x043E,0x043F,
		0x0440,0x0441,0x0442,0x0443,0x0444,0x0445,0x0446,0x0447,
		0x0448,0x0449,0x044A,0x044B,0x044C,0x044D,0x044E,0x044F };
	std::string s;
	for( ; *psz != 0; psz++ )
	{
		unsigned c = (unsigned char)*psz;
		if( c >= 0x80 ) c = nTable[c - 0x80];
		if( c < 0x80 ) s += (char)c;
		else if( c < 0x800 ) { s += (char)( 0xC0 | ( c >> 6 ) );  s += (char)( 0x80 | ( c & 0x3F ) ); }
		else { s += (char)( 0xE0 | ( c >> 12 ) );  s += (char)( 0x80 | ( ( c >> 6 ) & 0x3F ) );  s += (char)( 0x80 | ( c & 0x3F ) ); };
	};
	return s;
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
#else
		if( !TmcIsUtf8( s.data(), s.size() ) ) nPage = 1251;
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
#else
		if( nPage == 0 ) return psz;
		std::string s = TmcFrom1251( psz );
		if( s.size() < (size_t)nSize ) memcpy( psz, s.c_str(), s.size() + 1 );
#endif
		return psz;
	}

private:
	FILE *fp;
	unsigned nPage;		// кодировка файла; 0 — та же, что у строк программы
};

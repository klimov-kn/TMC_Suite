#pragma once

/// @file TmcReadLine.h
/// @brief Чтение строки текстового файла целиком, какой бы длинной она ни была.
///
/// Список частот многочастотного сигнала пишется одной строкой: `#FREQ` в `.sig` и
/// `#TMC_GROTS_SigFreq` в `.t`. Её длина зависит от числа частот и от числа знаков в каждой,
/// поэтому буфер постоянного размера рано или поздно обрезал бы конец списка (AN-11).

#include <cstdio>
#include <string>

/// @brief Читает одну строку файла частями и собирает её целиком.
/// @param[in]  fp    открытый для чтения текстовый файл
/// @param[out] sLine строка вместе с символом конца строки, если он есть
/// @return true — строка прочитана; false — файл кончился.
inline bool TmcReadLine( FILE *fp, std::string &sLine )
{
	char szPart[4096];

	sLine.clear();
	while( fgets( szPart, sizeof( szPart ), fp ) != NULL )
	{
		sLine += szPart;
		if( sLine.back() == '\n' ) break;
	};
	return !sLine.empty();
}

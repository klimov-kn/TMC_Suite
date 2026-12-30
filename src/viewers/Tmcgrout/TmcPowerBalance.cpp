// Сумма мощностей по столбцу S-матрицы — описание в TmcPowerBalance.h.
/// @file TmcPowerBalance.cpp
/// @brief Чтение S-матрицы библиотекой sfile95 и сложение мощностей столбца.
///
/// Часть модуля «Вьювер TMCGROUT».
/// @see https://www.tamic.ru/docs/code/tmcgrout.html#match
#include "StdAfx.h"

#include <Typedef.h>
#include <FRQDATA.H>
#include <S_file.h>
#include <TMC_LIB.H>
#include <YS_PROC.H>

#include "TmcPowerBalance.h"
#include "phasetools.h"

#include <cmath>
#include <limits>
#include <string>

std::vector<double> TmcColumnPower( const char *szFile, int nInput, int nMode, const double *pFreq, int nPoint )
{
    std::vector<double> out;
    std::string name( szFile ? szFile : "" );
    S_INDEX *si = NULL;
    INPUT_DATA *id = NULL;
    _complex **sss = NULL;
    FREQUENCY frq;
    int extrapolation = 0;
    if( name.empty() || read_S_matrix( &name[0], &si, &extrapolation, &sss, &frq, &id ) != 0 ) return out;

    out.assign( size_t( nPoint ), std::numeric_limits<double>::quiet_NaN() );
    for( int j = 0, k = 0; j < nPoint; j++ )
    {
        // Частоты кривой — подмножество частот файла в том же порядке.
        while( k < frq.max && double( frq.f[k] ) != pFreq[j] ) k++;
        if( k == frq.max ) break;
        if( nInput < 1 || nInput > id[k].num || nMode < 1 || nMode > id[k].array[nInput - 1] ) continue;
        int column = nMode - 1;
        for( int i = 0; i < nInput - 1; i++ ) column += id[k].array[i];
        // Матрица хранится по строкам, строка — приёмник.
        double sum = 0;
        bool bad = false;
        for( int row = 0; row < id[k].dim; row++ )
        {
            const _complex &v = sss[k][row * id[k].dim + column];
            const double x = double( v.x ), y = double( v.y );
            bad = bad || ( ( x != 0 || y != 0 ) && !tmcphase::calculated( x, y ) );
            sum += x * x + y * y;
        }
        // Столбец из одних нулей ядро пишет на частоте с ошибкой расчёта.
        if( !bad && sum > 0 ) out[size_t( j )] = sum;
    }
    Free_GRID_Index( &si, extrapolation );
    free_mem( frq.f );
    free_mem( id );
    Free_S_read( &sss, frq.max );
    return out;
}

TmcMatrixFile TmcReadMatrixFile( const char *szFile )
{
    TmcMatrixFile out;
    std::string name( szFile ? szFile : "" );
    S_INDEX *si = NULL;
    INPUT_DATA *id = NULL;
    _complex **sss = NULL;
    FREQUENCY frq;
    int extrapolation = 0;
    if( name.empty() || read_S_matrix( &name[0], &si, &extrapolation, &sss, &frq, &id ) != 0 ) return out;

    const double nan = std::numeric_limits<double>::quiet_NaN();
    for( int k = 0; k < frq.max; k++ )
    {
        if( k == 0 )
            for( int i = 0; i < id[0].num; i++ )
                for( int m = 0; m < id[0].array[i]; m++ ) out.ports.emplace_back( i + 1, m + 1 );
        const int dim = id[k].dim;
        if( dim != int( out.ports.size() ) ) continue;
        std::vector<std::complex<double>> s;
        // Столбец из одних нулей ядро пишет на частоте с ошибкой расчёта.
        std::vector<bool> zero( size_t( dim ), true );
        for( int n = 0; n < dim * dim; n++ )
            if( sss[k][n].x != 0 || sss[k][n].y != 0 ) zero[size_t( n % dim )] = false;
        for( int n = 0; n < dim * dim; n++ )
        {
            const double x = double( sss[k][n].x ), y = double( sss[k][n].y );
            const bool ok = !zero[size_t( n % dim )] && ( ( x == 0 && y == 0 ) || tmcphase::calculated( x, y ) );
            s.push_back( ok ? std::complex<double>( x, y ) : std::complex<double>( nan, nan ) );
        }
        out.freq.push_back( double( frq.f[k] ) );
        out.s.push_back( std::move( s ) );
    }
    Free_GRID_Index( &si, extrapolation );
    free_mem( frq.f );
    free_mem( id );
    Free_S_read( &sss, frq.max );
    return out;
}

/// @file TmcIdealAbsorber.h
/// @brief Идеальный поглотитель `ABSORBER_IDEAL`: слой у края области, который не отражает ни при каком угле и частоте.
///
/// Уравнение узла сетки 4*cos(theta)*U + N(U) = сумма соседей (theta = omega*tau, N — ветви среды узла) собирается из
/// отрезков между соседними узлами. По каждому направлению отрезок делит пару узлов на противофазную часть (разность, K)
/// и синфазную (сумма, M) — это мост К. Н. Климова «0°/180°». Для направления x
///   K_x*(1 + C) - M_x*(1 - C) = 0,  C = 2*cos(theta) + N/2 - cos(k_y),
/// и отрезок можно растянуть в a раз: K_x*(1 + C)/a - a*M_x*(1 - C). Волновая проводимость цепочки от a не зависит, поэтому
/// граница слоя не отражает на самой сетке — при любых угле, частоте и среде, если среда не меняется поперёк слоя.
/// В углу области растяжения по x (a) и y (b) перемножаются; ячейка из четырёх узлов делится на четыре части:
///   1/2*[ KK*(1 + cos)/(a*b) - MM*a*b*(1 - cos) + cos*( KM*b/a + MK*a/b ) ] + N/8*[ KK/(a*b) + a*b*MM + (b/a)*KM + (a/b)*MK ].
/// Растяжение: a = 1 + 2*s*Z/(1 - (1 - d)*Z), Z — задержка на подтакт, 0 <= s <= 1 - d/2, d — 0,1 набега фазы на FREQ. Мгновенная часть a равна 1,
/// поэтому шаг остаётся явным: обычное обновление узла и добавочный ток g по прошлым значениям. При s > 1 шаг неустойчив.
/// Волна проходит слой туда и обратно; за слоем — край области (U = 0). Остаток
///   R = П ((1 + a*z)/(1 - a*z))^2,  z = -j*tan(k_x/2):
/// 10 шагов — 1e-14 при 60 градусах от нормали, 7e-5 при 80.
/// Проверки и вывод: docs/pogloshchenie.md, research/absorber_2026-12-30.
/// @see https://www.tamic.ru/docs/theory/boundaries.html#ideal-absorber
#ifndef _TMC_IDEAL_ABSORBER_H__
#define _TMC_IDEAL_ABSORBER_H__

#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>

/// Растяжение отрезка s: наименьшее отражение под скользящими углами при запасе устойчивости.
#define TMC_IDEAL_S			0.95
/// Утечка накопителя за подтакт в долях набега фазы 2*pi*FREQ*tau. С утечкой слой поглощает и затухающие волны (ниже
/// отсечки волновода), и постоянную составляющую; без неё у шага двойной корень z = 1, и постоянная может медленно расти.
#define TMC_IDEAL_LEAK		0.1
/// Наименьшая толщина слоя, шагов.
#define TMC_IDEAL_MIN		4
/// Толщина, с которой отражение меньше 0,1 % до 80 градусов от нормали, шагов.
#define TMC_IDEAL_GOOD		8

/// @brief Слой идеального поглотителя: ячейки, узлы и состояния.
class TmcIdealAbsorber
{
public:
	/// Прямоугольник блока в узлах сетки, включительно.
	struct Rect { int nBlock, x0, x1, y0, y1; };
	/// Состояние фильтров ячейки: части KK, MM, KM, MK, по два каскада (направление x, направление y).
	struct Cell { int n[4]; double sa, sb, st[8]; };
	/// Узел слоя: номер в сетке, прошлое значение, добавочный ток. Узел на магнитной стенке собран из nc ячеек (4 — обычный
	/// узел), w — веса соседей слева, сверху, справа, снизу; pR — его запомненная сумма соседей (плазма в поле B) или NULL.
	struct Node { long long n; double um, g, w[4], nc, *pR; bool bInner, bWall; };
	/// Узел блока MAGNETIC: номер, код соседства `CTMCRTH_BLCKNTYPE_ABSR_*`.
	struct Wall { long long n; int nCode; double *pR; };

	TmcIdealAbsorber() : nX( 0 ), nY( 0 ), dLeak( 0.01 ) {}
	void Clear( void ) { vCell.clear(); vNode.clear(); vRect.clear(); }
	/// @brief Связывает утечку слоя с частотой задания. @param[in] dTheta набег фазы за подтакт на FREQ, рад
	void SetFreq( double dTheta )
	{
		dLeak = TMC_IDEAL_LEAK*dTheta;
		if( !( dLeak > 1.0e-6 ) ) dLeak = 1.0e-6;
		if( dLeak > 2.0*( 1.0 - TMC_IDEAL_S ) ) dLeak = 2.0*( 1.0 - TMC_IDEAL_S );		// s <= 1 - d/2
	}
	double GetLeak( void ) const { return dLeak; }
	bool IsOn( void ) const { return !vCell.empty(); }
	const std::vector<Cell> &Cells( void ) const { return vCell; }
	const std::vector<Node> &Nodes( void ) const { return vNode; }
	std::vector<Cell> &Cells( void ) { return vCell; }
	std::vector<Node> &Nodes( void ) { return vNode; }

	/// @brief Доводит до крайнего узла сетки блок, поставленный на границу области.
	static void Snap( Rect &r, int nX, int nY )
	{
		// сетка ядра на узел шире области: блок, доведённый до её границы, продолжается до крайнего узла
		if( r.x0 <= 1 ) r.x0 = 0;
		if( r.y0 <= 1 ) r.y0 = 0;
		if( r.x1 >= nX - 3 ) r.x1 = nX - 1;
		if( r.y1 >= nY - 3 ) r.y1 = nY - 1;
	}

	/// @brief Отступ контура диаграммы от краёв сетки: у края со слоем контур и его соседний узел стоят перед слоем.
	/// @param[in]     vR  блоки слоя
	/// @param[in,out] n   номер узла контура от левого, правого, нижнего и верхнего края сетки (без слоя — 10)
	static void PatternMargin( const std::vector<Rect> &vR, int nX, int nY, int n[4] )
	{
		for( Rect r : vR )
		{
			Snap( r, nX, nY );
			const int w = r.x1 - r.x0, h = r.y1 - r.y0;
			const bool l = r.x0 <= 0, t = r.x1 >= nX - 1, d = r.y0 <= 0, u = r.y1 >= nY - 1;
			const bool x = ( l != t )&&( ( d == u )||( h >= w ) ), y = ( d != u )&&( ( l == t )||( w >= h ) );
			if( x && l && ( n[0] < r.x1 + 2 ) ) n[0] = r.x1 + 2;
			if( x && t && ( n[1] < nX - r.x0 + 2 ) ) n[1] = nX - r.x0 + 2;
			if( y && d && ( n[2] < r.y1 + 2 ) ) n[2] = r.y1 + 2;
			if( y && u && ( n[3] < nY - r.y0 + 2 ) ) n[3] = nY - r.y0 + 2;
		}
	}

	/// @brief Добавляет блок `ABSORBER_IDEAL`; часть за краем области отрезается.
	void Add( Rect r, int nX1, int nY1 )
	{
		nX = nX1; nY = nY1;
		Snap( r, nX, nY );
		vRect.push_back( r );
	}

	/// @brief Строит ячейки и узлы слоя по всем добавленным блокам. @return текст ошибки или пусто.
	/// @param[in] vZero  номера узлов металла (U = 0): среда таких узлов не учитывается
	/// @param[in] vMag   узлы магнитных стенок: ячейки внутри стенки в слой не входят
	std::string Build( const std::vector<long long> &vZero, const std::vector<Wall> &vMag )
	{
		int i, j;
		size_t k, m;
		char sz[256];
		vCell.clear();
		vNode.clear();
		std::vector<char> vStop( (size_t)nX*nY, 0 );		// узлы стенок
		for( k = 0; k < vZero.size(); k++ ) if( ( vZero[k] >= 0 )&&( vZero[k] < (long long)vStop.size() ) ) vStop[ (size_t)vZero[k] ] = 1;
		for( k = 0; k < vMag.size(); k++ ) if( ( vMag[k].n >= 0 )&&( vMag[k].n < (long long)vStop.size() ) ) vStop[ (size_t)vMag[k].n ] = 1;
		std::vector<char> vDir( (size_t)( nX - 1 )*( nY - 1 ), 0 );		// бит 1 — растяжение по x, бит 2 — по y
		std::vector<int> vD( vRect.size() );
		for( k = 0; k < vRect.size(); k++ )
		{
			const Rect &r = vRect[k];
			vD[k] = Direction( r, vStop );
			if( vD[k] == 0 )
			{
				snprintf( sz, sizeof(sz), "ABSORBER_IDEAL in block %d must lie along one side of the region: it is a layer with the border of the region behind it", r.nBlock );
				return sz;
			}
			if( ( ( vD[k] & 1 )&&( r.x1 - r.x0 < TMC_IDEAL_MIN ) )||( ( vD[k] & 2 )&&( r.y1 - r.y0 < TMC_IDEAL_MIN ) ) )
			{
				snprintf( sz, sizeof(sz), "ABSORBER_IDEAL in block %d must be at least %d*delta thick (%d*delta and more is recommended)", r.nBlock, TMC_IDEAL_MIN, TMC_IDEAL_GOOD );
				return sz;
			}
			Fill( vDir, r, vD[k] );
		}
		// угол области, где слои соседних сторон касаются друг друга: растяжение по обоим направлениям
		for( k = 0; k < vRect.size(); k++ )
			for( m = 0; m < vRect.size(); m++ )
			{
				if( ( ( vD[k] & 1 ) == 0 )||( ( vD[m] & 2 ) == 0 ) ) continue;
				const Rect &a = vRect[k], &b = vRect[m];
				Rect c = a;
				bool bL = a.x0 == 0, bB = b.y0 == 0;
				if( bL ? ( b.x0 > a.x1 ) : ( b.x1 < a.x0 ) ) continue;
				if( bB ? ( a.y0 > b.y1 ) : ( a.y1 < b.y0 ) ) continue;
				c.x0 = bL ? 0 : a.x0; c.x1 = bL ? a.x1 : nX - 1;
				c.y0 = bB ? 0 : b.y0; c.y1 = bB ? b.y1 : nY - 1;
				Fill( vDir, c, 3 );
			}
		std::vector<int> vMap( (size_t)nX*nY, -1 );
		// ячейка, закрытая стенкой хотя бы для одного своего узла (толща прямоугольника, лист ломаной), остаётся без растяжения:
		// узел стенки её не собирает, и ток слоя от неё не уравновешен — у замкнутой ломаной счёт расходился
		std::vector<char> vCode;
		if( !vMag.empty() ) vCode.assign( (size_t)nX*nY, 0 );
		for( k = 0; k < vMag.size(); k++ )
			if( ( vMag[k].n >= 0 )&&( vMag[k].n < (long long)vCode.size() ) ) vCode[ (size_t)vMag[k].n ] = (char)vMag[k].nCode;
		for( j = 0; j < nY - 1; j++ )
			for( i = 0; i < nX - 1; i++ )
			{
				int d = vDir[ (size_t)j*( nX - 1 ) + i ];
				if( d == 0 ) continue;
				if( !vCode.empty() )
				{
					const char *q = &vCode[ (size_t)j*nX + i ];
					if( IsClosed( q[0], 1, 2 )||IsClosed( q[1], 1, 0 )||IsClosed( q[nX], 3, 2 )||IsClosed( q[nX + 1], 3, 0 ) ) continue;
				}
				Cell c;
				c.sa = ( d & 1 ) ? TMC_IDEAL_S : 0.0;
				c.sb = ( d & 2 ) ? TMC_IDEAL_S : 0.0;
				for( k = 0; k < 8; k++ ) c.st[k] = 0.0;
				for( k = 0; k < 4; k++ )		// 0: (i,j), 1: (i+1,j), 2: (i,j+1), 3: (i+1,j+1)
				{
					int x = i + (int)( k & 1 ), y = j + (int)( k >> 1 );
					int &iN = vMap[ (size_t)y*nX + x ];
					if( iN < 0 )
					{
						Node q;
						q.n = (long long)y*nX + x;
						q.um = q.g = 0.0;
						q.w[0] = q.w[1] = q.w[2] = q.w[3] = 1.0;
						q.nc = 4.0;
						q.pR = NULL;
						q.bInner = ( x > 0 )&&( y > 0 )&&( x < nX - 1 )&&( y < nY - 1 );
						q.bWall = !q.bInner;
						iN = (int)vNode.size();
						vNode.push_back( q );
					}
					c.n[k] = iN;
				}
				vCell.push_back( c );
			}
		for( k = 0; k < vMag.size(); k++ )
			if( ( vMag[k].n >= 0 )&&( vMag[k].n < (long long)vMap.size() )&&( vMap[ (size_t)vMag[k].n ] >= 0 ) )
				SetWall( vNode[ vMap[ (size_t)vMag[k].n ] ], vMag[k] );
		for( k = 0; k < vZero.size(); k++ )
			if( ( vZero[k] >= 0 )&&( vZero[k] < (long long)vMap.size() )&&( vMap[ (size_t)vZero[k] ] >= 0 ) ) vNode[ vMap[ (size_t)vZero[k] ] ].bWall = true;
		vWork.assign( vNode.size()*3, 0.0 );
		return "";
	}

	/// @brief Лежит ли узел внутри одного из блоков (граница блока со средой не считается).
	bool Inside( long long n ) const
	{
		int x = (int)( n % nX ), y = (int)( n / nX );
		for( size_t k = 0; k < vRect.size(); k++ )
		{
			const Rect &r = vRect[k];
			if( ( ( x > r.x0 )||( r.x0 == 0 ) )&&( ( x < r.x1 )||( r.x1 == nX - 1 ) )&&( x >= r.x0 )&&( x <= r.x1 )&&
				( ( y > r.y0 )||( r.y0 == 0 ) )&&( ( y < r.y1 )||( r.y1 == nY - 1 ) )&&( y >= r.y0 )&&( y <= r.y1 ) ) return true;
		}
		return false;
	}

	/// @brief После общего прохода узлов: добавочный ток слоя в новое значение узла.
	/// @param[in,out] prU  сетка; nS — чисел на узел; nNew — ячейка нового значения
	/// @param[in] prY  проводимости узла; nP — место множителя 2/(4 + |Y|)
	/// @param[in] nR   ячейка запомненной суммы соседей (ядро X), -1 — нет
	template<class U, class Y> void Apply( U *prU, int nS, int nNew, const Y *prY, int nP, int nR )
	{
		size_t k;
		for( k = 0; k < vNode.size(); k++ ) vNode[k].g = 0.0;
		for( k = 0; k < vCell.size(); k++ )
		{
			const Cell &c = vCell[k];
			double kk = 0.5*( c.st[0] + c.st[1] ), mm = 0.5*( c.st[2] + c.st[3] ), km = 0.5*( c.st[4] + c.st[5] ), mk = 0.5*( c.st[6] + c.st[7] );
			vNode[ c.n[0] ].g += kk + mm + km + mk;
			vNode[ c.n[1] ].g += -kk + mm - km + mk;
			vNode[ c.n[2] ].g += -kk + mm + km - mk;
			vNode[ c.n[3] ].g += kk + mm - km - mk;
		}
		for( k = 0; k < vNode.size(); k++ )
		{
			const Node &q = vNode[k];
			if( ( !q.bInner )||( q.nc != 4.0 ) ) continue;
			U *p = prU + (size_t)nS*q.n;
			p[nNew] = (U)( p[nNew] - prY[ (size_t)nS*q.n + nP ]*q.g );
			if( nR >= 0 ) p[nR] = (U)( p[nR] - q.g );
		}
	}

	/// @brief После блоков MAGNETIC: добавочный ток слоя в узлы магнитных стенок.
	template<class U, class Y> void ApplyWalls( U *prU, int nS, int nNew, const Y *prY, int nP )
	{
		for( size_t k = 0; k < vNode.size(); k++ )
		{
			const Node &q = vNode[k];
			if( ( q.nc == 4.0 )||q.bWall ) continue;
			U *p = prU + (size_t)nS*q.n;
			p[nNew] = (U)( p[nNew] - prY[ (size_t)nS*q.n + nP ]*q.g*4.0/q.nc );
			if( q.pR != NULL ) q.pR[0] -= q.g*4.0/q.nc;
		}
	}

	/// @brief После блоков: состояния слоя по окончательным значениям подтакта.
	/// @param[in] nCur  ячейка значения, по которому считался подтакт
	template<class U> void Update( const U *prU, int nS, int nNew, int nCur )
	{
		size_t k, m = vNode.size();
		double *u = m ? &vWork[0] : NULL, *c = u + m, *w = c + m;
		const long long nRow = nX;
		for( k = 0; k < m; k++ )
		{
			Node &q = vNode[k];
			const U *p = prU + (size_t)nS*q.n;
			u[k] = p[nCur];
			c[k] = 0.5*( p[nNew] + q.um );
			// ветви среды: N(U) = сумма соседей - g - 4*cos(theta)*U — из самого уравнения узла, для любой среды
			w[k] = q.bWall ? 0.0 : ( q.w[0]*p[nCur - nS] + q.w[2]*p[nCur + nS] + q.w[3]*p[nCur - nS*nRow] + q.w[1]*p[nCur + nS*nRow]
				- q.g - q.nc*c[k] )*( 4.0/q.nc );
			q.um = u[k];
		}
		const double r = 1.0 - dLeak;
		for( k = 0; k < vCell.size(); k++ )
		{
			Cell &q = vCell[k];
			double U4[4], C4[4], W4[4], f[4];
			Parts( u, q.n, U4 );
			Parts( c, q.n, C4 );
			Parts( w, q.n, W4 );
			f[0] = 0.5*( U4[0] + C4[0] ) + 0.125*W4[0];
			f[1] = -0.5*( U4[1] - C4[1] ) + 0.125*W4[1];
			f[2] = 0.5*C4[2] + 0.125*W4[2];
			f[3] = 0.5*C4[3] + 0.125*W4[3];
			double a = 2.0*q.sa, b = 2.0*q.sb, y;
			y = f[0] + q.st[0]; q.st[0] = ( r - a )*q.st[0] - a*f[0]; q.st[1] = ( r - b )*q.st[1] - b*y;	// 1/(a*b)
			y = f[1] + q.st[2]; q.st[2] = r*q.st[2] + a*f[1];         q.st[3] = r*q.st[3] + b*y;			// a*b
			y = f[2] + q.st[4]; q.st[4] = ( r - a )*q.st[4] - a*f[2]; q.st[5] = r*q.st[5] + b*y;			// b/a
			y = f[3] + q.st[6]; q.st[6] = r*q.st[6] + a*f[3];         q.st[7] = ( r - b )*q.st[7] - b*y;	// a/b
		}
	}

private:
	/// Направление растяжения: 1 — по x, 2 — по y, 3 — по обоим; 0 — блок не у края или закрывает область насквозь.
	/// Блок в углу области, продолженный стенкой с одной из сторон, — слой в канале вдоль этой стенки; иначе он лежит
	/// вдоль своей длинной стороны.
	int Direction( const Rect &r, const std::vector<char> &vStop ) const
	{
		bool L = r.x0 <= 0, R = r.x1 >= nX - 1, B = r.y0 <= 0, T = r.y1 >= nY - 1;
		bool x = L != R, y = B != T;
		if( x && y )
		{
			int i, nH = 0, nV = 0, yF = B ? r.y1 : r.y0, xF = L ? r.x1 : r.x0, y2 = yF + ( B ? 1 : -1 ), x2 = xF + ( L ? 1 : -1 );
			for( i = r.x0; i <= r.x1; i++ ) nH += vStop[ (size_t)yF*nX + i ]||vStop[ (size_t)y2*nX + i ];
			for( i = r.y0; i <= r.y1; i++ ) nV += vStop[ (size_t)i*nX + xF ]||vStop[ (size_t)i*nX + x2 ];
			bool bH = nH*10 >= ( r.x1 - r.x0 + 1 )*8, bV = nV*10 >= ( r.y1 - r.y0 + 1 )*8;
			if( bH != bV ) return bH ? 1 : 2;
			if( r.x1 - r.x0 == r.y1 - r.y0 ) return 3;
			return ( r.y1 - r.y0 > r.x1 - r.x0 ) ? 1 : 2;
		}
		return x ? 1 : ( y ? 2 : 0 );
	}
	void Fill( std::vector<char> &vDir, const Rect &r, int nDir ) const
	{
		for( int j = r.y0; j < r.y1; j++ )
			for( int i = r.x0; i < r.x1; i++ ) vDir[ (size_t)j*( nX - 1 ) + i ] |= (char)nDir;
	}
	/// Веса узла магнитной стенки — как в RunBlockNode: сосед в стенке 1/2, сосед за контуром 0.
	/// @return строка таблицы (код; слева, сверху, справа, снизу; число ячеек) или NULL — кода в таблице нет
	static const double *WallRow( int nCode )
	{
		static const double t[13][6] = {	// код; слева, сверху, справа, снизу; число ячеек
			{ 3, .5, .5, 1, 1, 3 }, { 6, 1, .5, .5, 1, 3 }, { 7, .5, 0, .5, 1, 2 }, { 9, .5, 1, 1, .5, 3 }, { 11, 0, .5, 1, .5, 2 },
			{ 12, 1, 1, .5, .5, 3 }, { 13, .5, 1, .5, 0, 2 }, { 14, 1, .5, 0, .5, 2 }, { 21, .5, .5, 0, 0, 1 }, { 22, 0, .5, .5, 0, 1 },
			{ 23, 0, 0, .5, .5, 1 }, { 24, .5, 0, 0, .5, 1 }, { 0, 0, 0, 0, 0, 0 } };
		for( int i = 0; t[i][0] != 0; i++ ) if( (int)t[i][0] == nCode ) return t[i];
		return NULL;
	}
	/// Закрыта ли стенкой ячейка узла между его соседями a и b (0 — слева, 1 — сверху, 2 — справа, 3 — снизу); код 0 — не стенка.
	static bool IsClosed( int nCode, int a, int b )
	{
		if( nCode == 0 ) return false;
		const double *t = WallRow( nCode );
		if( t == NULL ) return true;		// узел в толще стенки
		return ( t[a + 1] == 0 )||( t[b + 1] == 0 )||( ( t[5] == 3 )&&( t[a + 1] == .5 )&&( t[b + 1] == .5 ) );
	}
	static void SetWall( Node &q, const Wall &m )
	{
		const double *t = WallRow( m.nCode );
		if( t == NULL ) { q.bWall = true; return; }		// 0000, 1111: U = 0
		for( int j = 0; j < 4; j++ ) q.w[j] = t[j + 1];
		q.nc = t[5];
		q.pR = m.pR;
	}
	static void Parts( const double *v, const int *n, double *q )
	{
		double A = v[n[0]], B = v[n[1]], C = v[n[2]], D = v[n[3]];
		q[0] = A - B - C + D;
		q[1] = A + B + C + D;
		q[2] = A - B + C - D;
		q[3] = A + B - C - D;
	}

	int nX, nY;
	double dLeak;		// утечка накопителя за подтакт
	std::vector<Rect> vRect;
	std::vector<Cell> vCell;
	std::vector<Node> vNode;
	std::vector<double> vWork;
};

#endif

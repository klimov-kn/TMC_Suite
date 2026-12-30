/// @file TmcMuxPort.h
/// @brief Многочастотный порт-мультиплексор узла входа (схема К. Н. Климова) для ядер H и X.
///
/// К каждому узлу апертуры параллельно подключены каналы Ф_1..Ф_N и канал контроля Ф_(N+1).
/// Канал i: пропускающее звено L-C частоты f_i, заграждающие контуры всех f_j (j != i), нагрузка
/// 1/y_i, генератор 2e_i; y_i = y0(f_i) — согласованная проводимость порта на f_i. Реактивность
/// канала на f_i равна нулю за счёт сдвига резонанса пропускающего звена, поэтому
///   Y_i(f_j) = 0 при j != i,  Y_i(f_i) = y_i,
/// и порт на каждой частоте набора ведёт себя как одночастотный порт, рассчитанный на эту частоту.
/// Канал контроля: заграждающие контуры всех f_1..f_N и нагрузка g_c, генератора нет; он гасит всё,
/// что лежит вне набора частот, и на самих частотах набора тока не берёт.
///
/// Реактивности — шлейфы длиной tau/2 (переменная Ричардса lambda = (1 - z^-1)/(1 + z^-1) = j*tg(w*tau/2)).
/// Во времени каждый элемент — сопротивление и источник, известный по прошлому подтакту:
///   L: V = L*I - (L*I' + V');  C: V = I/C + (V' + I'/C);
///   контур: V = (I + aC - aL)/(C + 1/L), aC = 2CV - aC, aL = 2V/L + aL.
/// Узел: A*(U + U'') - S + (J - J'')/2 = 0, J — ток всех каналов (и ветвей среды порта, ядро X).
///
/// Включается сам, отдельного ключа нет (`TmcMuxKey`): падающая волна задана файлом `.sig` с двумя и более частотами
/// в строке `#FREQ`, сигнал действительно состоит из этих тонов, все они распространяются во всех портах, и времени
/// счёта хватает, чтобы порт установился (`TmcMuxPort::SettleTime`). Иначе работает прежний порт, согласованный
/// на FREQ, и причина пишется в журнал. Сигнал файла подаётся на генераторы всех каналов: чужие частоты канал не пропускает.
/// Переменная окружения TMC_MUX — только для проверок: 0 — никогда, 1 — включать, даже если времени мало.
#ifndef _TMC_MUX_PORT_H__
#define _TMC_MUX_PORT_H__

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <complex>

/// Расширение файла поканального отчёта.
#define TMC_MUX_FILE_EXT	".mux"
#define TMC_MUX_PI			3.14159265358979323846

/// @brief Имя поканального отчёта по имени файла сигналов: `name.t` -> `name.mux`.
inline std::string TmcMuxFileName( const char *pszT )
{
	std::string s = pszT;
	size_t n = s.size();
	if( ( n > 2 )&&( s[n-2] == '.' )&&( ( s[n-1] == 't' )||( s[n-1] == 'T' ) ) ) s.resize( n - 2 );
	return s + TMC_MUX_FILE_EXT;
}

/// Допустимый остаток установления (доля амплитуды тона) к началу окна обработки.
#define TMC_MUX_TOL			1.0e-4
/// Запас времени установления: оценка берёт один порт с согласованным волноводом, а два порта с устройством между ними образуют
/// резонатор на частотах между тонами и у краёв набора, и он затихает дольше. С запасом 1,5 ошибка доходила до 3 %, с 3 — до 0,05 %.
#define TMC_MUX_RESERVE		3.0
/// Проводимости порта на всех тонах отличаются меньше — порт согласован на всём наборе и без мультиплексора (волна без дисперсии).
#define TMC_MUX_FLAT		3.0e-3
/// Ожидаемая ошибка S от неустановившегося порта, с которой ядро предупреждает.
#define TMC_MUX_WARN		3.0e-3
/// Быстрее, чем за столько периодов наименьшего шага частот, мультиплексор не устанавливается.
#define TMC_MUX_MINPERIODS	8.0

/// @brief Значение переменной окружения TMC_MUX: 0, 1 или -1 (не задана).
inline int TmcMuxForce( void )
{
	const char *p = getenv( "TMC_MUX" );
	return ( ( p != NULL )&&( ( *p == '0' )||( *p == '1' ) ) ) ? *p - '0' : -1;
}

/// @brief Набор частот многочастотного расчёта: читается из файла `.sig`, добротности — подобраны по времени установления.
struct TmcMuxKey
{
	bool bOn;						///< расчёт многочастотный, мультиплексор можно строить
	double dQ;						///< добротность пропускающего звена
	double dKn;						///< добротность заграждающего контура f_j: dKn*f_j/(расстояние до соседней частоты)
	std::vector<double> vFreq;		///< частоты набора, Гц

	TmcMuxKey() : bOn( false ), dQ( 1.0 ), dKn( 0.5 ) {}

	/// @brief Наименьшее расстояние от частоты j до остальных, Гц.
	double Step( size_t j ) const
	{
		double d = 0.0;
		for( size_t i = 0; i < vFreq.size(); i++ )
			if( ( i != j )&&( ( d == 0.0 )||( fabs( vFreq[i] - vFreq[j] ) < d ) ) ) d = fabs( vFreq[i] - vFreq[j] );
		return d;
	}
	/// @brief Наименьший шаг набора, Гц.
	double MinStep( void ) const
	{
		double d = Step( 0 );
		for( size_t j = 1; j < vFreq.size(); j++ ) { double q = Step( j ); if( q < d ) d = q; };
		return d;
	}

	/// @brief Читает файл .sig и решает, многочастотный ли это сигнал.
	/// @param[in] dTsettle  время от начала счёта до окна обработки, с;  dTmax — конец счёта, с
	/// @return Причина, по которой мультиплексор не подходит; пусто — подходит (bOn) или частот меньше двух (bOn == false).
	std::string Read( const char *pszFile, double dFreqUnit, double dTimeUnit, double dTsettle, double dTmax )
	{
		*this = TmcMuxKey();
		int nForce = TmcMuxForce();
		if( nForce == 0 ) return "";
		FILE *fp = fopen( pszFile, "r" );
		if( fp == NULL ) return "";		// об отсутствии файла сообщит ReadSignalFile
		std::string s;
		std::vector<double> vT, vV;
		int c;
		do
		{
			c = fgetc( fp );
			if( ( c != EOF )&&( c != '\n' ) ) { if( c != '\r' ) s += (char)c; continue; };
			if( s.compare( 0, 5, "#FREQ" ) == 0 )
			{
				const char *p = s.c_str() + 5;
				char *pe;
				vFreq.clear();
				for( double d; d = strtod( p, &pe ), pe != p ; p = pe ) vFreq.push_back( d*dFreqUnit );
			}
			else if( ( !s.empty() )&&( s[0] != '!' )&&( s[0] != '#' ) )
			{
				char *p1, *p2;
				double t = strtod( s.c_str(), &p1 ), v = strtod( p1, &p2 );
				if( ( p1 != s.c_str() )&&( p2 != p1 )&&( t*dTimeUnit <= dTmax ) ) { vT.push_back( t*dTimeUnit ); vV.push_back( v ); };
			};
			s.clear();
		} while( c != EOF );
		fclose( fp );
		if( vFreq.size() < 2 ) return "";
		for( size_t i = 0; i < vFreq.size(); i++ )
			for( size_t j = 0; j <= i; j++ )
				if( !( vFreq[i] > 0.0 )||( ( j < i )&&( fabs( vFreq[i] - vFreq[j] ) <= 1e-9*vFreq[i] ) ) ) return "the list #FREQ has equal or not positive frequencies";
		if( !Tones( vT, vV, dTmax ) ) return "the signal is not a sum of the tones of #FREQ up to the end of the calculation (a pulse)";
		if( ( nForce != 1 )&&( dTsettle*MinStep() < TMC_MUX_MINPERIODS ) ) return TimeText( TMC_MUX_MINPERIODS/MinStep(), dTsettle, true );
		bOn = true;
		return "";
	}

	/// @brief Текст «времени мало».
	static std::string TimeText( double dNeed, double dHave, bool bAtLeast )
	{
		char sz[160];
		snprintf( sz, sizeof(sz), "it needs %s%.4g ns to settle and there are %.4g ns before the window of the S-matrix", bAtLeast ? "more than " : "", dNeed*1e9, dHave*1e9 );
		return sz;
	}

private:
	/// Во второй половине счёта вся энергия сигнала приходится на тоны набора (у импульса там ничего нет).
	bool Tones( const std::vector<double> &vT, const std::vector<double> &vV, double dTmax ) const
	{
		size_t n = vT.size(), k0 = 0, N = vFreq.size(), i, k;
		if( ( n < 16 )||( vT[n-1] < 0.98*dTmax ) ) return false;
		while( ( k0 < n )&&( vT[k0] < 0.5*vT[n-1] ) ) k0++;
		double dF = 0.0, dW = vT[n-1] - vT[k0], dAll = 0.0, dSum = 0.0, dPeak = 0.0;
		for( i = 0; i < N; i++ ) if( vFreq[i] > dF ) dF = vFreq[i];
		for( k = 0; k < k0; k++ ) if( fabs( vV[k] ) > dPeak ) dPeak = fabs( vV[k] );
		size_t nStep = (size_t)( ( n - 1 - k0 )/( dW*dF*8.0 ) );		// 8 отсчётов на период высшей частоты
		if( nStep < 1 ) nStep = 1;
		std::vector<double> vC( N, 0.0 ), vS( N, 0.0 );
		double dNorm = 0.0;
		for( k = k0; k < n; k += nStep )
		{
			double w = 0.5 - 0.5*cos( 2.0*TMC_MUX_PI*( vT[k] - vT[k0] )/dW );
			dNorm += w;
			dAll += w*vV[k]*vV[k];
			for( i = 0; i < N; i++ )
			{
				double f = 2.0*TMC_MUX_PI*vFreq[i]*vT[k];
				vC[i] += w*vV[k]*cos( f );
				vS[i] += w*vV[k]*sin( f );
			};
		};
		dAll /= dNorm;
		if( sqrt( dAll ) < 1e-2*dPeak ) return false;
		if( dW*MinStep() < 0.5*TMC_MUX_MINPERIODS ) return true;		// тоны не разделить; такому счёту времени всё равно мало
		for( i = 0; i < N; i++ ) dSum += 2.0*( vC[i]*vC[i] + vS[i]*vS[i] )/dNorm/dNorm;
		return fabs( dSum/dAll - 1.0 ) < 0.05;
	}
};

/// @brief Ветви среды одного узла порта, приведённые к половине ячейки (узел стоит на краю среды).
///
/// Y1..Y4 — коэффициенты полного узла ядра X (в ядре H только шлейф Y1 = dYInput).
struct TmcMuxMedium
{
	double Y1, Y2, Y3, Y4;
	TmcMuxMedium( double y1 = 0.0, double y2 = 0.0, double y3 = 0.0, double y4 = -2.0 ) : Y1( y1 ), Y2( y2 ), Y3( y3 ), Y4( y4 ) {}

	/// @brief Согласованная проводимость полубесконечного волновода с этой средой, y0 = sin(alpha)/sin(theta).
	/// @param[in]  dTheta  набег фазы за подтакт, w*tau
	/// @param[in]  dCosB   cos(pi*m/N) — поперечный набег (1 — волна без вариации поперёк)
	/// @param[out] dY      проводимость
	/// @return false — волна на этой частоте не распространяется.
	bool Y0( double dTheta, double dCosB, double &dY ) const
	{
		double c = cos( dTheta ), t = tan( dTheta/2.0 ), s = sin( dTheta );
		double dCosA = 2.0*c + 0.5*( fabs( Y1 )*c - Y1 ) - dCosB;
		if( Y3 != 0.0 ) dCosA += 0.5*s/( L()*t - 1.0/( C()*t ) );	// последовательный контур: j*s*Y = s/X
		if( !( ( dCosA > -1.0 )&&( dCosA < 1.0 ) ) ) return false;
		dY = sqrt( 1.0 - dCosA*dCosA )/s;
		return true;
	}
	/// @brief То же для любой частоты: ниже отсечки проводимость мнимая.
	std::complex<double> Y0c( double dTheta, double dCosB ) const
	{
		double c = cos( dTheta ), t = tan( dTheta/2.0 ), s = sin( dTheta );
		double dCosA = 2.0*c + 0.5*( fabs( Y1 )*c - Y1 ) - dCosB;
		if( Y3 != 0.0 ) dCosA += 0.5*s/( L()*t - 1.0/( C()*t ) );
		if( fabs( dCosA ) <= 1.0 ) return sqrt( 1.0 - dCosA*dCosA )/s;
		return std::complex<double>( 0.0, ( dCosA > 1.0 ? -1.0 : 1.0 )*sqrt( dCosA*dCosA - 1.0 )/s );
	}
	double L( void ) const { return ( 2.0 + Y4 )/( 2.0*Y3 ); }
	double C( void ) const { return 2.0*Y3/( 2.0 - Y4 ); }
};

/// @brief Мультиплексор одного порта: цепи каналов и их состояния во всех узлах апертуры.
class TmcMuxPort
{
public:
	TmcMuxPort() : bOn( false ) {}
	bool IsOn( void ) const { return bOn; }
	void Clear( void ) { *this = TmcMuxPort(); }
	const TmcMuxKey &Key( void ) const { return cKey; }
	size_t GetN( void ) const { return cKey.vFreq.size(); }

	/// @brief Строит каналы порта.
	/// @param[in] key    частоты и добротности
	/// @param[in] dTau   подтакт, с;  dDelta — шаг сетки, м
	/// @param[in] vY     y0(f_i) порта
	/// @param[in] bCtrlMean  true — нагрузка контроля равна среднему y_i (ядро X), false — dYc
	/// @param[in] dYc    y0 на средней частоте набора (ядро H)
	/// @param[in] vShape профиль волны порта (без нормировки) по узлам
	/// @param[in] vMed   среда порта по узлам
	void Build( const TmcMuxKey &key, double dTau, double dDelta, const std::vector<double> &vY, bool bCtrlMean, double dYc,
		const std::vector<double> &vShape, const std::vector<TmcMuxMedium> &vMed )
	{
		Clear();
		cKey = key;
		size_t N = key.vFreq.size(), i, j;
		nNode = vShape.size();
		vYi = vY;
		std::vector<double> t( N );
		double dMin = 0.0;
		for( i = 0; i < N; i++ )
		{
			t[i] = tan( TMC_MUX_PI*key.vFreq[i]*dTau );
			for( j = 0; j < i; j++ )
			{
				double d = fabs( key.vFreq[i] - key.vFreq[j] );
				if( ( dMin == 0.0 )||( d < dMin ) ) dMin = d;
			};
		};
		std::vector<double> vQn( N );
		for( j = 0; j < N; j++ ) vQn[j] = key.dKn*key.vFreq[j]/key.Step( j );
		dQn1 = *std::min_element( vQn.begin(), vQn.end() );
		dQn2 = *std::max_element( vQn.begin(), vQn.end() );
		dGc = 0.0;
		if( bCtrlMean ) for( i = 0; i < N; i++ ) dGc += vY[i]/N;
		else dGc = dYc;

		vCh.resize( N + 1 );
		vShift.resize( N );
		for( i = 0; i <= N; i++ )
		{
			Channel &c = vCh[i];
			double y = ( i < N ) ? vY[i] : dGc, X = 0.0;
			c.bPass = ( i < N );
			c.dR = 1.0/y;
			for( j = 0; j < N; j++ )
			{
				if( j == i ) continue;
				double b = vQn[j]*y, C1 = b/t[j], G1 = b*t[j];		// контур: C и 1/L
				c.vC.push_back( C1 );
				c.vG.push_back( G1 );
				c.dR += 1.0/( C1 + G1 );
				if( i < N ) X -= 1.0/( C1*t[i] - G1/t[i] );
			};
			if( c.bPass )
			{
				double s = -X*y/key.dQ, r = 0.5*t[i]*( -s + sqrt( s*s + 4.0 ) );
				vShift[i] = r/t[i];
				c.dL = key.dQ/( y*r );
				c.dInvC = key.dQ*r/y;
				c.dR += c.dL + c.dInvC;
			};
			c.dG = 1.0/c.dR;
			c.vaL.assign( nNode, 0.0 );
			c.vaC.assign( nNode, 0.0 );
			c.vTC.assign( nNode*c.vC.size(), 0.0 );
			c.vTL.assign( nNode*c.vC.size(), 0.0 );
		};

		// Профили: мощность волны единичной амплитуды одинакова на всех частотах, rY_i = f/sqrt(y_i*Delta^2*sum(f^2)).
		double dS = 0.0;
		for( i = 0; i < nNode; i++ ) dS += vShape[i]*vShape[i];
		vRY.assign( N, std::vector<double>( nNode ) );
		for( j = 0; j < N; j++ )
			for( i = 0; i < nNode; i++ ) vRY[j][i] = vShape[i]/sqrt( vY[j]*dDelta*dDelta*dS );
		vProj.resize( N );
		for( j = 0; j < N; j++ ) vProj[j] = dDelta*dDelta;		// 1/( y_j*sum(rY_j^2) )
		dD2 = dDelta*dDelta;

		// Среда порта — половина ветвей узла.
		vM = vMed;
		vML.assign( nNode, 0.0 );
		vMC.assign( nNode, 0.0 );
		vA.resize( nNode );
		vGt.resize( nNode );
		double dGch = 0.0;
		for( i = 0; i <= N; i++ ) dGch += vCh[i].dG;
		for( i = 0; i < nNode; i++ )
		{
			vA[i] = 1.0 + fabs( vM[i].Y1 )/4.0;
			vGt[i] = dGch + vM[i].Y2/2.0;
			if( vM[i].Y3 != 0.0 ) vGt[i] += 0.5/( vM[i].L() + 1.0/vM[i].C() );
		};
		vJ1.assign( nNode, 0.0 );
		vJ2.assign( nNode, 0.0 );
		vE.assign( N + 1, 0.0 );
		vI.assign( N + 1, 0.0 );
		dIn = 0.0;
		vBt.assign( N, 0.0 );

		// Окно поканального отчёта: 4 периода наименьшей разности частот.
		double dW = 4.0/( ( dMin > 0.0 ) ? dMin : key.vFreq[0]/20.0 );
		nWin = (long long)( dW/dTau + 0.5 );
		if( nWin < 16 ) nWin = 16;
		nIn = 0;
		dTauS = dTau;
		vCa.assign( 4*N, 0.0 );
		dPc = 0.0;
		bOn = true;
	}

	/// @brief Начинает подтакт: dA — сигнал файла, bOpen — t в окне Tmin..Tmax порта. @return падающая волна порта.
	double Begin( double dA, bool bOpen )
	{
		dIn = bOpen ? dA : 0.0;
		vBt.assign( GetN(), 0.0 );
		dPcNow = 0.0;
		return dIn;
	}

	/// @brief Время установления построенного порта, нагруженного на согласованный волновод, с.
	///
	/// Отклик во времени — обратное БПФ двух частотных характеристик: излучения порта (все генераторы включены одним
	/// сигналом) и отражения. Остаток после включения тона f_k: e(t) = max_k |int_t^inf h(t')*exp(-j*2*pi*f_k*t') dt'|.
	/// @param[in] m среда порта;  dCosB — поперечный набег волны порта;  dTol — допустимый остаток
	/// @return время, после которого e(t) < dTol; если за 100 периодов шага частот порт не установился — эти 100 периодов.
	double SettleTime( const TmcMuxMedium &m, double dCosB, double dTol ) const
	{
		typedef std::complex<double> cplx;
		const std::vector<double> &F = cKey.vFreq;
		size_t N = F.size(), i, j, k, M = 1;
		double d = cKey.MinStep(), f1 = *std::min_element( F.begin(), F.end() ), f2 = *std::max_element( F.begin(), F.end() );
		double dT = 100.0/d, df = 0.5/dT, g = (std::max)( 3.0*d, 0.12*( f2 - f1 ) ), lo = (std::max)( f1 - g, 0.02*f1 ), hi = f2 + g;
		size_t n = (size_t)( ( hi - lo )/df );
		while( M < 2*n ) M *= 2;
		std::vector<double> t( N ), q( N );
		for( j = 0; j < N; j++ ) { t[j] = tan( TMC_MUX_PI*F[j]*dTauS ); q[j] = cKey.dKn*F[j]/cKey.Step( j ); };
		std::vector<cplx> H[2];
		H[0].assign( M, cplx( 0.0 ) );
		H[1].assign( M, cplx( 0.0 ) );
		std::vector<cplx> T( N );
		for( k = 0; k < n; k++ )
		{
			double f = lo + ( k + 0.5 )*df, x = tan( TMC_MUX_PI*f*dTauS );
			// Контур f_j канала с нагрузкой 1/y: Z = T_j/y, одинаковый T_j у всех каналов.
			cplx S( 0.0 ), Yc( 0.0 );
			for( j = 0; j < N; j++ )
			{
				double u = x/t[j] - t[j]/x;
				if( fabs( u ) < 1e-10 ) u = 1e-10;
				T[j] = 1.0/cplx( 0.0, q[j]*u );
				S += T[j];
			};
			for( i = 0; i < N; i++ )
			{
				cplx R( 0.0 );
				if( std::abs( T[i] ) > 1e6 ) { for( j = 0; j < N; j++ ) if( j != i ) R += T[j]; }
				else R = S - T[i];
				Yc += 1.0/( ( 1.0 + R )/vYi[i] + cplx( 0.0, vCh[i].dL*x - vCh[i].dInvC/x ) );
			};
			cplx Yk = dGc/( 1.0 + S ), y0 = m.Y0c( 2.0*TMC_MUX_PI*f*dTauS, dCosB );
			double e = (std::min)( 1.25*(std::min)( ( f - lo )/( f1 - lo ), ( hi - f )/( hi - f2 ) ), 1.0 ), w = sin( 0.5*TMC_MUX_PI*e );
			w *= w;
			H[0][k] = 2.0*w*Yc/( Yc + Yk + y0 );
			H[1][k] = w*( y0 - Yc - Yk )/( Yc + Yk + y0 );
		};
		double dt = 1.0/( M*df ), dSettle = 0.0;
		for( int h = 0; h < 2; h++ )
		{
			Fft( H[h] );
			for( size_t kk = 0; kk < (std::min)( N, (size_t)9 ); kk++ )
			{
				double fk = F[ ( N <= 9 ) ? kk : kk*( N - 1 )/8 ];
				cplx s( 0.0 );
				for( i = M/2; i-- > 0; )
				{
					double a = 2.0*TMC_MUX_PI*( lo + 0.5*df - fk )*( i*dt );
					s += H[h][i]*cplx( cos( a ), sin( a ) )/(double)M;
					if( std::abs( s ) >= dTol ) { dSettle = (std::max)( dSettle, i*dt ); break; };
				};
			};
		};
		return dSettle;
	}

	/// @brief Новое напряжение узла k. dSum — сумма линий U^(tau-1) с весами половины ячейки, dU1 = U^(tau-1), dU2 = U^(tau-2).
	double Node( size_t k, double dSum, double dU1, double dU2 )
	{
		size_t N = GetN(), i, j;
		double H = 0.0;
		for( i = 0; i <= N; i++ )
		{
			Channel &c = vCh[i];
			size_t m = c.vC.size(), q = k*m;
			double E = c.bPass ? ( c.vaC[k] - c.vaL[k] ) : 0.0;
			for( j = 0; j < m; j++ ) E += ( c.vTC[q+j] - c.vTL[q+j] )/( c.vC[j] + c.vG[j] );
			if( i < N ) E += 2.0*vRY[i][k]*dIn;
			vE[i] = E;
			H -= E*c.dG;
		};
		const TmcMuxMedium &m1 = vM[k];
		double dGm = 0.0;
		if( m1.Y3 != 0.0 )
		{
			dGm = 0.5/( m1.L() + 1.0/m1.C() );
			H -= dGm*( vMC[k] - vML[k] );
		};
		double S = dSum + 0.5*m1.Y1*dU1;
		double U = ( S - vA[k]*dU2 - 0.5*( H - vJ2[k] ) )/( vA[k] + 0.5*vGt[k] );
		for( i = 0; i <= N; i++ )
		{
			Channel &c = vCh[i];
			size_t m = c.vC.size(), q = k*m;
			double I = ( U - vE[i] )*c.dG;
			if( c.bPass )
			{
				// V на L и C этого подтакта; источник следующего: L*I + V и V + I/C.
				double VL = c.dL*I - c.vaL[k], VC = c.dInvC*I + c.vaC[k];
				c.vaL[k] = c.dL*I + VL;
				c.vaC[k] = VC + c.dInvC*I;
				vBt[i] += vRY[i][k]*I;
			}
			else dPcNow += I*I*dPcScale();
			for( j = 0; j < m; j++ )
			{
				double V = ( I + c.vTC[q+j] - c.vTL[q+j] )/( c.vC[j] + c.vG[j] );
				c.vTC[q+j] = 2.0*c.vC[j]*V - c.vTC[q+j];
				c.vTL[q+j] = 2.0*c.vG[j]*V + c.vTL[q+j];
			};
		};
		if( m1.Y3 != 0.0 )
		{
			double I = dGm*( U - vMC[k] + vML[k] ), L2 = 2.0*m1.L(), D2 = 2.0/m1.C();
			double VL = L2*I - vML[k], VC = D2*I + vMC[k];
			vML[k] = L2*I + VL;
			vMC[k] = VC + D2*I;
		};
		double J = vGt[k]*U + H;
		vJ2[k] = vJ1[k];
		vJ1[k] = J;
		return U;
	}

	/// @brief Заканчивает подтакт. @return отражённая волна порта (в .t вместе с суммарной падающей).
	/// @param[in] dUp что вернула Begin; t — время; @param[out] sLine — строка файла .mux, если закончилось окно.
	double End( double dUp, double t, int nBlock, std::string &sLine )
	{
		size_t N = GetN(), i;
		double dUo = dUp;
		sLine.clear();
		double w = 1.0 - cos( 2.0*TMC_MUX_PI*( nIn + 0.5 )/(double)nWin );		// окно Ханна, среднее 1
		for( i = 0; i < N; i++ )
		{
			double b = vBt[i]*vProj[i] + dIn;
			dUo += vBt[i]*vProj[i];
			double c = w*cos( 2.0*TMC_MUX_PI*cKey.vFreq[i]*t )*2.0/nWin, s = w*sin( 2.0*TMC_MUX_PI*cKey.vFreq[i]*t )*2.0/nWin;
			vCa[4*i]   += dIn*c; vCa[4*i+1] -= dIn*s;
			vCa[4*i+2] += b*c;      vCa[4*i+3] -= b*s;
		};
		dPc += dPcNow/nWin;
		if( ++nIn >= nWin )
		{
			char sz[256];
			for( i = 0; i < N; i++ )
			{
				snprintf( sz, sizeof(sz), "%.6e %d %.10lg %.12e %.12e %.12e %.12e %.4e\n", t, nBlock, cKey.vFreq[i],
					vCa[4*i], vCa[4*i+1], vCa[4*i+2], vCa[4*i+3], dPc );
				sLine += sz;
			};
			vWin.push_back( vCa );
			if( vWin.size() > 3 ) vWin.erase( vWin.begin() );
			vCa.assign( 4*N, 0.0 );
			dPc = 0.0;
			nIn = 0;
		};
		return dUo;
	}

	/// @brief Амплитуда падающей волны тона i в последнем законченном окне.
	double GetIn( size_t i ) const { return vWin.empty() ? 0.0 : std::hypot( vWin.back()[4*i], vWin.back()[4*i+1] ); }

	/// @brief Насколько отражённая волна тона i ещё изменится: по трём последним окнам, как у геометрической прогрессии.
	/// @return 0, если законченных окон меньше трёх: судить не по чему.
	double GetRest( size_t i ) const
	{
		if( vWin.size() < 3 ) return 0.0;
		double d1 = std::hypot( vWin[1][4*i+2] - vWin[0][4*i+2], vWin[1][4*i+3] - vWin[0][4*i+3] );
		double d2 = std::hypot( vWin[2][4*i+2] - vWin[1][4*i+2], vWin[2][4*i+3] - vWin[1][4*i+3] );
		double q = ( d1 > 0.0 ) ? (std::min)( d2/d1, 0.9 ) : 0.0;
		return d2*q/( 1.0 - q );
	}

	/// @brief Описание каналов порта для заголовка файла .mux.
	std::string Describe( int nBlock ) const
	{
		char sz[256];
		std::string s;
		snprintf( sz, sizeof(sz), "# port %d: channels %d + control, Q %.6g, Qn %.4g...%.4g, control load %.10g\n", nBlock, (int)GetN(), cKey.dQ, dQn1, dQn2, dGc );
		s = sz;
		for( size_t i = 0; i < GetN(); i++ )
		{
			snprintf( sz, sizeof(sz), "#   f %.10g Hz  y0 %.12g  pass resonance shift r/t %.9g\n", cKey.vFreq[i], vYi[i], vShift[i] );
			s += sz;
		};
		return s;
	}

private:
	/// Обратное БПФ на месте без множителя 1/M; длина — степень двойки.
	static void Fft( std::vector< std::complex<double> > &a )
	{
		size_t n = a.size(), i, j, k, m;
		for( i = 1, j = 0; i < n; i++ )
		{
			for( m = n >> 1; j & m; m >>= 1 ) j ^= m;
			j ^= m;
			if( i < j ) std::swap( a[i], a[j] );
		};
		std::vector< std::complex<double> > w( n/2 );
		for( i = 0; i < n/2; i++ ) w[i] = std::polar( 1.0, 2.0*TMC_MUX_PI*i/(double)n );
		for( m = 2; m <= n; m *= 2 )
			for( i = 0; i < n; i += m )
				for( k = 0; k < m/2; k++ )
				{
					std::complex<double> u = a[i+k], v = a[i+k+m/2]*w[ k*( n/m ) ];
					a[i+k] = u + v;
					a[i+k+m/2] = u - v;
				};
	}

	struct Channel
	{
		bool bPass;						// есть пропускающее звено и генератор
		double dL, dInvC;				// пропускающее звено
		double dR, dG;					// полное сопротивление цепи для нового тока и обратное ему
		std::vector<double> vC, vG;		// заграждающие контуры: C и 1/L
		std::vector<double> vaL, vaC;	// состояния пропускающего звена по узлам
		std::vector<double> vTC, vTL;	// состояния контуров, узел*контур
		Channel() : bPass( false ), dL( 0.0 ), dInvC( 0.0 ), dR( 0.0 ), dG( 0.0 ) {}
	};
	double dPcScale( void ) const { return dD2/dGc; }

	bool bOn;
	TmcMuxKey cKey;
	size_t nNode;
	double dQn1, dQn2, dGc, dD2, dTauS;
	std::vector<double> vYi, vShift, vProj;
	std::vector<Channel> vCh;
	std::vector< std::vector<double> > vRY;		// профили каналов
	std::vector<TmcMuxMedium> vM;
	std::vector<double> vML, vMC, vA, vGt;		// ветвь L-C среды, A узла, проводимость узла для нового U
	std::vector<double> vJ1, vJ2;				// J подтакта tau-1 и tau-2
	std::vector<double> vE, vI, vBt, vCa;
	std::vector< std::vector<double> > vWin;	// суммы трёх последних законченных окон
	double dIn, dPc, dPcNow;
	long long nWin, nIn;
};

#endif

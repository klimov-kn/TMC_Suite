// c2DArray.h: interface for the c2DArray class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_C2DARRAY_H__15B05DDC_FBD2_4046_87E5_F234F2BA20BF__INCLUDED_)
#define AFX_C2DARRAY_H__15B05DDC_FBD2_4046_87E5_F234F2BA20BF__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "cIzl.h"
#include "windows.h"
#include <atomic>
#include <vector>

#define TMC_C2DARRAY_MAX_STRING 1000

/// @brief Излучатель, подготовленный к сумме полей: всё, что не зависит от направления, посчитано один раз.
struct TmcDnEmitter
{
	double dAmplituda;	///< амплитуда A
	double dFaza;		///< фаза, радианы
	double dKr;			///< 2*pi*F*r (на скорость света делится в сумме)
	double dAlfa;		///< полярный угол излучателя, радианы
	double dFimin;		///< начало сектора, приведённое к 0..2*pi
	double dWidth;		///< ширина сектора, радианы
	int nType;			///< вид ДН: `TMC_IZL_DIRPATTYPE_*`
	BOOL bFull;			///< TRUE — излучает во все стороны, сектор не проверяется
};

/// а окно прогресса из главного потока только читает `iN` и `GetnIzl()`. Направления одной ДН
/// считаются в нескольких потоках (`nThreads`); числа от их количества не зависят.
class c2DArray  
{
public:
	BOOL bIsReduceElMagnAnalysis;
	BOOL IsCalculateKip( void );
	/// Сколько точек сетки углов уже посчитано (0..`nAngle`); окно прогресса показывает `100*iN/nAngle` процентов.
	std::atomic<int> iN;
	/// Число потоков счёта ДН: 0 — по процессору (два ядра остаются окну и другим программам), 1 — без потоков.
	inline static int nThreads = 0;
	double GetdMax( void );
	double GetdFreqGHz( void );
	void SaveDeviationDirectionalPattern( char *pszFileName );
	void GetIzl( int i, double *dXmm, double *dYmm, double *dAmpl, double *dFazaDegree);
	void SaveData( char *pszFile );
	void CopyIzlSector( c2DArray &cSource, int i );	// A-31: sektor i diagramma izluchatelya i iz cSource
	void MakeDeviation( char *szSourceFile, char *szDistinationFile, double dXmm, double dYmm, double dAmplProcent, double dFazaDegree );
	void SetdFrequence( double dFrequenceGHz );
	void SetszOneExpression( char *ch );
	void SetIzl( int i, double dXcoord_mm, double dYcoord_mm, double dAmplitud, double dFaza_gradus );
	void OptimizationInit( char *szFileRequiDirPat, int nIzl1 );
	void ReadData( char *szFileName1 );
	char * GetOneExpression( void );
	int GetnIzl( void );
	double GetKnd_dB( void );
	double GetKnd( void );
	double GetKip_dB( void );
	double GetKip( void );
	void ResizeAngle( double dAngleMin, double dAngleMax );
	double GetdAmplitudeDiagrNapr( int i );
	/// @brief Возвращает фазу ДН arg F в точке `i` сетки углов; данные не меняет.
	/// @return Фаза, радианы, [-pi, pi], относительно начала координат файла `.DAT`; 0 — неверный номер или ошибка.
	double GetdFazaDiagrNapr( int i );
	double GetdAngle( int i );
	void CalculateDiagrNapr( char *szInputFileName, char *szOutputFileName );
	BOOL IsError( void );
	int  GetnAngle( void );
	char  *GetError( void );
	void DeleteData( void );
	c2DArray();
	virtual ~c2DArray();

private:
	FILETIME LastWriteTime( char *szFileName );
	void ReadDataFromTempFile( void );
	BOOL IsDirectPatSaveInFile( void );
	/// Вторая строка подписи — КНД и излучённая мощность (N > 400): при повторном открытии они не считаются.
	void WriteTemporaryFile( void );
	BOOL bIsInitialData;
	double GetRnd(double dMedium, double dDelta);
	int nPointForNormir;
	char szOneExpression[TMC_C2DARRAY_MAX_STRING];
	double dKnd;
	double dKip;
	BOOL IsNormirovka;
	void NormirovkaDiagrNapr( void );
	/// @brief Готовит излучатели к сумме (`vEmitter`): расстояние, полярный угол и сектор — один раз, а не на каждое направление.
	void PrepareEmitter( void );
	/// @brief Поле решётки в направлении `dAngle`: сумма A_i(phi)*exp(j*(phi_i + k*r_i*cos(phi - alpha_i))).
	/// A_i(phi) — амплитуда излучателя с его ДН и сектором (как `cIzl::GetdAmplituda(phi)`),
	/// Порядок сложения — порядок излучателей в файле. Данные объекта не меняет, вызывается из нескольких потоков.
	/// @param[in]  dAngle  направление, радианы
	/// @param[out] pdReal  Re F (без общей ДН элемента)
	/// @param[out] pdImage Im F
	void CalculateField( double dAngle, double *pdReal, double *pdImage ) const;
	/// @brief Как `CalculateField`, но для опорной решётки КИП: амплитуды 1, фазы 0, без ДН и секторов излучателей.
	void CalculateField_ForKip( double dAngle, double *pdReal, double *pdImage ) const;
	/// @brief Сколько потоков дать циклу из `n` направлений.
	/// @return 1 — счёт короткий или ДН излучателя задана произвольным выражением (библиотека выражений одна на программу).
	int GetnThreads( int n ) const;
	/// Излучатели, подготовленные `PrepareEmitter`; живут только во время расчёта.
	std::vector<TmcDnEmitter> vEmitter;
	/// КНД, прочитанный из подписи кэша, разы; 0 — ДН не из кэша или подпись прежней версии (без КНД).
	double dKndCache;
	/// Излучённая мощность, прочитанная из подписи кэша.
	double dPowerCache;
	void DeleteAngle( void );
	void InitAngle( void );
	void CalculateDiagrNapr( void );
	void WriteData( char *szFileName1 );
	void InitData( void );
	void WriteData( void );
	void ReadData( void );
	char szFileNameTemp[TMC_C2DARRAY_MAX_STRING];
	char szFileName[TMC_C2DARRAY_MAX_STRING];
	char szFileNameOut[TMC_C2DARRAY_MAX_STRING];
	char szError[TMC_C2DARRAY_MAX_STRING];
	double dMax;
	int nMaxTemporary;
	int nAngle;
	double *pdAngle;
	double *pdRealDN;
	double *pdRequiredDN;
	double *pdImageDN;
	double dFreq;
	BOOL bIsError;
	int    nIzl;
	cIzl *pcIzl;
};

#endif // !defined(AFX_C2DARRAY_H__15B05DDC_FBD2_4046_87E5_F234F2BA20BF__INCLUDED_)

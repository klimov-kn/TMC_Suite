// FieldIntegrated.h: interface for the CFieldIntegrated class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_FIELDINTEGRATED_H__C0B2DF6A_836F_4331_9C70_3DB935CE0EA1__INCLUDED_)
#define AFX_FIELDINTEGRATED_H__C0B2DF6A_836F_4331_9C70_3DB935CE0EA1__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include <TmcLibError.h>
#include <TmcRTH_IndanParam.h>

#include <vector>


class CFieldIntegrated  
{
public:
	/// @brief Отодвигает контур от слоёв `ABSORBER_IDEAL`: внутри слоя поле затухает, диаграмма по нему неверна.
	/// @param[in] n   отступ от левого, правого, нижнего и верхнего края сетки, узлов (10 — обычный контур)
	/// @param[in] nX1, nY1  размер сетки
	/// @param[in] dX, dY, d  узел (0, 0) и шаг сетки, м
	void SetPatternMargin( const int n[4], int nX1, int nY1, double dX, double dY, double d );
	void ExportToDirectionalPattern( CTmcRTH_IndanParam &cParam1 );
	CString GetcsDirectPatternFile( void );
	BOOL bIsItegratedInMemory( void );
	void SetIntegrateInMemory( void );
	void Integrate( double dTCurrent1, int nTCurrent1, _real *prUNode1 );
	void SetNodeStep( int nStep );
	BOOL IsFullPath( void );
	void AddPath( CString csPath );
	CTmcLibError& GetError( void );
	CString GetErrorMessage( void );
	BOOL IsError( void );
	void InitAllFile( int nX1, int nY1, double dDelta1, double dXmin1, double dYmin1, CTmcRTH_IndanParam& cParam1, double dT1  );
	BOOL bIsFieldDistr( void );
	BOOL IsWindowOpen( void ) { return bIsBeginIntegreted; }	// A-14: okno DN nachato, no ne zakoncheno
	void SetTmin( double dTmin1 );
	double GetTmin( void );
	void SetTmax( double dTmax1 );
	double GetTmax( void );
	/// Конец окна, как он записан в задании (до округления до целого числа периодов FREQ), с; 0 — не задан.
	double dTmaxTask = 0.0;
	void SetFreq( double dF );
	void SetFile(char* szFile_ft);
	void SetnXnY( int nX1, int nY1 );
	void SetnY( int nY1 );
	void SetnX( int nX1 );
	CFieldIntegrated& operator=( CFieldIntegrated& cFieldIntegr );
	void SetFile( CString csFile_ft, int nX1, int nY1 );
	void SetFile( CString csFile_ft );
	void DeleteData( void );
	CFieldIntegrated();
	virtual ~CFieldIntegrated();

private:
	void ReadAmplitudaAndFazaEzMInit( void );
	void ExportToDirectionalPattern( void );
	void AddDirectionalPatternFileOneEmitter(double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy, double &dFimin, double &dFimax);
	void ReadAmplitudaAndFazaEz(double x, double y, double &aEz, double &fEz);
	void AddDirectionalPatternFileYmax( double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy );
	void AddDirectionalPatternFileYmin( double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy );
	void AddDirectionalPatternFileXmax( double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy );
	void AddDirectionalPatternFileXmin( double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy );
	void ReadAmplitudaAndFazaY( double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy );
	void ReadAmplitudaAndFazaX( double &x, double &y, double &aEz, double &fEz, double &aHx, double &fHx, double &aHy, double &fHy );
	void AddDirectionalPatternFileYmax( void );
	void AddDirectionalPatternFileYmin( void );
	void AddDirectionalPatternFileXmax( void );
	void AddDirectionalPatternFileXmin( void );
	int GetNumberOfEmittersAlongY( void );
	/// @return `(dDirPatXmax - dDirPatXmin)/Delta`, округлённое до целого; 0 при ошибке.
	int GetNumberOfEmittersAlongX( void );
	void MakeDirectionalPatternFileZagolovok( void );
	BOOL IsDirectionalPatternDataCorrect( void );
	void MakeDirectionalPatternFile( void );
	void SetDirectionalPatternParamDefault( void );
	void ReadParamFrom1File( FILE *pfDataA, int &nTCurrentA, int &nAccuracyA, int &nXA, int &nYA, double &dTCurrentA, double &dDeltaA, double &dXminA, double &dYminA, double &dLongUnitA, double &dTimeUnitA, CString &csLongUnitA, CString &csTimeUnitA );
	void ReadParamFromFile( void );
	void MakeFileAmplitudeAndFazaFromMemory( void );
	void IntegrateInMemory( _real* prUNode1, _real rCosCurrent, _real rSinCurrent);
	_real* prSin;
	_real* prCos;
	BOOL bIsIntegretedInMemory;
	void MakeFileAmplitudeAndFaza( void );
	BOOL bIsBeginIntegreted;
	void Integrate(CString csFileName, _real *prUNode1, _real r1);
	int nTCurrent;
	double dT;
	double dTCurrent;
	_real *prAmp;
	_real *prFaz;
	double dDelta;
	double dDirPatXmin;
	double dDirPatXmax;
	double dDirPatYmin;
	double dDirPatYmax;
	double dXmin;
	double dYmin;
	CTmcRTH_IndanParam cParam;
	void InitFile(CString csFileName );
	BOOL bIsFieldDistribution;
	int nEmitterInFile;
	int nY;
	int nX;

//  ---- border-only accumulation // BORDER ----------------------------
//  A directional pattern is built from a contour, not from the whole area,
//  so on a huge grid there is no reason to keep four arrays per node.
//  In border mode only four strips (3 nodes thick) around the contour are
//  kept; BorderSlot() maps a grid node to its place inside them, or -1.
public:
	BOOL IsBorderOnly( void ) { return bBorderOnly; }
	TmcIdx GetBorderSize( void ) { return nBorderSize; }
	void   SetBorderModeIfNeeded( double dFreeBytes );
	void   MakeAmpFazFromMemory( void );

//  ---- several frequencies at once // BORDER ----------------------
//  A wide-band run carries many tones; the pattern is wanted for each
//  of them. One pair of quadratures per frequency is kept, which is
//  affordable exactly because only the border strips are stored.
	/// @param[in] csList    список частот (строка любой длины)
	void   SetFreqList( CString csList, double dFreqUnit );
	void   InitArrayForIntegrate( void );
	int    GetFreqNum( void ) { return nFreqNum; }
#define TMC_DN_MAXFREQ 99
	double dFreqList[TMC_DN_MAXFREQ];
	int    nFreqNum;
	int    nFreqCur;				// tone whose pattern is being built
	void   IntegrateInMemoryOneFreq( _real *prUNode1, _real rCosCurrent,
			_real rSinCurrent, TmcIdx iBase );
	TmcIdx BorderSlot( int ix, int iy );
	/// @brief Узлы полос в порядке их хранения: номер узла сетки `iy*nX + ix`, -1 — место не занято.
	/// По этому списку ядро читает с видеокарты только узлы контура, а не всю сетку.
	/// @return Пустой список — полос нет или они накладываются друг на друга (контур уже 6 узлов).
	const std::vector<TmcIdx>& GetBorderNodes( void ) { return vBorderNode; }
	/// @brief Число потоков накопления и записи ДН.
	/// @return Все логические процессоры, кроме 1 из каждых 8; переменная `TMC_DN_THREADS` задаёт число явно.
	static int GetThreads( void );
private:
	/// @brief Готовит накопление порциями: список узлов полос и размер порции.
	void   PrepareBorderBuffer( void );
	/// @brief Запоминает поле узлов полос на текущем подтакте; полную порцию сразу накапливает.
	void   StoreBorder( _real *prUNode1 );
	/// @brief Прибавляет накопленную порцию подтактов к квадратурам всех тонов (в нескольких потоках).
	/// Порядок сложения для каждого узла и тона тот же, что при сложении на каждом подтакте:
	/// результат совпадает бит в бит и от числа потоков не зависит.
	void   FlushBorder( void );
	/// @brief Пишет файлы `.DAT` всех тонов, каждый файл — в своём потоке.
	/// @param[in] csBase имя файла без расширения
	/// @param[in] nDig   число знаков частоты в имени
	void   ExportAllTones( const CString &csBase, int nDig );
	/// Узлы полос по местам хранения (см. `GetBorderNodes`).
	std::vector<TmcIdx> vBorderNode;
	/// Поле узлов полос за подтакты порции: подряд `nBorderSize` значений на подтакт.
	std::vector<_real> vBufU;
	/// Время подтактов порции, с.
	std::vector<double> vBufTime;
	/// Подтактов в полной порции.
	int    nBufMax;
	/// Открытый файл `.DAT`: пишется целиком за одно открытие.
	FILE  *fpDat;
	void   BorderGeometry( void );
	BOOL   bBorderOnly;
	int    nBX0, nBX1, nBY0, nBY1;	// contour rectangle widened by one node
	int    nBW;						// width of the horizontal strips
	int    nBHm;					// height of the vertical strips (middle part)
	TmcIdx nBorderSize;				// how many nodes the four strips hold

	int    nNodeStep;
	CTmcLibError cError;
	double dFreq;
	double dTmin;
	double dTmax;
	CString csFileDirectPattern;
	CString csFileSin;
	CString csFileCos;
	CString csFileFaza;
	CString csFileAmplitude;
};

#endif // !defined(AFX_FIELDINTEGRATED_H__C0B2DF6A_836F_4331_9C70_3DB935CE0EA1__INCLUDED_)

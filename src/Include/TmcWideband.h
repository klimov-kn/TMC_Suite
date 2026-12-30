#if !defined(AFX_TMCWIDEBAND_H__INCLUDED_)
#define AFX_TMCWIDEBAND_H__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000
// TmcWideband.h : header file
//
/////////////////////////////////////////////////////////////////////////////
// CTmcWideband
//
//  Wideband post-processing of a .t signal file: one kernel run that was
//  excited by a multi-frequency incident wave gives the whole S-matrix
//  sweep at once.
//
//  The class is self-contained on purpose: it does not touch CTmcSMatrix,
//  whose header is shared with TMC_DN.
//
//  What it does:
//    1. reads the header written by the kernel:
//         #TMC_GROTS_Wideband 1
//         #TMC_GROTS_Port <block> <delta,m> <aperture,m> <freq,Hz> <from file>
//                         [<plane wave> <W stub> <node stub> <B sum> <B ratio> <even>]
//       no such header (an old file) -- nothing happens, the caller keeps
//       the usual single-frequency path;
//    2. tells a pulse from a continuous multi-tone by the level of the
//       incident wave at the end of the run, and picks the matching way of
//       resolving frequencies (this must not be mixed up: using the pulse
//       way on a continuous signal drags the transient into the integral
//       and costs about 0.5 dB);
//    3. finds the frequencies that actually carry energy;
//    4. removes the port mismatch, which is what makes the result equal to
//       a frequency sweep instead of merely close to it;
//    5. appends every frequency to the .s file.
//
/////////////////////////////////////////////////////////////////////////////

#include <string>
#include <vector>

#include <Typedef.h>

/// Ќаибольшее число частот в одном файле `.s` (`FREQ_MAX_NUM - 1`) и наибольшее число портов в заголовке `.t`.
/// „астот в расчЄте может быть больше: тогда S-матрица пишетс€ част€ми, см. `CTmcWideband::SPartName`.
#define TMC_WIDEBAND_MAXFREQ	99		// FREQ_MAX_NUM - 1, see TMCLIMIT.H

class CTmcWideband
{
public:
	CTmcWideband();
	virtual ~CTmcWideband();

	//  TRUE if the kernel marked this .t as wideband
	static BOOL IsWidebandFile( CString csTFile );

	//  the whole job: .t in, .s out
	void Process( CString csTFile, CString csSFile, double dTmin1, double dTmax1 );

	BOOL IsError( void );
	CString & GetErrorMessage( void );
	CString & GetWarningMessage( void );	// B-22: "" - no warning
	int GetFreqNumber( void ) { return nFreq; }
	BOOL IsContinuous( void ) { return bContinuous; }

	//  service getters, used by the console check wbtest
	int GetPointNumber( void ) { return nPoint; }
	int GetInputNumber( void ) { return nInput; }
	double GetFreqValue( int k ) { return ( ( k >= 0 )&&( k < nFreq ) ) ? dFreq[k] : 0.0; }
	/// @brief »м€ файла `.s`, в который попадЄт частота: до 99 частот Ч само им€, больше Ч `им€_1.s`, `им€_2.s`, Е
	/// @param[in] csName заданное им€ файла `.s`
	/// @param[in] k      номер частоты с 0
	/// @param[in] nAll   число частот расчЄта
	/// @return »м€ файла дл€ этой частоты.
	static CString SPartName( CString csName, int k, int nAll );

private:
	void DeleteData( void );
	void PutErrorMessage( char *ch );

	void ReadHeader( void );
	void ReadSignals( void );
	void DetectSignalKind( void );
	void ApplyWindow( void );		// B-22: the window Tmin...Tmax, the tail of a pulse
	void FindFrequencies( void );
	void MakeAndSave( void );

	//  projection of x(t) on exp(-j*2*pi*f*t) over [t1, t2]
	void Project( double *pdX, double dF, double dT1, double dT2,
		double *pdRe, double *pdIm );
	//  joint least-squares fit of all tones (used for a continuous signal)
	BOOL FitTones( double *pdX, double dT1, double dT2, _complex *pcOut );
	//  integral over the whole run (used for a pulse)
	void Integrate( double *pdX, double dF, double *pdRe, double *pdIm );

	/// @note “олько волноводна€ волна в вакууме. ѕорт плоской волны, с параметром W или в среде считает
	///       `PortTransfer` (дефект 190, 17.12.2026); до этого поправка и дл€ них бралась по вакуумной формуле (Ѕ-22 (1)).
	double PortGamma( double dF, int nPort );
	/// @brief ѕересчЄт волн порта со средой, плоской волной или ненулевым W: `A = t11*A' + t12*B'`, `B = t21*A' + t22*B'` (дефект 190).
	/// `A'`, `B'` Ч волны, записанные €дром, `A`, `B` Ч истинные. ѕроводимость волны порта
	/// `y0 = sin(alpha)/sin(theta)` считаетс€ по среде узлов за портом (у подмагниченной плазмы Ч по (7.40)),
	/// нагрузка `y1` Ч по W порта на частоте `FREQ`, как в €дре. –азность ветвей среды узла порта и
	/// узлов канала Ч реактивна€ добавка `(X_W - X_s)/(j*sin(theta))` к нагрузке, где
	/// `X = cos(alpha) + cos(pi*Delta/b)`. Ѕез неЄ у подмагниченной плазмы и при W, не равном среде, поправка
	/// неверна даже с точной `y0`.
	/// @param[in]  dF    частота, √ц
	/// @param[in]  nPort номер порта в пор€дке строк `#TMC_GROTS_Port`
	/// @param[out] pdT   `t11, t12, t21, t22` парами Re, Im Ч 8 чисел
	/// @return TRUE Ч посчитано; FALSE Ч частота ниже отсечки порта (ошибка записана) или данных нет.
	BOOL PortTransfer( double dF, int nPort, double *pdT );
	void FixMismatch( _complex *pcCol, int nExcited, double dF );

	static BOOL SolveLinear( double *pdA, double *pdB, int n );

	CString csTFileName;
	CString csSFileName;
	CString csError;
	BOOL bIsError;
	CString csWarning;		// B-22

	BOOL bWideband;
	BOOL bContinuous;		// TRUE: multi-tone that never stops; FALSE: pulse

	int nPoint;
	int nInput;
	double *pdTime;
	double *pdUp;			// nPoint x nInput
	double *pdUo;			// nPoint x nInput
	double dTmin;
	double dTmax;
	double dFitT1;			// start of the window the frequency search settled on

	int nFreqNamed;			// how many frequencies the signal file named
	int nFreq;
	std::vector<double> dFreq;	// AN-11: any number, not 99

	//  port data from the header
	int nPort;
	int nPortBlock[TMC_WIDEBAND_MAXFREQ];
	double dPortDelta[TMC_WIDEBAND_MAXFREQ];
	double dPortAperture[TMC_WIDEBAND_MAXFREQ];
	double dPortFreq[TMC_WIDEBAND_MAXFREQ];
	/// TRUE Ч в строке порта есть среда (порт не Ђволноводный в вакуумеї), см. `PortTransfer`.
	BOOL bPortMedium[TMC_WIDEBAND_MAXFREQ];
	/// 1 Ч порт плоской волны.
	int nPortPlane[TMC_WIDEBAND_MAXFREQ];
	/// Ўлейф среды узла порта (по параметру W).
	double dPortW[TMC_WIDEBAND_MAXFREQ];
	/// —реда узлов за портом: шлейф eps или плазмы, сумма и отношение ветвей подмагничивани€.
	double dPortY[TMC_WIDEBAND_MAXFREQ][3];
	/// 1 Ч среда одинакова по всей апертуре.
	int nPortEven[TMC_WIDEBAND_MAXFREQ];
};

/////////////////////////////////////////////////////////////////////////////
#endif // !defined(AFX_TMCWIDEBAND_H__INCLUDED_)

// TmcRTH_IndanParam.h : header file
//

/////////////////////////////////////////////////////////////////////////////
// CTmcRTH_IndanParam window

#ifndef CTMCRTH_INDANPARAM_H__
#define CTMCRTH_INDANPARAM_H__

#include <typerth.h>
#include <TmcLibError.h>
#include <TmcIdx.h>	// INT64

#define CTMCRTH_LONGUNIT_ID  "LONG_UNIT "
#define CTMCRTH_LONGUNIT_m  "m"
#define CTMCRTH_LONGUNIT_Um  1.
#define CTMCRTH_LONGUNIT_cm "cm"
#define CTMCRTH_LONGUNIT_Ucm 0.01
#define CTMCRTH_LONGUNIT_mm "mm"
#define CTMCRTH_LONGUNIT_Umm 0.001

#define CTMCRTH_TIMEUNIT_ID  "TIME_UNIT "
#define CTMCRTH_TIMEUNIT_s  "s"
#define CTMCRTH_TIMEUNIT_Us  1.
#define CTMCRTH_TIMEUNIT_ms "ms"
#define CTMCRTH_TIMEUNIT_Ums 0.001
#define CTMCRTH_TIMEUNIT_mks "mks"
#define CTMCRTH_TIMEUNIT_Umks 0.000001
#define CTMCRTH_TIMEUNIT_ns "ns"
#define CTMCRTH_TIMEUNIT_Uns 0.000000001
#define CTMCRTH_TIMEUNIT_ps "ps"
#define CTMCRTH_TIMEUNIT_Ups 0.000000000001

#define CTMCRTH_ANGLEUNIT_ID  "ANGLE_UNIT "
#define CTMCRTH_ANGLEUNIT_r  "radian"
#define CTMCRTH_ANGLEUNIT_Ur  1.
#define CTMCRTH_ANGLEUNIT_gr "gradus"
#define CTMCRTH_ANGLEUNIT_Ugr (3.141592653589/180.)

#define CTMCRTH_FREQUNIT_ID  "FREQ_UNIT "
#define CTMCRTH_FREQUNIT_Hz  "Hz"
#define CTMCRTH_FREQUNIT_UHz  1.
#define CTMCRTH_FREQUNIT_kHz "kHz"
#define CTMCRTH_FREQUNIT_UkHz 1000.
#define CTMCRTH_FREQUNIT_MHz "MHz"
#define CTMCRTH_FREQUNIT_UMHz 1000000.
#define CTMCRTH_FREQUNIT_GHz "GHz"
#define CTMCRTH_FREQUNIT_UGHz 1000000000.

#define CTMCRTH_BUNIT_ID  "B_UNIT "
#define CTMCRTH_BUNIT_Tl  "Tl"
#define CTMCRTH_BUNIT_UTl  1.
#define CTMCRTH_BUNIT_mTl "mTl"
#define CTMCRTH_BUNIT_UmTl 0.001
#define CTMCRTH_BUNIT_mkTl "mkTl"
#define CTMCRTH_BUNIT_UmkTl 0.000001

#define CTMCRTH_NUNIT_ID  "N_UNIT "
#define CTMCRTH_NUNIT_m3  "m3"
#define CTMCRTH_NUNIT_Um3  1.
#define CTMCRTH_NUNIT_cm3 "cm3"
#define CTMCRTH_NUNIT_Ucm3 0.000001
#define CTMCRTH_NUNIT_mm3 "mm3"
#define CTMCRTH_NUNIT_Umm3 0.000000001

#define CTMCRTH_FREQ_ID   "FREQ "
#define CTMCRTH_DELTA_ID  "DELTA "
#define CTMCRTH_TIME_ID   "TIME "
#define CTMCRTH_XMIN_ID   "X_MIN "
#define CTMCRTH_XMAX_ID   "X_MAX "
// A-13, B-15: bits of the parameters read in the #PARM section of the step (CTmcRTH_IndanParam::nSeenInSection)
/// Бит «X_MIN прочитан в секции шага» (А-13, Б-15).
#define TMC_PARAM_SEEN_XMIN   0x001u
/// Бит «X_MAX прочитан».
#define TMC_PARAM_SEEN_XMAX   0x002u
/// Бит «Y_MIN прочитан».
#define TMC_PARAM_SEEN_YMIN   0x004u
/// Бит «Y_MAX прочитан».
#define TMC_PARAM_SEEN_YMAX   0x008u
/// Бит «DELTA прочитан».
#define TMC_PARAM_SEEN_DELTA  0x010u
/// Бит «TIME прочитан».
#define TMC_PARAM_SEEN_TIME   0x020u
/// Бит «FREQ прочитан».
#define TMC_PARAM_SEEN_FREQ   0x040u
/// Бит «HEIGHT прочитан» (необязательный, единица длины).
#define TMC_PARAM_SEEN_HEIGHT 0x080u
/// Бит «DELTA_T прочитан» (необязательный, единица времени).
#define TMC_PARAM_SEEN_DELTAT 0x100u
/// Параметры, обязательные в каждом шаге (Б-15): X_MIN, X_MAX, Y_MIN, Y_MAX, DELTA, TIME, FREQ.
#define TMC_PARAM_SEEN_REQUIRED 0x07Fu
#define CTMCRTH_YMIN_ID   "Y_MIN "
#define CTMCRTH_YMAX_ID   "Y_MAX "
#define CTMCRTH_HEIGHT_ID "HEIGHT "
#define CTMCRTH_DELTA_T_ID "DELTA_T_MECHANICAL "

void SetDeltaT( double dDeltaT1 );
void SetDeltaT( char *lpszDeltaT );

class CTmcRTH_IndanParam //: public CWnd
{
// Construction
public:
	BOOL IsnInRegion( _real x, _real y );
	BOOL IsnInRegion( TmcIdx n );	// INT64
	TmcIdx CalcnNodeGlobal( double x, double y );	// INT64
	TmcIdx CalcnNodeGlobalFM( double x, double y );	// INT64
	double CalcY( TmcIdx nNumber );	// INT64
	double CalcX( TmcIdx nNumber );	// INT64
	void GetXYMinMax( double &dXmin, double &dXmax, double &dYmin, double &dYmax );
	double dGetDelta( void );
	double dGetdT( void );
	double dGetTmin( void );
	int nGetTmax( void );
	CTmcLibError cError;
	CString csFreqUnit;
	double rFreqUnit;
	CString csLongUnit;
	double rLongUnit;
	CString csTimeUnit;
	double rTimeUnit;
	CString csAngleUnit;
	double rAngleUnit;
	CString csBUnit;
	double rBUnit;
	CString csNUnit;
	double rNUnit;
	double rDelta;
	double rFreq;
	double rHeight;
	double rt;
	double rXmin;
	double rXmax;
	double rYmin;
	double rYmax;
	double rTmin;
	double rTmax;
	int nXGrid;			// B-2: nodes on X and Y, calculated once when the borders are read (0 - not yet)
	int nYGrid;
	double rXmaxUser;	// B-2: X_MAX, Y_MAX as written in the task (rXmax, rYmax are moved to the reserve column)
	double rYmaxUser;
	/// @brief А-13, Б-15: какие параметры уже прочитаны в секции `#PARM` текущего шага (биты `TMC_PARAM_SEEN_*`).
	///
	/// Сбрасывается `BeginSection` перед каждой секцией. По нему `IsCorrectly` проверяет, что в шаге заданы
	/// все обязательные параметры (Б-15), а строки единиц — что единица стоит выше своих величин (А-13).
	unsigned nSeenInSection;	// A-13, B-15
	/// @brief А-13, Б-15: начало секции `#PARM` очередного шага — сброс `nSeenInSection`.
	void BeginSection( void ) { nSeenInSection = 0; }
	/// @brief А-13: ошибка, если величина, на которую действует единица, уже прочитана в этой секции.
	/// @param[in] csCh   строка единицы (для сообщения)
	/// @param[in] nMask  биты величин, на которые действует эта единица
	/// @param[in] pszIds названия этих величин (для сообщения)
	/// @return TRUE — порядок верный.
	BOOL CheckUnitBeforeValues( CString &csCh, unsigned nMask, const char *pszIds );
	CTmcRTH_IndanParam& operator=( CTmcRTH_IndanParam& cParam );
	double rGetLongUnit( void );
	CString csGetLongUnit( void );
	void IsCorrectly( CTmcLibError &cError1 );
	void Read( CString &csCh, CTmcLibError &cError1 );
	void DeleteData( void );
	/// @brief Сбрасывает ошибку чтения, значения остаются: проверка задания читает следующую строку.
	void ClearError( void ) { cError.Clear(); }
	CTmcRTH_IndanParam();

// Attributes
public:

// Operations
public:

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTmcRTH_IndanParam)
	//}}AFX_VIRTUAL

// Implementation
public:
	int CalcnY( void );
	int CalcnX( void );
	virtual ~CTmcRTH_IndanParam();

	// Generated message map functions
protected:
	//{{AFX_MSG(CTmcRTH_IndanParam)
		// NOTE - the ClassWizard will add and remove member functions here.
	//}}AFX_MSG
//	DECLARE_MESSAGE_MAP()
private:
	int expr_del_Blanks2( char *ch );
	int Search_1Param( CString &csBuf, char *szBuf );
	void ReadAngleUnit( CString &csCh );
	void ReadTimeUnit( CString &csCh );
	void ReadLongUnit( CString &csCh );
	void ReadFreqUnit( CString &csCh );
	void ReadTime( CString &csCh );
	void ReadFreq( CString &csCh );
	void ReadDelta( CString &csCh );
	void ReadYmax( CString &csCh );
	void ReadYmin( CString &csCh );
	void ReadXmax( CString &csCh );
	void ReadXmin( CString &csCh );
	void ReadHeight( CString &csCh );
	void ReadDeltaTMechanical( CString &csCh );
	void ReadBUnit( CString &csCh );
	void ReadNUnit( CString &csCh );
public:
	// CalcnNodeGlobal return NodeGlobal or -1, if point x,y isn't in region
	double rDeltaTMechanical;
};


#endif
/////////////////////////////////////////////////////////////////////////////

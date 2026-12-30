// TmcRTH_IndanOutput.h : header file
//

/////////////////////////////////////////////////////////////////////////////
// CTmcRTH_IndanOutput window

#ifndef CTMCRTH_INDANOUTPUT_H__
#define CTMCRTH_INDANOUTPUT_H__

#define CTMCRTH_FILEOUT_ID      "FILE "
#define CTMCRTH_TOPOLOGYOUT_ID  "TOPOLOGY"
#define CTMCRTH_FIELDSOUT_ID    "FIELDS"
#define CTMCRTH_SMATRIXOUT_ID   "SMATRIX"
#define CTMCRTH_FLDSDSTROUT_ID  "FIELD_DISTRIBUTION "
#define CTMCRTH_FLDSDSMROUT_ID  "FIELD_DISTRIBUTION_M "


#include <TmcLibError.h>
#include <FieldIntegrated.h>
#include <TmcSensor.h>

class CTmcRTH_BlockList;	// D-1


class CTmcRTH_IndanOutput //: public CWnd
{
// Construction
public:
	void AddPath( CString csPath );
	CTmcRTH_IndanOutput& operator=( CTmcRTH_IndanOutput& cOut );
	/// Датчики шага: строки `SENSOR`, `SENSOR_ARC`, `SENSOR_LINE`.
	std::vector<CTmcSensorSpec> vSensor;
	double dTmin;
	double dTmax;
	double dFreq;
	double dFreqUnit;
	double dTimeUnit;
	BOOL bOutSMatrix;
	BOOL bOutField;
	BOOL bOutField1;
	BOOL bOutFieldU;
	BOOL bOutTopology;
	BOOL bOutFieldSinchronization;
	CString csFileName;
	CString csFileNameField;
	CString csFileNameField1;
	CString csFileNameField1Mod;
	CString csFileNameField1Faz;
	CString csFileNameFieldU;
	CString csFileNameTopology;
	CString csFileNameSMatrix;
	CString csFileNameQ;
	CString csFileNameIx;
	CString csFileNameIy;
	void IsCorrectly( CTmcLibError &cError1 );
	void Read( CString &csCh, CTmcLibError &cError1 );
	void DeleteData( void );
	/// @brief Сбрасывает ошибку чтения, значения остаются: проверка задания читает следующую строку.
	void ClearError( void ) { cError.Clear(); }
	CTmcRTH_IndanOutput();

// Attributes
public:

// Operations
public:

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTmcRTH_IndanOutput)
	//}}AFX_VIRTUAL

// Implementation
public:
	CFieldIntegrated& GetFieldIntegrated( void );
	void PutSmatrix( void );
	/// @param[in] nPort число входов (или список блоков шага `pcBl`, по которому они считаются)
	int PutSmatrixZero( int nPort );
	/// @overload
	int PutSmatrixZero( CTmcRTH_BlockList *pcBl );	// D-1: zeros at the frequency of SMATRIX (1 - written, 0 - not needed, -1 - error)
	CString csSMatrixError;		// A-21: oshibka poslednego PutSmatrix ("" - net oshibki)
	CString csSMatrixWarning;	// B-22: preduprezhdenie poslednego PutSmatrix ("" - net)
	/// Файл `.s`, который записал последний `PutSmatrix`: `csFileNameSMatrix` или, если частот больше 99, `имя_1.s`.
	CString csSMatrixWritten;	// AN-11
	void SetFreqAndTimeUnit( double dFr, double dTim );
	void OnOffSoundEffects( void );
	BOOL bSoundEffect;
	void OnOffSinchronizationFieldOutput( void );
	void OnOffFieldOutput( void );
	virtual ~CTmcRTH_IndanOutput();

	// Generated message map functions
protected:
	//{{AFX_MSG(CTmcRTH_IndanOutput)
		// NOTE - the ClassWizard will add and remove member functions here.
	//}}AFX_MSG
//	DECLARE_MESSAGE_MAP()
private:
	void ReadSmatrix( CString &csCh );
	BOOL IsFullPath( void );
	int expr_del_Blanks2( char *ch );
	int Search_1Param( CString &csBuf, char *szBuf );
	void ReadFileDistr( CString &csCh, char *ch );
	void ReadFileDistrInMemory( CString &csCh );
	void ReadFileName( CString &csCh );
	void ReadTopology( void );
	void ReadFields( void );
	CTmcLibError cError;
	CFieldIntegrated cFieldDistr;
};


#endif

/////////////////////////////////////////////////////////////////////////////

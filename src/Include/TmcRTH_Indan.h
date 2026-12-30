// TmcRTH_Indan.h : header file
//

/////////////////////////////////////////////////////////////////////////////
// CTmcRTH_Indan window

#ifndef CTMCRTH_INDAN_H__
#define CTMCRTH_INDAN_H__

#include <TmcLibError.h>
#include <TmcRTH_IndanParam.h>
#include <TmcRTH_IndanOutput.h>
#include <TmcRTH_IndanTopology.h>

#include <map>
#include <set>
#include <string>

#define CTMCRTH_INDANSBUF 30000
#define CTMCRTH_INDANPREPRFNA "~$Prepr$~"
#define CTMCRTH_INDAN_LINELEN     20000

#define CTMCRTH_INDANMET_EOF         "#EOF"
#define CTMCRTH_INDANMET_STEP	     "#STEP"
#define CTMCRTH_INDANMET_ENDSTEP     "#END_STEP"
#define CTMCRTH_INDANMET_PARAM	     "#PARM"
#define CTMCRTH_INDANMET_ENDPARAM    "#END_PARM"
#define CTMCRTH_INDANMET_TOPOLOGY    "#TOPOLOGY"
#define CTMCRTH_INDANMET_ENDTOPOLOGY "#END_TOPOLOGY"
#define CTMCRTH_INDANMET_LINKLIST	 "#LINK_LIST"
#define CTMCRTH_INDANMET_ENDLINK	 "#END_LINK"
#define CTMCRTH_INDANMET_OUTPUT		 "#OUTPUT"
#define CTMCRTH_INDANMET_ENDOUTPUT	 "#END_OUTPUT"

#define CTMCRTH_INDANMET_BLOCK	  "BLOCK "
#define CTMCRTH_INDANMET_ENDBLOCK "END_B"
#define CTMCRTH_INDANMET_LINK	  "T "

void MainPrepr( CString csTplFileNamePrepr,	CString csTplFileName, CString csCurrentPath, CTmcLibError &cError );


class CTmcRTH_Indan //: public CWnd
{
	/// Проверка всего задания (TmcTaskCheck.cpp) читает строки и разделы теми же функциями.
	friend class CTmcTaskCheck;
// Construction
public:
	int GetnBlock( void );
	void GetXYMinMax( double &dXmin, double &dXmax, double &dYmin, double &dYmax );
	double dGetDelta( void );
	double dGetdT( void );
	double dGetTmin( void );
	int nGetTmax( void );
	int GetnStep( void );
	/// @brief Шаг пропущен из-за ошибки в задании: ставит нули на его частоте в `.s`, чтобы там не осталась точка прошлого расчёта.
	/// Пишет, только если файл `.s` уже есть, а частота, единицы и входы шага прочитаны верно.
	/// @return 1 — нули записаны; 0 — писать нечего; -1 — файл записать не удалось.
	int PutSmatrixZeroSkipped( void );
	BOOL IsDataRead( void );
	CTmcRTH_IndanOutput* GetOutput( void );
	CTmcRTH_IndanTopology& GetTopology( void );
	CTmcRTH_IndanParam& GetParam( void );
	void ReadTopologySection( void );
	void ReadLinkListSection( void );
	void ReadOutputSection( void );
	void ReadParamSection( void );
	void SetStepNumber( int nStep1 );
	int GetNStepMax( void );
	int GetNStepMax( CString csFileName );
	CString GetErrorMessage( void );
	BOOL IsError( void );
	void SetTplFileName( char *pszFileName );
	void SetTplFileName( CString csFileName );
	CTmcRTH_Indan();

// Attributes
public:

// Operations
public:

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTmcRTH_Indan)
	//}}AFX_VIRTUAL

// Implementation
public:
	void ReadData(CString csFileName, int nStepNum );
	void OnOffSoundEffects( void );
	CString GetCurrentPath( void );
	void GetnXnY( int &nX11, int &nY11 );
	void OnOffSinchronizationFieldOutput( void );
	void OnOffFieldOutput( void );
	virtual ~CTmcRTH_Indan();

	// Generated message map functions
protected:
	//{{AFX_MSG(CTmcRTH_Indan)
		// NOTE - the ClassWizard will add and remove member functions here.
	//}}AFX_MSG
//	DECLARE_MESSAGE_MAP()
private:
	CTmcRTH_IndanTopology cTopology;
	int GetBlock( CString &csCh );
	int GetLineSection( CString &csCh );
	CString csEndSection;
	CString csSection;
	int FindSection( void );
	int FindSection( char * pszSection,  char * pszEndSection);
	void FindStep( int nStep1 );
	void ReadParamSection( int nStep1 );
	/// Ошибки в наследуемых строках `#PARM` прошлых шагов: ключевое слово -> строка и номер шага.
	typedef std::map< std::string, std::pair<std::string, int> > TmcBadParam;
	/// @brief Читает `#PARM` шага, не останавливаясь на ошибках: ошибка одного шага не мешает считать остальные.
	/// Для прошлых шагов и для шага, который пропускается. `cError` не меняется, если файл читается.
	/// @param[in]     nStep1 номер шага
	/// @param[in,out] mBad   неверные строки, которые действуют и на следующие шаги (единицы, `HEIGHT`);
	///                       верная строка с тем же словом убирает запись
	/// @param[out]    psGood ключевые слова верных строк; `NULL` — не нужны
	void ReadParamTolerant( int nStep1, TmcBadParam &mBad, std::set<std::string> *psGood = NULL );
	/// @brief Проверяет, что шаг `nStep` не берёт единицу или величину из неверной строки прошлого шага.
	/// @param[in] mBad   неверные строки прошлых шагов
	/// @param[in] sGood  ключевые слова раздела `#PARM` шага `nStep`
	void CheckInherited( const TmcBadParam &mBad, const std::set<std::string> &sGood );
	int nStep;
	void del_blanks( char * szBuf );
	int GetLine( CString &csCh );
	FILE * pfPrepr;
	void ClosePreprFile( void );
	void OpenPreprFile( void );
	int CalcNStepMax( void );
	void MakePreprFile( void );
	void SetCurrentPath( void );
	void DeleteData( void );
	CTmcRTH_IndanParam  cParam;
	CTmcRTH_IndanOutput cOut;
	CTmcLibError cError;
	CString csCurrentPath;
	CString csTplFileName;
	CString csTplFileNamePrepr;
	/// Добавка к имени временного файла: проверка задания не делит файл с расчётом. Обычно пусто.
	CString csPreprTag;
	/// @brief Проверяет окно и частоту `SMATRIX` прочитанного шага (одночастотный расчёт).
	/// @param[in,out] cError1  сюда пишется ошибка; если она уже есть, ничего не проверяется
	void CheckSmatrixWindow( CTmcLibError &cError1 );
public:
	CString GetTopologyFileName(void);
};


#endif
/////////////////////////////////////////////////////////////////////////////

// TmcRTHRectNode.h : header file
//

/////////////////////////////////////////////////////////////////////////////
// CTmcRTHRectNode window

#ifndef _CTMCRTHRECTNODE__ 

#define _CTMCRTHRECTNODE__ 

#include <Typerth.h>
#include <TmcIdealAbsorber.h>
#include "TmcRTHNodeDiel.h"
#include <TmcLibError.h>
#include <TmcRTH_Indan.h>
#include <TmcRTH_IndanParam.h>
#include <TmcCalcTiming.h>	// TIMING: calculation time report

class CTmcRTHRectNode : public CWnd
{
// Construction
public:
	BOOL IsReadData( void );
	BOOL IsRunStep( void );
	BOOL IsError( void );
	void Stop( void );
	CTmcRTH_IndanOutput* GetOutput( void );
	CTmcRTH_IndanTopology& GetTopology( void );
	/// @brief Шаг пропущен из-за ошибки в задании: нули на его частоте в `.s` (см. `CTmcRTH_Indan::PutSmatrixZeroSkipped`).
	int PutSmatrixZeroSkipped( void ) { return cIndan.PutSmatrixZeroSkipped(); }
	CTmcRTH_IndanParam& GetParam( void );
	int GetNStepMax( CString csFileName );
	CString GetErrorMessage( void );
	void ReadData( CString csFileName, int nStep1 );
	void ReadData( void );
	void RunStep( void );
	CTmcRTHRectNode();
	CTmcCalcTiming & GetTiming( void ) { return m_cTiming; }	// TIMING

// Attributes
public:

// Operations
public:

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTmcRTHRectNode)
	//}}AFX_VIRTUAL

// Implementation
public:
	void ExportToDirectionalPatter( void );
	BOOL GetTopologyFlag( void );
	BOOL GetSoundEffect( void );
	BOOL GetFieldFlag( void );
	BOOL GetSinchronizationFieldOutput( void );
	void PutTopol( BOOL bRun );
	void OnOffSoundEffects( void );
	void OnOffSinchronizationFieldOutput( void );
	void OnOffFieldOutput( void  );
	virtual ~CTmcRTHRectNode();

	// Generated message map functions
protected:
	//{{AFX_MSG(CTmcRTHRectNode)
		// NOTE - the ClassWizard will add and remove member functions here.
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
private:
	void DistributionIntegrated( int ii );
	void PutSmatrix( void );
	BOOL IsFieldFileRead( void );
	void PutTopology( void );
	void PutTopologyAsked( void );
	volatile BOOL m_bTopologyAsked;	// defect 205: the window asks the calculation thread to write the topology file
	void PutStepEndSound( void );
	void RunBlockNode3( void );
	void RunBlockNode2( void );
	void RunBlockNode1( void );
	void RunBlockNode( void );
	/// @brief Показывает ошибку блока и продолжает: остальные блоки шага тоже проверяются.
	/// @param[in,out] cFirst  первая ошибка шага; с ней шаг и заканчивается
	void KeepBlockError( CTmcLibError &cFirst );
	void PutField( TmcIdx ii );	// INT64
	void RunScatteringNode1line( _ELEM_VAL_RTH *pr_111, _real *prY_111, int nx_111, int nX_111);
	void RunScatteringNode1line1( _ELEM_VAL_RTH *pr_111, _real *prY_111, int nx_111, int nX_111);
	void RunScatteringNode1line2( _ELEM_VAL_RTH *pr_111, _real *prY_111, int nx_111, int nX_111);
	void RunScatteringNode1line3( _ELEM_VAL_RTH *pr_111, _real *prY_111, int nx_111, int nX_111);
	void OutputnT( void );
	void DeleteOutputFile( void );
	/// Идеальный поглотитель (`ABSORBER_IDEAL`): слой у края области.
	TmcIdealAbsorber m_cIdeal;
	/// @brief Строит слой идеального поглотителя по блокам шага; предупреждает о портах и поглотителях внутри слоя.
	void SetIdealAbsorber( void );
	/// @brief Блоки `ABSORBER_IDEAL` шага в номерах узлов сетки.
	std::vector<TmcIdealAbsorber::Rect> IdealRects( void );
	/// Набор частот многочастотного порта-мультиплексора; bOn == false — обычные порты.
	TmcMuxKey m_cMuxKey;
	/// Время от начала счёта до первого окна обработки, с: к нему порт обязан установиться.
	double m_dMuxTime = 0.0;
	/// Мультиплексор отвергнут, узлы строятся заново / среду узлов надо построить заново / в задании есть плазма (ядро X).
	BOOL m_bMuxOff = FALSE, m_bMuxRebuild = FALSE, m_bMuxMedium = FALSE;
	/// @brief Читает частоты из файлов сигнала портов и решает, многочастотный ли расчёт (до построения блоков).
	void ReadMuxKey( void );
	/// @brief Отказывается от мультиплексора и пишет причину в журнал.
	void MuxRefuse( const std::string &sWhy );
	/// @brief Строит мультиплексоры всех портов и заголовок файла .mux (после коэффициентов узлов).
	/// @return TRUE — хотя бы один порт не подошёл, работают обычные порты.
	BOOL SetMuxPorts( void );
	/// @brief Предупреждает, если к концу счёта порты-мультиплексоры ещё не установились.
	/// @brief Проверяет поле в конце шага: расходящийся счёт (не число или больше 1e25) — ошибка, а не готовый результат.
	void CheckFinite( void );
	void MuxCheckSettled( void );
	void PutPortInfo( void );		// wideband: port data for post-processing
	void RunExciteInputs3( void );
	void RunExciteInputs2( void );
	void RunExciteInputs1( void );
	void RunExciteInputs( void );
	void SetDielInNodeList( void );
	void SetDielTopology( void );
	void RunScatteringNode( void );
	void RunScatteringNode1( void );
	void RunScatteringNode2( void );
	void RunScatteringNode3( void );
	void RunSaveInputs( void );		// BUG12 portfix
	void RunRestoreInputs( void );	// BUG12 portfix
	/// @brief Б-1: после блоков ещё раз восстанавливает узлы портов плоской волны (в общем узле со стенкой —
	///        значение порта, как в ядре H).
	void RunRestorePlaneWaveInputs( void );	// B-1
	CTmcRTH_IndanParam cParam;
	void DeleteDielArray( void );
	void InitDielArray( void );
	BOOL IsDataInit( void );
	volatile BOOL bIsRunStep1Run;
	void RunStep1( void );
	void DeleteNodeArray( void );
	void InitNodeArray( void );
	void RunKernel1T( void );
	void RunKernel1TGpu( void );	// GPU: RunKernel1T with the grid on the video card (TmcGpuX.h)
	double dT;
	double dTCurrent;
	int nTMax;
	void RunKernel( void );
	void InitKernel( void );
	volatile BOOL bIsReadData;
	void ReadOutputSection( void );
	void ReadLinkListSection( void );
	void ReadParamSection( void );
	void ReadTopologySection( void );
	void SetStepNumber( int nStep );
	CTmcRTH_Indan cIndan;
	CTmcLibError cError;
	CTmcRTHNodeDiel * pcNodeDiel; // array for each dielectric
	int nDiel;					// block number ( dielectric number )
	int nTCurrent;				// current number of t time
	int nX;						// number of node for X axies
	int nY;						// number of node for Y axies
	double dDelta;				// global parameter delta = deltaX = deltaY
	double dXmin;				// global parameter Xmin for rectangle
	double dXmax;				// global parameter Xmax for rectangle
	double dYmin;				// global parameter Ymin for rectangle
	double dYmax;				// global parameter Ymax for rectangle
	void DeleteData( void );
	_ELEM_VAL_RTH * prUNode1;			// array voltage on unit with 1 takt 
//	prUNode1[0] - voltage in takt t   and t-4;
//	prUNode1[1] - voltage in takt t-1 and t-5;
//	prUNode1[2] - voltage in takt t-2 and t-6;
//	prUNode1[3] - voltage in takt t-3 and t-7;
	_ELEM_VAL_RTH * prUNode1Temp;		// temp pointer 
//	_ELEM_VAL_RTH * prUNode2;			// array voltage on unit with 2 takt  
	_real * prYNode;					// node admitance array
	_real * prYNodeTemp;				// temp pointer
//	_real * prYMulNode;					// node multiple admitance array
//	  int * pnTypeNode;					// node type array
//	_ELEM_VAL_RTH * prUyNodeTop;		// array falling voltage on unit with a top    V for each node
//	_ELEM_VAL_RTH * prUyNodeBottom;		// array falling voltage on unit with a bottom ^ for each node
//	_ELEM_VAL_RTH * prUxNodeRight;		// array falling voltage on unit at the right	 < for each node
//	_ELEM_VAL_RTH * prUxNodeLeft;		// array falling voltage on unit at the left   > for each node
//	_real * prUNode;			// array falling voltage 1 = V; 2 = ^; 3 = <; 4 = >
//	sTmcRTH_DielNodeList ** pcNodeDielList; // array node dielectric list for each node
	TmcIdx nNumNode;			// number of all node = nX*nY	// INT64
	CTmcCalcTiming m_cTiming;	// TIMING: calculation time report
	/// Датчики шага (`SENSOR...` секции `#OUTPUT`): только читают узлы, расчёт не меняют.
	CTmcSensorRecorder m_cSensor;
	/// Готовит датчики шага после построения среды узлов и создаёт файлы `.sns`.
	void OpenSensors( void );
};


#endif
/////////////////////////////////////////////////////////////////////////////

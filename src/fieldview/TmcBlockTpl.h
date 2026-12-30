#ifndef TMCBLOCKTPL_H__1
#define TMCBLOCKTPL_H__1

//  TmcBlockTpl.h  :  header  file

#include <TmcLibError.h>
#include <TmcRTH_BolckList.h>
#include <vector>

/// Field sensor of the task: name and points in the coordinates of the .tpl.
struct CTmcTopSensor
{
	enum { POINT, ARC, LINE } nKind;
	CString csName;
	std::vector<double> x, y;
};


class CTmcBlockTpl : public CTmcRTH_BlockList
{
public:
	CTmcBlockTpl();
	int GetnX( void );
	double GetdGridX0( void ) { return dXmin; }	// origin of the grid in the coordinates of the .tpl
	double GetdGridY0( void ) { return dYmin; }
	double * GetpdSurfaceByType( int nType );
	int HasPlasma( void );
	const std::vector<CTmcTopSensor> & GetSensors( void ) const { return vSensor; }
	void DeleteData( void );
	void Read( CString csTplFileName1, CTmcLibError &cError1 );
	CString GetTplFileName( void );
	void SetTplFileName( CString &csTplFileName1 );
	virtual ~CTmcBlockTpl();
private:
	void InitAllocationArray( void );
	int nTCurrent;
	double dTCurrent;
	double dDelta;
	double dXmin;
	double dYmin;
	int nX;
	int nY;
	double *pdSurface;  // Eps(x,y) distribution
	double *pdSurfaceN; // N electron concentration (X-mode plasma)
	double *pdSurfaceY; // Y losses (X-mode plasma)
	double *pdSurfaceB; // B magnetic field (X-mode plasma)
	int bHasPlasma;     // 1 if N/Y/B grids present in .tt 
	void ReadData( void );
	BOOL ReadSensors( FILE *fp );	// reads the sensor list if the file stands at its beginning
	std::vector<CTmcTopSensor> vSensor;
	CString csTplFileName;
	CTmcLibError cError;
};

#endif 

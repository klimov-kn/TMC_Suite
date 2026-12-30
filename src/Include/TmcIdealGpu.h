/// @file TmcIdealGpu.h
/// @brief Слой идеального поглотителя (`TmcIdealAbsorber`) на видеокарте, общий для ядер H и X.
///
/// Работает в контексте и очереди сеанса `CTmcGpuH` / `CTmcGpuX`, со своей маленькой программой OpenCL. Формулы и порядок
/// сложений повторяют `TmcIdealAbsorber::Apply`, `ApplyWalls` и `Update`, поэтому результат совпадает с процессором бит в бит.
/// @see https://www.tamic.ru/docs/code/gpu.html#ideal-absorber
#ifndef _TMC_IDEAL_GPU_H__
#define _TMC_IDEAL_GPU_H__

#include "TmcOcl.h"
#include <TmcIdealAbsorber.h>

/// Программа слоя. Узел: `no` — номер в сетке, `nc` — четыре его ячейки в порядке обхода процессора (узел в них 3, 2, 1, 0; -1 — нет),
/// `fl` — 1: внутренний, 2: U = 0, 4: на магнитной стенке. Ячейка: `cn` — четыре узла, `sd` — 2*s по x и y, `st` — 8 состояний.
static const char *g_szTmcIdealSrc =
"#pragma OPENCL EXTENSION cl_khr_fp64 : enable\n"
"#pragma OPENCL FP_CONTRACT OFF\n"
"__kernel void iapply( __global double *w, __global const double *y, __global double *r, int bR,\n"
"	__global const long *no, __global const int *nc, __global const int *fl, __global const double *st, __global double *g )\n"
"{\n"
"	long k = get_global_id(0);\n"
"	double s = 0.0;\n"
"	for( int m = 0; m < 4; m++ )\n"
"	{\n"
"		long c = nc[4*k + m];\n"
"		if( c < 0 ) continue;\n"
"		__global const double *q = st + 8*c;\n"
"		double kk = 0.5*( q[0] + q[1] ), mm = 0.5*( q[2] + q[3] ), km = 0.5*( q[4] + q[5] ), mk = 0.5*( q[6] + q[7] );\n"
"		if( m == 0 ) s += kk + mm - km - mk;\n"
"		else if( m == 1 ) s += -kk + mm + km - mk;\n"
"		else if( m == 2 ) s += -kk + mm - km + mk;\n"
"		else s += kk + mm + km + mk;\n"
"	}\n"
"	g[k] = s;\n"
"	if( ( fl[k] & 5 ) != 1 ) return;\n"
"	long n = no[k];\n"
"	w[n] = w[n] - y[n]*s;\n"
"	if( bR ) r[n] = r[n] - s;\n"
"}\n"
"__kernel void iwalls( __global double *w, __global const double *y, __global const long *no, __global const int *fl,\n"
"	__global const double *wt, __global const double *g )\n"
"{\n"
"	long k = get_global_id(0);\n"
"	if( ( fl[k] & 6 ) != 4 ) return;\n"
"	long n = no[k];\n"
"	w[n] = w[n] - y[n]*g[k]*4.0/wt[5*k + 4];\n"
"}\n"
"__kernel void inode( __global const double *w, __global const double *o, long nX, __global const long *no, __global const int *fl,\n"
"	__global const double *wt, __global const double *g, __global double *um, __global double *v )\n"
"{\n"
"	long k = get_global_id(0), n = no[k];\n"
"	__global const double *t = wt + 5*k;\n"
"	double u = o[n], c = 0.5*( w[n] + um[k] );\n"
"	v[3*k] = u; v[3*k + 1] = c;\n"
"	v[3*k + 2] = ( fl[k] & 2 ) ? 0.0 : ( t[0]*o[n - 1] + t[2]*o[n + 1] + t[3]*o[n - nX] + t[1]*o[n + nX] - g[k] - t[4]*c )*( 4.0/t[4] );\n"
"	um[k] = u;\n"
"}\n"
"void parts( __global const double *v, __global const int *n, int m, double *q )\n"
"{\n"
"	double A = v[3*(long)n[0] + m], B = v[3*(long)n[1] + m], C = v[3*(long)n[2] + m], D = v[3*(long)n[3] + m];\n"
"	q[0] = A - B - C + D; q[1] = A + B + C + D; q[2] = A - B + C - D; q[3] = A + B - C - D;\n"
"}\n"
"__kernel void icell( __global const double *v, __global const int *cn, __global const double *sd, __global double *st, double r )\n"
"{\n"
"	long k = get_global_id(0);\n"
"	__global double *q = st + 8*k;\n"
"	double U[4], C[4], W[4], f0, f1, f2, f3, a = sd[2*k], b = sd[2*k + 1], y;\n"
"	parts( v, cn + 4*k, 0, U ); parts( v, cn + 4*k, 1, C ); parts( v, cn + 4*k, 2, W );\n"
"	f0 = 0.5*( U[0] + C[0] ) + 0.125*W[0];\n"
"	f1 = -0.5*( U[1] - C[1] ) + 0.125*W[1];\n"
"	f2 = 0.5*C[2] + 0.125*W[2];\n"
"	f3 = 0.5*C[3] + 0.125*W[3];\n"
"	y = f0 + q[0]; q[0] = ( r - a )*q[0] - a*f0; q[1] = ( r - b )*q[1] - b*y;\n"
"	y = f1 + q[2]; q[2] = r*q[2] + a*f1; q[3] = r*q[3] + b*y;\n"
"	y = f2 + q[4]; q[4] = ( r - a )*q[4] - a*f2; q[5] = r*q[5] + b*y;\n"
"	y = f3 + q[6]; q[6] = r*q[6] + a*f3; q[7] = ( r - b )*q[7] - b*y;\n"
"}\n";

/// @brief Буферы и ядра слоя на карте. Ошибки OpenCL запоминаются в `nErr`.
class TmcIdealGpu
{
public:
	TmcIdealGpu() : nErr( CL_SUCCESS ), pOcl( NULL ), ctx( NULL ), q( NULL ), prg( NULL ), nNode( 0 ), nCell( 0 ), nX( 0 ), dR( 1.0 )
	{ for( int i = 0; i < 4; i++ ) k[i] = NULL; for( int i = 0; i < 10; i++ ) m[i] = NULL; }
	cl_int nErr;
	bool IsOn( void ) const { return nCell > 0; }
	/// Память слоя на карте, байт.
	static double Need( const TmcIdealAbsorber &a ) { return 128.0*a.Nodes().size() + 96.0*a.Cells().size(); }

	/// @brief Загружает слой на карту. @return `false` — ошибка OpenCL (код в `nErr`).
	bool Begin( TmcOcl &ocl, cl_context c, cl_device_id d, cl_command_queue qu, const TmcIdealAbsorber &a, int nX1 )
	{
		Release();
		nErr = CL_SUCCESS;
		if( !a.IsOn() ) return true;
		pOcl = &ocl; q = qu; nX = nX1; dR = 1.0 - a.GetLeak();
		if( ( prg == NULL )||( ctx != c ) )
		{
			static const char *sz[4] = { "iapply", "iwalls", "inode", "icell" };
			ReleaseAll();
			ctx = c;
			prg = ocl.clCreateProgramWithSource( c, 1, &g_szTmcIdealSrc, NULL, &nErr );
			if( nErr == CL_SUCCESS ) nErr = ocl.clBuildProgram( prg, 1, &d, "", NULL, NULL );
			for( int i = 0; ( i < 4 )&&( nErr == CL_SUCCESS ); i++ ) k[i] = ocl.clCreateKernel( prg, sz[i], &nErr );
			if( nErr != CL_SUCCESS ) { ReleaseAll(); return false; }
		}
		const std::vector<TmcIdealAbsorber::Cell> &vC = a.Cells();
		const std::vector<TmcIdealAbsorber::Node> &vN = a.Nodes();
		std::vector<cl_long> no( vN.size() );
		std::vector<cl_int> fl( vN.size() ), nc( 4*vN.size(), -1 ), cn( 4*vC.size() );
		std::vector<double> wt( 5*vN.size() ), um( vN.size() ), sd( 2*vC.size() ), st( 8*vC.size() );
		for( size_t i = 0; i < vN.size(); i++ )
		{
			no[i] = vN[i].n; um[i] = vN[i].um; wt[5*i + 4] = vN[i].nc;
			for( int j = 0; j < 4; j++ ) wt[5*i + j] = vN[i].w[j];
			fl[i] = ( vN[i].bInner ? 1 : 0 ) | ( vN[i].bWall ? 2 : 0 ) | ( ( vN[i].nc != 4.0 ) ? 4 : 0 );
		}
		for( size_t i = 0; i < vC.size(); i++ )
		{
			for( int j = 0; j < 4; j++ ) { cn[4*i + j] = vC[i].n[j]; nc[ 4*(size_t)vC[i].n[j] + 3 - j ] = (cl_int)i; }
			for( int j = 0; j < 8; j++ ) st[8*i + j] = vC[i].st[j];
			sd[2*i] = 2.0*vC[i].sa; sd[2*i + 1] = 2.0*vC[i].sb;
		}
		nNode = vN.size(); nCell = vC.size();
		Buf( 0, 8*nNode, &no[0] ); Buf( 1, 16*nNode, &nc[0] ); Buf( 2, 4*nNode, &fl[0] ); Buf( 3, 40*nNode, &wt[0] ); Buf( 4, 8*nNode, NULL );
		Buf( 5, 8*nNode, &um[0] ); Buf( 6, 24*nNode, NULL ); Buf( 7, 16*nCell, &cn[0] ); Buf( 8, 16*nCell, &sd[0] ); Buf( 9, 64*nCell, &st[0] );
		if( nErr != CL_SUCCESS ) { Release(); return false; }
		return true;
	}
	/// @brief Как `TmcIdealAbsorber::Apply`. @param[in] w новое значение; y множитель 2/(4+|Y|); r сумма соседей (ядро X) или NULL
	bool Apply( cl_mem w, cl_mem y, cl_mem r )
	{
		if( !IsOn() ) return true;
		cl_int bR = ( r != NULL );
		cl_mem a[] = { w, y, bR ? r : m[4] };
		Args( 0, 0, a, 3 ); Set( 0, 3, 4, &bR );
		cl_mem b[] = { m[0], m[1], m[2], m[9], m[4] };
		Args( 0, 4, b, 5 );
		return Go( 0, nNode );
	}
	/// @brief Как `ApplyWalls` и `Update`. @param[in] o значение, по которому считался подтакт
	bool Update( cl_mem w, cl_mem y, cl_mem o )
	{
		if( !IsOn() ) return true;
		cl_mem a[] = { w, y, m[0], m[2], m[3], m[4] }, b[] = { w, o }, c[] = { m[0], m[2], m[3], m[4], m[5], m[6] }, d[] = { m[6], m[7], m[8], m[9] };
		cl_long n = nX;
		Args( 1, 0, a, 6 );
		Args( 2, 0, b, 2 ); Set( 2, 2, 8, &n ); Args( 2, 3, c, 6 );
		Args( 3, 0, d, 4 ); Set( 3, 4, 8, &dR );
		return Go( 1, nNode )&&Go( 2, nNode )&&Go( 3, nCell );
	}
	/// @brief Возвращает состояния слоя в объект процессора (продолжение счёта после остановки) и освобождает буферы.
	bool End( TmcIdealAbsorber &a )
	{
		if( !IsOn() ) return true;
		std::vector<double> um( nNode ), st( 8*nCell );
		nErr = pOcl->clEnqueueReadBuffer( q, m[5], CL_TRUE, 0, 8*nNode, &um[0], 0, NULL, NULL );
		if( nErr == CL_SUCCESS ) nErr = pOcl->clEnqueueReadBuffer( q, m[9], CL_TRUE, 0, 64*nCell, &st[0], 0, NULL, NULL );
		if( nErr == CL_SUCCESS )
		{
			for( size_t i = 0; i < nNode; i++ ) a.Nodes()[i].um = um[i];
			for( size_t i = 0; i < nCell; i++ ) for( int j = 0; j < 8; j++ ) a.Cells()[i].st[j] = st[8*i + j];
		}
		Release();
		return nErr == CL_SUCCESS;
	}
	void Release( void )
	{
		for( int i = 0; i < 10; i++ ) if( m[i] != NULL ) { pOcl->clReleaseMemObject( m[i] ); m[i] = NULL; }
		nNode = nCell = 0;
	}
	void ReleaseAll( void )
	{
		Release();
		for( int i = 0; i < 4; i++ ) if( k[i] != NULL ) { pOcl->clReleaseKernel( k[i] ); k[i] = NULL; }
		if( prg != NULL ) { pOcl->clReleaseProgram( prg ); prg = NULL; }
		ctx = NULL;
	}

private:
	void Buf( int i, size_t nBytes, const void *p )
	{
		cl_int e = CL_SUCCESS;
		if( nErr != CL_SUCCESS ) return;
		m[i] = pOcl->clCreateBuffer( ctx, CL_MEM_READ_WRITE | ( p ? CL_MEM_COPY_HOST_PTR : 0 ), nBytes, (void *)p, &e );
		nErr = e;
	}
	void Set( int i, cl_uint j, size_t n, const void *p ) { cl_int e = pOcl->clSetKernelArg( k[i], j, n, p ); if( nErr == CL_SUCCESS ) nErr = e; }
	void Args( int i, cl_uint j0, cl_mem *a, int n ) { for( int j = 0; j < n; j++ ) Set( i, j0 + j, sizeof(cl_mem), &a[j] ); }
	bool Go( int i, size_t n )
	{
		if( nErr == CL_SUCCESS ) nErr = pOcl->clEnqueueNDRangeKernel( q, k[i], 1, NULL, &n, NULL, 0, NULL, NULL );
		return nErr == CL_SUCCESS;
	}

	TmcOcl *pOcl;
	cl_context ctx;
	cl_command_queue q;
	cl_program prg;
	cl_kernel k[4];
	cl_mem m[10];		// no, nc, fl, wt, g, um, v, cn, sd, st
	size_t nNode, nCell;
	int nX;
	double dR;
};

#endif

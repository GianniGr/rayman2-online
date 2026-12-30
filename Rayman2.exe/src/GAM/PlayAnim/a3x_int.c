#include "IPT/IPT.h"
#include "MEC.h"
#include "COL/COL.h"
#include "GAM/STRUCTUR/Anim_s.h"
#include "acp_base.h"
#include "MTH/MTH_flt.h"
#include "MTH/MTH3D.h"

#include "GAM/PlayAnim/Interpol/a3x_glob.h"
#define	A3X_INT_C
#include "GAM/PlayAnim/Interpol/a3x_int.h"

#include <math.h>

/* 0x0049FAA8 */
signed short	ax_SinTab[lNbSin];
SEB_xReal xEps = (SEB_xReal)1e-7;	/* 0x0049FAC8 */

/* 0x00418AB0 */
void	fn_v_InitSinTab( void )
{	register signed long	slCnt1;

	for	( slCnt1=0 ; slCnt1<lNbSinDiv2 ; slCnt1++ )
		ax_SinTab[slCnt1]=	(short) ((32767.0 * sin((xTwoPi * slCnt1) / lNbSin )) + 0.5);
	for	( slCnt1=lNbSinDiv2 ; slCnt1<lNbSin ; slCnt1++ )
		ax_SinTab[slCnt1]=	(short) ((32767.0 * sin((xTwoPi * slCnt1) / lNbSin )) - 0.5);
}

void __cdecl fn_v_ExpandQuat(tdxQuater4 _a4_xQuatD, tdxSShortQuater4 _a4_xQuatS)
{	register SEB_xReal	r_xExpandValue	=	xExpandValue;
	_a4_xQuatD[0]=	_a4_xQuatS[0] * r_xExpandValue;
	_a4_xQuatD[1]=	_a4_xQuatS[1] * r_xExpandValue;
	_a4_xQuatD[2]=	_a4_xQuatS[2] * r_xExpandValue;
	_a4_xQuatD[3]=	_a4_xQuatS[3] * r_xExpandValue;
}

/* 0x00418BB0 */
void	fn_v_CopyQuat(	tdxQuater4	_a4_xQuatD,
						tdxQuater4	_a4_xQuatS	)
{
	_a4_xQuatD[0]=	_a4_xQuatS[0];
	_a4_xQuatD[1]=	_a4_xQuatS[1];
	_a4_xQuatD[2]=	_a4_xQuatS[2];
	_a4_xQuatD[3]=	_a4_xQuatS[3];
}

/* 0x00418BD0 */
void	fn_v_MatrixByVector(	tdxVector3	_a3_xVecD,
								tdxMatrix33	_a3a3_xMtxS,
								tdxVector3	_a3_xVecS )
{
    /* the retail compiler keeps the products and the sums on the x87 stack (53 bits): each
     * component is rounded once, at its store (MTH/MTH_def.h; docs/DEVIATIONS.md 65) */
    _a3_xVecD[0] = (float)((double)_a3_xVecS[0] * _a3a3_xMtxS[0][0] + ((double)_a3a3_xMtxS[1][0] * _a3_xVecS[1] + (double)_a3a3_xMtxS[2][0] * _a3_xVecS[2]));
    _a3_xVecD[1] = (float)((double)_a3_xVecS[0] * _a3a3_xMtxS[0][1] + ((double)_a3a3_xMtxS[1][1] * _a3_xVecS[1] + (double)_a3a3_xMtxS[2][1] * _a3_xVecS[2]));
    _a3_xVecD[2] = (float)((double)_a3a3_xMtxS[0][2] * _a3_xVecS[0] + ((double)_a3a3_xMtxS[1][2] * _a3_xVecS[1] + (double)_a3a3_xMtxS[2][2] * _a3_xVecS[2]));
}

/* 0x00418C40 */
void fn_v_DiaByMatrix(tdxMatrix33 _a3a3_xMtxD, tdxVector3 _a3_xVecS, tdxMatrix33 _a3a3_xMtxS)
{
    register SEB_xReal r_xTmp;

    r_xTmp = _a3_xVecS[0];
    _a3a3_xMtxD[0][0] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[0][0]);
    _a3a3_xMtxD[1][0] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[1][0]);
    _a3a3_xMtxD[2][0] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[2][0]);

    r_xTmp = _a3_xVecS[1];
    _a3a3_xMtxD[0][1] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[0][1]);
    _a3a3_xMtxD[1][1] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[1][1]);
    _a3a3_xMtxD[2][1] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[2][1]);

    r_xTmp = _a3_xVecS[2];
    _a3a3_xMtxD[0][2] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[0][2]);
    _a3a3_xMtxD[1][2] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[1][2]);
    _a3a3_xMtxD[2][2] = MTH_M_xMul(r_xTmp, _a3a3_xMtxS[2][2]);
}

/* 0x00418CB0 */
void fn_v_MatrixByDia(tdxMatrix33 _a3a3_xMtxD, tdxMatrix33 _a3a3_xMtxS, tdxVector3 _a3_xVecS)
{
    register SEB_xReal r_xTmp;

    r_xTmp = _a3_xVecS[0];
    _a3a3_xMtxD[0][0] = MTH_M_xMul(_a3a3_xMtxS[0][0], r_xTmp);
    _a3a3_xMtxD[0][1] = MTH_M_xMul(_a3a3_xMtxS[0][1], r_xTmp);
    _a3a3_xMtxD[0][2] = MTH_M_xMul(_a3a3_xMtxS[0][2], r_xTmp);

    r_xTmp = _a3_xVecS[1];
    _a3a3_xMtxD[1][0] = MTH_M_xMul(_a3a3_xMtxS[1][0], r_xTmp);
    _a3a3_xMtxD[1][1] = MTH_M_xMul(_a3a3_xMtxS[1][1], r_xTmp);
    _a3a3_xMtxD[1][2] = MTH_M_xMul(_a3a3_xMtxS[1][2], r_xTmp);

    r_xTmp = _a3_xVecS[2];
    _a3a3_xMtxD[2][0] = MTH_M_xMul(_a3a3_xMtxS[2][0], r_xTmp);
    _a3a3_xMtxD[2][1] = MTH_M_xMul(_a3a3_xMtxS[2][1], r_xTmp);
    _a3a3_xMtxD[2][2] = MTH_M_xMul(_a3a3_xMtxS[2][2], r_xTmp);
}
void	fn_v_MultMatrix(	tdxMatrix33	_a3a3_xMtxR,
							tdxMatrix33	_a3a3_xMtx1,
							tdxMatrix33	_a3a3_xMtx2 )
{
	_a3a3_xMtxR[0][0]=	_a3a3_xMtx1[0][0] * _a3a3_xMtx2[0][0] +
						_a3a3_xMtx1[1][0] * _a3a3_xMtx2[0][1] +
						_a3a3_xMtx1[2][0] * _a3a3_xMtx2[0][2];
	_a3a3_xMtxR[0][1]=	_a3a3_xMtx1[0][1] * _a3a3_xMtx2[0][0] +
						_a3a3_xMtx1[1][1] * _a3a3_xMtx2[0][1] +
						_a3a3_xMtx1[2][1] * _a3a3_xMtx2[0][2];
	_a3a3_xMtxR[0][2]=	_a3a3_xMtx1[0][2] * _a3a3_xMtx2[0][0] +
						_a3a3_xMtx1[1][2] * _a3a3_xMtx2[0][1] +
						_a3a3_xMtx1[2][2] * _a3a3_xMtx2[0][2];

	_a3a3_xMtxR[1][0]=	_a3a3_xMtx1[0][0] * _a3a3_xMtx2[1][0] +
						_a3a3_xMtx1[1][0] * _a3a3_xMtx2[1][1] +
						_a3a3_xMtx1[2][0] * _a3a3_xMtx2[1][2];
	_a3a3_xMtxR[1][1]=	_a3a3_xMtx1[0][1] * _a3a3_xMtx2[1][0] +
						_a3a3_xMtx1[1][1] * _a3a3_xMtx2[1][1] +
						_a3a3_xMtx1[2][1] * _a3a3_xMtx2[1][2];
	_a3a3_xMtxR[1][2]=	_a3a3_xMtx1[0][2] * _a3a3_xMtx2[1][0] +
						_a3a3_xMtx1[1][2] * _a3a3_xMtx2[1][1] +
						_a3a3_xMtx1[2][2] * _a3a3_xMtx2[1][2];

	_a3a3_xMtxR[2][0]=	_a3a3_xMtx1[0][0] * _a3a3_xMtx2[2][0] +
						_a3a3_xMtx1[1][0] * _a3a3_xMtx2[2][1] +
						_a3a3_xMtx1[2][0] * _a3a3_xMtx2[2][2];
	_a3a3_xMtxR[2][1]=	_a3a3_xMtx1[0][1] * _a3a3_xMtx2[2][0] +
						_a3a3_xMtx1[1][1] * _a3a3_xMtx2[2][1] +
						_a3a3_xMtx1[2][1] * _a3a3_xMtx2[2][2];
	_a3a3_xMtxR[2][2]=	_a3a3_xMtx1[0][2] * _a3a3_xMtx2[2][0] +
						_a3a3_xMtx1[1][2] * _a3a3_xMtx2[2][1] +
						_a3a3_xMtx1[2][2] * _a3a3_xMtx2[2][2];
}

void fn_v_RotDiaInvRot(tdxMatrix33 _a3a3_xMtxD, tdxMatrix33 _a3a3_xMtxS, tdxVector3 _a3_xVecS)
{	static tdxMatrix33		a3a3_xTmpMtx;   /* 0x004A70B0 */

    fn_v_DiaByMatrix(a3a3_xTmpMtx, _a3_xVecS, _a3a3_xMtxS);
    _a3a3_xMtxD[0][0] = a3a3_xTmpMtx[0][0] * _a3a3_xMtxS[0][0] +
                        a3a3_xTmpMtx[0][1] * _a3a3_xMtxS[0][1] +
                        a3a3_xTmpMtx[0][2] * _a3a3_xMtxS[0][2];
    _a3a3_xMtxD[0][1] = a3a3_xTmpMtx[0][0] * _a3a3_xMtxS[1][0] +
                        a3a3_xTmpMtx[0][1] * _a3a3_xMtxS[1][1] +
                        a3a3_xTmpMtx[0][2] * _a3a3_xMtxS[1][2];
    _a3a3_xMtxD[0][2] = a3a3_xTmpMtx[0][0] * _a3a3_xMtxS[2][0] +
                        a3a3_xTmpMtx[0][1] * _a3a3_xMtxS[2][1] +
                        a3a3_xTmpMtx[0][2] * _a3a3_xMtxS[2][2];

    _a3a3_xMtxD[1][0] = _a3a3_xMtxD[0][1];
    _a3a3_xMtxD[1][1] = a3a3_xTmpMtx[1][0] * _a3a3_xMtxS[1][0] +
                        a3a3_xTmpMtx[1][1] * _a3a3_xMtxS[1][1] +
                        a3a3_xTmpMtx[1][2] * _a3a3_xMtxS[1][2];
    _a3a3_xMtxD[1][2] = a3a3_xTmpMtx[1][0] * _a3a3_xMtxS[2][0] +
                        a3a3_xTmpMtx[1][1] * _a3a3_xMtxS[2][1] +
                        a3a3_xTmpMtx[1][2] * _a3a3_xMtxS[2][2];

    _a3a3_xMtxD[2][0] = _a3a3_xMtxD[0][2];
    _a3a3_xMtxD[2][1] = _a3a3_xMtxD[1][2];
    _a3a3_xMtxD[2][2] = _a3_xVecS[0] + _a3_xVecS[1] + _a3_xVecS[2] -
                        _a3a3_xMtxD[0][0] - _a3a3_xMtxD[1][1];
}

void __cdecl fn_v_QuatToMatrix(tdxMatrix33 _a3a3_xMtx, tdxQuater4 _a4_xQuat)
{
    register SEB_xReal  r_xOne;
    register SEB_xReal  xXS, xYS, xZS;

    static SEB_xReal    xWX;   /* 0x004A70A4 */
    static SEB_xReal    xWY;   /* 0x004A70D8 */
    static SEB_xReal    xWZ;   /* 0x004A70F8 */
    static SEB_xReal    xXX;   /* 0x004A70A0 */
    static SEB_xReal    xXY;   /* 0x004A70F0 */
    static SEB_xReal    xXZ;   /* 0x004A70F4 */
    static SEB_xReal    xYY;   /* 0x004A70A8 */
    static SEB_xReal    xYZ;   /* 0x004A70D4 */
    static SEB_xReal    xZZ;   /* 0x004A70AC */

    xXS= _a4_xQuat[eQX];        xXS+= xXS;
    xYS= _a4_xQuat[eQY];        xYS+= xYS;
    xZS= _a4_xQuat[eQZ];        xZS+= xZS;

    xWX= _a4_xQuat[eQW] * xXS;  xWY= _a4_xQuat[eQW] * xYS;  xWZ= _a4_xQuat[eQW] * xZS;
    xXX= _a4_xQuat[eQX] * xXS;  xXY= _a4_xQuat[eQX] * xYS;  xXZ= _a4_xQuat[eQX] * xZS;
    xYY= _a4_xQuat[eQY] * xYS;  xYZ= _a4_xQuat[eQY] * xZS;  xZZ= _a4_xQuat[eQZ] * xZS;

    r_xOne= MTH_C_ONE;
    /* the retail compiler keeps the sums of the diagonal on the x87 stack (53 bits): each
     * element is rounded once, at its store; the first one takes ZZ before its store rounds it
     * (MTH/MTH_def.h; docs/DEVIATIONS.md 64) */
    _a3a3_xMtx[0][0]=   (SEB_xReal)((double)r_xOne - ((double)_a4_xQuat[eQZ] * (double)xZS + (double)xYY));
    _a3a3_xMtx[1][0]=   xXY  + xWZ;
    _a3a3_xMtx[2][0]=   xXZ  - xWY;

    _a3a3_xMtx[0][1]=   xXY  - xWZ;
    _a3a3_xMtx[1][1]=   (SEB_xReal)((double)r_xOne - ((double)xZZ + (double)xXX));
    _a3a3_xMtx[2][1]=   xYZ  + xWX;

    _a3a3_xMtx[0][2]=   xXZ  + xWY;
    _a3a3_xMtx[1][2]=   xYZ  - xWX;
    _a3a3_xMtx[2][2]=   (SEB_xReal)((double)r_xOne - ((double)xYY + (double)xXX));
}

/* 0x004190A0 */
void	fn_v_InterpolVect(	tdxVector3			_a3_xVecD,
							tdxVector3			_a3_xVecS1,
							tdxVector3			_a3_xVecS2,
							register SEB_xReal	_xT )
{
    /* x87 stack: one rounding per component, at its store (docs/DEVIATIONS.md 65) */
    _a3_xVecD[0] = (float)(((double)_a3_xVecS2[0] - _a3_xVecS1[0]) * _xT + _a3_xVecS1[0]);
    _a3_xVecD[1] = (float)(((double)_a3_xVecS2[1] - _a3_xVecS1[1]) * _xT + _a3_xVecS1[1]);
    _a3_xVecD[2] = (float)(((double)_a3_xVecS2[2] - _a3_xVecS1[2]) * _xT + _a3_xVecS1[2]);
}

void	fn_v_InterpolQuatWithOmega(	tdxQuater4				_a4_xQuatD,
									tdxQuater4				_a4_xQuatS1,
									tdxQuater4				_a4_xQuatS2,
									register SEB_xReal		_xT,
									register signed short	_swOmega )
{	SEB_xReal		xSinOmega;
	SEB_xReal		xCoef1, xCoef2;
	register signed short	swCosOmega, swTbyOmega;
	static tdxQuater4		a4_xQuatTmp;	/* 0x004A70E0 */

	fn_v_CopyQuat( a4_xQuatTmp, _a4_xQuatS2 );

	swCosOmega=	ax_SinTab[ (_swOmega + lNbSinDiv4) & lMaskNbSin ];

	if	( swCosOmega < 0 )
	{	swCosOmega=	-swCosOmega;
		_swOmega=	(lNbSinDiv2 - _swOmega);
		a4_xQuatTmp[0]=	-a4_xQuatTmp[0];
		a4_xQuatTmp[1]=	-a4_xQuatTmp[1];
		a4_xQuatTmp[2]=	-a4_xQuatTmp[2];
		a4_xQuatTmp[3]=	-a4_xQuatTmp[3];
	}
	/* the retail compiler keeps the inverse, the second coefficient and each component's
	 * products and sum on the x87 stack (53 bits) and truncates the unrounded product
	 * t * omega; only the first coefficient is stored as a float; each component is rounded
	 * once, at its store (docs/DEVIATIONS.md 86) */
	if	( swCosOmega > -lOneSubEps )
	{	double	dInv, dCoef2;

		swCosOmega=	ax_SinTab[ _swOmega & lMaskNbSin ];
		if	( swCosOmega != 0 )
		{	dInv=		1.0 / (double)swCosOmega;
			swTbyOmega=	(signed short) ((double)_xT * _swOmega);
			xCoef1=		(SEB_xReal) (ax_SinTab[ (_swOmega - swTbyOmega) & lMaskNbSin ] * dInv);
			dCoef2=		ax_SinTab[ swTbyOmega & lMaskNbSin ] * dInv;
		}
		else
		{	xCoef1 = MTH_M_xSub(xOne, _xT);
			dCoef2=		_xT;
		}
		_a4_xQuatD[eQX]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQX] + dCoef2 * a4_xQuatTmp[eQX]);
		_a4_xQuatD[eQY]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQY] + dCoef2 * a4_xQuatTmp[eQY]);
		_a4_xQuatD[eQZ]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQZ] + dCoef2 * a4_xQuatTmp[eQZ]);
		_a4_xQuatD[eQW]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQW] + dCoef2 * a4_xQuatTmp[eQW]);
	}
	else
	{	swTbyOmega=	(signed short) (_xT * lNbSinDiv4);
		xCoef1=		ax_SinTab[ (lNbSinDiv4 - swTbyOmega) & lMaskNbSin ];
		xCoef2=		ax_SinTab[ swTbyOmega & lMaskNbSin ];
		_a4_xQuatD[eQX]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQX] - (double)xCoef2 * a4_xQuatTmp[eQY]);
		_a4_xQuatD[eQY]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQY] + (double)xCoef2 * a4_xQuatTmp[eQX]);
		_a4_xQuatD[eQZ]= (SEB_xReal) ((double)xCoef1 * _a4_xQuatS1[eQZ] - (double)xCoef2 * a4_xQuatTmp[eQW]);
		_a4_xQuatD[eQW]= a4_xQuatTmp[eQZ];
	}
	(void)xSinOmega;
}

#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "POS.h"
#include "POS/PosProto.h"
#include "MTH/MTH_flt.h"
#include "GEO.h"
#include "GEO/GeoBdVol.h"
#include "GLI/light.h"
#include "GLI.h"
#include "GLI/sprite.h"
#include "GLI/watrplan.h"
#include "GLI/Object.h"
#include "PO/POProto.h"
#include "ISI/Specif/PC_Func.h"
#include "SPO/HieDraw.h"
#include "IPO/IPOFunct.h"
#include "GLI/VisuSet.h"
#include "MMG/CpaMmg.h"
#include "ERM/CpaError.h"
#include "GEO/ErrGEO.h"
#include "GLD/GLD_Pub.h"
#include "GEO/Culling.h"
#include "GLI/Vpt3D.h"
#include "HDL/HDL.h"
#include "GLI/GLI_BigGlobals.h"
#include "SPO/HieDrw.h"
#include "GLI/GLI_Defn.h"

#include "GAM/Actions/StdGame.h"

#include "SPO/HieExt.h"

#include "GEO/MMGGEO.h"
#include "MMG/ErrMmg.h"

#include "ISI/ISI_Ext.h"
#include "ISI/ISI_Func.h"

#include "GLI/VisuS_st.h"

#include "GAM.h"
#include "SPO/HieMtStk.h"

/* 0x00430E30 */
ISI_tdstColor *ISI_fn_hCreateISILOD(ACP_tdxHandleToRadiosity hRLI, ACP_tdxIndex xLOD, ACP_tdxIndex xNbVertices)
{
    ISI_tdstColor *d_stColor;
    ACP_tdxIndex   xVertex;
    ISI_tdstRLI   *p_stRLI = ISI_M_p_stGetRLI(hRLI);

    p_stRLI->d_stLODRLI[xLOD].xNbVertices = xNbVertices;
    /* FIX(BUGS.md#28) */
    /* with no vertex nothing is allocated: NULL (retail kept an unset value) */
    d_stColor = NULL;
    GEO_M_CPAMalloc(d_stColor, ISI_tdstColor *, xNbVertices * sizeof(ISI_tdstColor), E_uwGEONotEnoughtMemory);
    p_stRLI->d_stLODRLI[xLOD].d_stVertexColor = d_stColor;
    for (xVertex = 0; xVertex < xNbVertices; xVertex++)
    {
        d_stColor[xVertex].xRed = 0;
        d_stColor[xVertex].xGreen = 0;
        d_stColor[xVertex].xBlue = 0;
        d_stColor[xVertex].xAlpha = 0;
    }
    return d_stColor;
}

/* 0x00430F90 */
ACP_tdxHandleToRadiosity ISI_fn_hCreateISI(ACP_tdxIndex xNbLOD)
{
    ISI_tdstRLI *p_stRLI = NULL;
    ACP_tdxIndex xLOD;

    GEO_M_CPAMalloc(p_stRLI, ISI_tdstRLI *, sizeof(ISI_tdstRLI), E_uwGEONotEnoughtMemory);
    p_stRLI->xNbLOD = xNbLOD;
    GEO_M_CPAMalloc(p_stRLI->d_stLODRLI, ISI_tdstLODRLI *, xNbLOD * sizeof(ISI_tdstLODRLI), E_uwGEONotEnoughtMemory);
    for (xLOD = 0; xLOD < xNbLOD; xLOD++)
    {
        p_stRLI->d_stLODRLI[xLOD].xNbVertices = 0;
        p_stRLI->d_stLODRLI[xLOD].d_stVertexColor = NULL;
    }
    return (ACP_tdxHandleToRadiosity)p_stRLI;
}

/* 0x004311B0 */
void ISI_fn_vFreeISI(ACP_tdxHandleToRadiosity hRLI)
{
    ACP_tdxIndex xLOD;

    for (xLOD = 0; xLOD < ISI_M_p_stGetRLI(hRLI)->xNbLOD; xLOD++)
    {
        if (ISI_M_p_stGetRLI(hRLI)->d_stLODRLI[xLOD].d_stVertexColor != NULL)
            GEO_M_CPAFree(ISI_M_p_stGetRLI(hRLI)->d_stLODRLI[xLOD].d_stVertexColor);
    }
    GEO_M_CPAFree(ISI_M_p_stGetRLI(hRLI)->d_stLODRLI);
    GEO_M_CPAFree(hRLI);
}

/* 0x00431400 */
void ISI_ColISIToGEO(float *pfDst, const short *psSrc, long lCount)
{
    float       *pf    = pfDst;
    const short *ps    = psSrc;
    float       *pfEnd = pf + lCount * 4;

    while (pf < pfEnd)
    {
        *pf++ = (float)*ps++ * 0.00390625f;
        *pf++ = (float)*ps++ * 0.00390625f;
        *pf++ = (float)*ps++ * 0.00390625f;
        *pf++ = (float)*ps++ * 0.00390625f;
    }
}

/* 0x00431490 */
void ISI_ColGEOToISI(short *psDst, const float *pfSrc, long lCount)
{
    long lX;
    long lY;
    long lZ;
    long lW;

    while (lCount--)
    {
        lX = (long)(pfSrc[0] * ISI_tdxColorCompFac);
        lY = (long)(pfSrc[1] * ISI_tdxColorCompFac);
        lZ = (long)(pfSrc[2] * ISI_tdxColorCompFac);
        lW = (long)(pfSrc[3] * ISI_tdxColorCompFac);
        if (lX < ISI_tdxColorCompMin) lX = ISI_tdxColorCompMin; else if (lX > ISI_tdxColorCompMax) lX = ISI_tdxColorCompMax;
        if (lY < ISI_tdxColorCompMin) lY = ISI_tdxColorCompMin; else if (lY > ISI_tdxColorCompMax) lY = ISI_tdxColorCompMax;
        if (lZ < ISI_tdxColorCompMin) lZ = ISI_tdxColorCompMin; else if (lZ > ISI_tdxColorCompMax) lZ = ISI_tdxColorCompMax;
        if (lW < ISI_tdxColorCompMin) lW = ISI_tdxColorCompMin; else if (lW > ISI_tdxColorCompMax) lW = ISI_tdxColorCompMax;
        psDst[0] = (short)lX;
        psDst[1] = (short)lY;
        psDst[2] = (short)lZ;
        psDst[3] = (short)lW;
        pfSrc += 4;
        psDst += 4;
    }
}

/* 0x004315a0 */
ACP_tdxIndex ISI_fn_xGetNbLOD(ACP_tdxHandleToRadiosity hRLI)
{
    return ISI_M_p_stGetRLI(hRLI)->xNbLOD;
}

/* 0x004315B0 */
ACP_tdxIndex __cdecl ISI_fn_xGetNbVertexRLILOD(ACP_tdxHandleToRadiosity hRLI, ACP_tdxIndex xLOD)
{
    return ISI_M_p_stGetRLI(hRLI)->d_stLODRLI[xLOD].xNbVertices;
}

/* 0x004315d0 */
ISI_tdstColor *ISI_fn_dGetVertexRLILOD(ACP_tdxHandleToRadiosity hRLI, ACP_tdxIndex xLOD)
{
    return ISI_M_p_stGetRLI(hRLI)->d_stLODRLI[xLOD].d_stVertexColor;
}

/* 0x004315F0 */
ACP_tdxHandleToRadiosity ISI_hComputeBlendRLI(ACP_tdxHandleToRadiosity hRLI1, ACP_tdxHandleToRadiosity hRLI2, ACP_tdxIndex xNumISILOD, float xPercent)
{
    ACP_tdxHandleToRadiosity hRLI;
    ISI_tdstColor *d_stColor;
    ISI_tdstColor *d_stColor1;
    ISI_tdstColor *d_stColor2;
    ACP_tdxIndex   xNbVertices;
    ACP_tdxIndex   xVertex;
    float          xOneMinusPercent;

    hRLI = ISI_fn_hCreateISI(ISI_M_p_stGetRLI(hRLI1)->xNbLOD);
    xNbVertices = ISI_M_p_stGetRLI(hRLI1)->d_stLODRLI[xNumISILOD].xNbVertices;
    ISI_M_p_stGetRLI(hRLI)->d_stLODRLI[xNumISILOD].xNbVertices = xNbVertices;
    /* FIX(BUGS.md#28) */
    /* with no vertex nothing is allocated: NULL (retail kept an unset value) */
    d_stColor = NULL;
    GEO_M_CPAMalloc(d_stColor, ISI_tdstColor *, xNbVertices * sizeof(ISI_tdstColor), E_uwGEONotEnoughtMemory);
    ISI_M_p_stGetRLI(hRLI)->d_stLODRLI[xNumISILOD].d_stVertexColor = d_stColor;
    d_stColor1 = ISI_M_p_stGetRLI(hRLI1)->d_stLODRLI[xNumISILOD].d_stVertexColor;
    d_stColor2 = ISI_M_p_stGetRLI(hRLI2)->d_stLODRLI[xNumISILOD].d_stVertexColor;
    xOneMinusPercent = 1.0f - xPercent;

    for (xVertex = 0; xVertex < xNbVertices; xVertex++)
    {
        d_stColor[xVertex].xRed   = (ISI_tdxColorComp)(d_stColor1[xVertex].xRed   * xOneMinusPercent + d_stColor2[xVertex].xRed   * xPercent);
        d_stColor[xVertex].xGreen = (ISI_tdxColorComp)(d_stColor1[xVertex].xGreen * xOneMinusPercent + d_stColor2[xVertex].xGreen * xPercent);
        d_stColor[xVertex].xBlue  = (ISI_tdxColorComp)(d_stColor1[xVertex].xBlue  * xOneMinusPercent + d_stColor2[xVertex].xBlue  * xPercent);
        d_stColor[xVertex].xAlpha = (ISI_tdxColorComp)(d_stColor1[xVertex].xAlpha * xOneMinusPercent + d_stColor2[xVertex].xAlpha * xPercent);
    }
    return hRLI;
}

#include "GAM/Actions/MSlight.h"

#include "GAM/Actions/3dData.h"

#define SPO_M_UpdateLightsBeforeSending(_hSO,_hLight,_hVpt) \
{                                                           \
    if (((_hSO)->ulFlags & HIE_C_Flag_ExcluLight))          \
        GLI_xSetViewportLightsOnOff(0);                     \
    _hLight=HIE_fn_hGetSuperObjectLight(_hSO);              \
    if(_hLight)                                             \
        GLI_vAddLightToViewport(_hVpt,_hLight);             \
}

#define SPO_M_UpdateLightsAfterSending(_hSO,_hLight,_hVpt)  \
{                                                           \
    if(_hLight)                                             \
    {                                                       \
        GLI_vPopLightsInViewport(_hVpt , 1);                \
    }                                                       \
    if (((_hSO)->ulFlags & HIE_C_Flag_ExcluLight))          \
        GLI_xSetViewportLightsOnOff(1);                     \
}

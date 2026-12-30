#include "GAM/Actions/StdGame.h"
#include "PO/POStruc.h"
#include "PO/POProto.h"
#include "GLI/watrplan.h"
#include "GLI/Specif/PC_WatrPlan.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/GLI_BigGlobals.h"

#include <math.h>
#include "MTH/MTH_def.h"

long				a3_lSinEffectFreqSaved[3];      /* 0x00504090 */
MTH3D_tdstVector	stSinEffectAmpSaved;            /* 0x00504030 */
char				g_cSinusEffectStateSaved;       /* 0x00504020 */
char				g_cSinusEffectFlagSaved;        /* 0x00504060 */
long  a3_lSinEffectFreq[3];
MTH3D_tdstVector stSinEffectAmp;

/* 0x0050409C */
char g_cSinusEffectState;

/* 0x00504088 */
char g_cSinusEffectFlag;
MTH_tdxReal a3_lSinRLIBase[3];
MTH_tdxReal a3_lSinRLIAmp[3];

MTH_tdxReal			a3_xSinEffectBaseSaved[3];      /* 0x00504050 */
MTH_tdxReal			a3_xSinEffectBase[3];           /* 0x005042F0 */
MTH3D_tdstVector	stSinEffectVector;              /* 0x00504010 */
MTH3D_tdstVector	stSinEffectVectorSaved;         /* 0x005040C0 */
long				xSinusEffectDepthStart;         /* 0x0050401C */
long				xSinusEffectDepthStartSaved;    /* 0x0050404C */

/* 0x0050403C */
MTH_tdxReal gs_xFactor;

MTH_tdxReal          GLI_fSinEffectBase = 0.0f;          /* 0x004A7240 */
float                GLI_PC_g_xFloatToIntMagic = 0.0f;   /* 0x004A7244 */
static MTH_tdxReal   GLI_PC_s_xWaterUnusedCoef1 = 0.6f;  /* 0x004A06EC */
static MTH_tdxReal   GLI_PC_s_xWaterUnusedCoef2 = 2.0f;  /* 0x004A06F0 */
static MTH_tdxReal   GLI_PC_s_xWaterUnusedCoef3 = -1.0f; /* 0x004A06F4 */
MTH_tdxReal          GLI_gsfWaterPlaneFogStart = 2.0f;   /* 0x004A06F8 */
static unsigned char GLI_PC_s_bCosTableNotInit = 1;      /* 0x004A06FC */

static long gs_lXBase;     /* 0x0050405C */
static long gs_lYBase;     /* 0x00504084 */
#include "GLI.h"

GLI_tdstColor GLI_gsfWaterPlaneFogColor;      /* 0x504070 */

long          bWaterPlaneState;               /* 0x504080 */

MTH3D_tdstVector stWaterPlaneNormale;         /* 0x5040B0 */

MTH_tdxReal      fWaterPlaneDistance;         /* 0x5040AC */

float a64_fSinTable[64];           /* 0x5040E0 */

/* 0x00423990 */
void __cdecl GLI_vSetWaterplane(struct GLD_tdstViewportAttributes_ *p_stVpt, MTH3D_tdstVector *p_stNormale,
                                MTH_tdxReal xDistance)
{
    (void)p_stVpt;
    stWaterPlaneNormale.xX = p_stNormale->xX;
    stWaterPlaneNormale.xY = p_stNormale->xY;
    stWaterPlaneNormale.xZ = p_stNormale->xZ;
    fWaterPlaneDistance     = xDistance;
}

void __cdecl GLI_vSetWaterplaneOn(void)
{
    bWaterPlaneState |= GLI_C_l2DPlaneIsEnable;
}

void __cdecl GLI_vSetWaterplaneOff(void)
{
    bWaterPlaneState &= ~GLI_C_l2DPlaneIsEnable;
}

void __cdecl GLI_vWaterplaneDisable2DSinus(void)
{
    bWaterPlaneState |= GLI_C_lWaterPlaneNoSinusMoves;
}

void __cdecl GLI_vFogWaterPlaneEffect(GLI_tdstInternalGlobalValuesFor3dEngine *p_stGlobals,
                                                    long   lFirstVertex,
                                                    long   lNbVertices)
{
    MTH_tdxReal    xInvFogStart;
    MTH_tdxReal    xCoef;
    GEO_tdstColor *p_stColor;
    MTH_tdxReal   *p_xDepth;
    GEO_tdstColor *p_stLastColor;

    if (((bWaterPlaneState & GLI_C_l2DPlaneIsEnable) != 0) && ((bWaterPlaneState & GLI_C_lWaterPlaneNoFog) == 0)) {
        p_stColor = p_stGlobals->GLI_aDEF_stColorsRLID + lFirstVertex;
        p_stLastColor = p_stColor + lNbVertices;
        p_xDepth = p_stGlobals->GLI_aDEF_xWaterPlaneDepth + lFirstVertex;
        xInvFogStart = -1.0f / GLI_gsfWaterPlaneFogStart;
        for (; p_stColor < p_stLastColor; p_stColor++) {

            if (*(long *)p_xDepth < 0) {
                /* 0x423A52 */
                if (*p_xDepth > -GLI_gsfWaterPlaneFogStart) {
                    xCoef = *p_xDepth * xInvFogStart;
                    p_stColor->xR = p_stColor->xR + GLI_gsfWaterPlaneFogColor.xR * xCoef;
                    p_stColor->xG = p_stColor->xG + GLI_gsfWaterPlaneFogColor.xG * xCoef;
                    p_stColor->xB = p_stColor->xB + GLI_gsfWaterPlaneFogColor.xB * xCoef;
                } else {
                    p_stColor->xR = p_stColor->xR + GLI_gsfWaterPlaneFogColor.xR;
                    p_stColor->xG = p_stColor->xG + GLI_gsfWaterPlaneFogColor.xG;
                    p_stColor->xB = p_stColor->xB + GLI_gsfWaterPlaneFogColor.xB;
                }
            }
            p_xDepth++;
        }
    }
}

void __cdecl GLI_vInitWaterplaneModule(void)
{

    GLI_PC_g_xFloatToIntMagic = (float)(pow(2.0, 23.0) * 3.0);

    if (GLI_PC_s_bCosTableNotInit != 0) {
        static const unsigned __int64 kStepBits = ((unsigned __int64)0x3FB921FBUL << 32) | 0x60000000UL;
        const double kStep = *(const double *)&kStepBits;
        float *p_aTable = a64_fSinTable;
        int i;
        for (i = 0; i < 64; i++) {
            p_aTable[i] = (float)(2.0 * cos((double)i * kStep));
        }
    }
    GLI_PC_s_bCosTableNotInit = 0;

    bWaterPlaneState = 0;     /* 0x504080 */
    gs_lXBase = 0;
    gs_lYBase = 32;
    GLI_gsfWaterPlaneFogColor.xR = -0.6f;   /* 0x504070 */
    GLI_gsfWaterPlaneFogColor.xG = -0.3f;   /* 0x504074 */
    GLI_gsfWaterPlaneFogColor.xB = -0.4f;   /* 0x504078 */
    GLI_PC_s_xWaterUnusedCoef1 = 0.7f;
    GLI_PC_s_xWaterUnusedCoef2 = 1.4f;
    GLI_PC_s_xWaterUnusedCoef3 = -5.0f;
    GLI_gsfWaterPlaneFogStart = 7.0f;
    stWaterPlaneNormale.xX = 0;
    stWaterPlaneNormale.xZ = 0;
    stWaterPlaneNormale.xY = 1.0f;
    fWaterPlaneDistance     = 0;
    stSinEffectAmp.xX = 1.0f;                   /* 0x5040D0 */
    stSinEffectAmp.xY = MTH_C_ZERO;             /* 0x5040D4 */
    stSinEffectAmp.xZ = MTH_C_ZERO;             /* 0x5040D8 */
    a3_lSinEffectFreq[0]  = 1;   /* 0x5042E0 */
    a3_lSinEffectFreq[1]  = 0;   /* 0x5042E4 */
    a3_lSinEffectFreq[2]  = 0;   /* 0x5042E8 */
    a3_xSinEffectBase[0] = MTH_C_ZERO;   /* 0x5042F0 */
    a3_xSinEffectBase[1] = MTH_C_ZERO;   /* 0x5042F4 */
    a3_xSinEffectBase[2] = MTH_C_ZERO;   /* 0x5042F8 */
    xSinusEffectDepthStart = 0x41200000;
    g_cSinusEffectState = 0;
    g_cSinusEffectFlag = 0;   /* 0x00504088 */
}

/* 0x00423c00 */
void GLI_fn_SinusEffect_vSetState( char _cState )
{
    g_cSinusEffectState = _cState;
}

/* 0x00423c10 */
char GLI_fn_SinusEffect_vGetState( void )
{
    return g_cSinusEffectState;
}

/* 0x00423C20 */
void __cdecl GLI_fn_SinusEffect_vSetFlag(char _cFlag)
{
    g_cSinusEffectFlag = _cFlag;
}

/* 0x00423C30 */
char __cdecl GLI_fn_SinusEffect_vGetFlag(void)
{
    return g_cSinusEffectFlag;
}

/* 0x00423c40 */
char __cdecl GLI_fn_SinusEffect_cIsSecondViewportAffected(void)
{
    return (char)(g_cSinusEffectFlag & C_SinusEffect_cAffectSecondViewPort);
}

/* 0x00423C50 */
void __cdecl GLI_fn_SinusEffect_vSetFreq(long _lXFreq, long _lYFreq, long _lZFreq)
{
    a3_lSinEffectFreq[0] = _lXFreq;
    a3_lSinEffectFreq[1] = _lYFreq;
    a3_lSinEffectFreq[2] = _lZFreq;
}
#include "MTH/MTH3D.h"

/* 0x00423C70 */
void __cdecl GLI_fn_SinusEffect_vSetAmplitude(MTH3D_tdstVector *_p_stAmpVector)
{
    MTH3D_M_vCopyVector(&stSinEffectAmp, _p_stAmpVector);
}

/* 0x00423c90 */
void __cdecl GLI_vUpdateEffectData(unsigned long _ulDeltaT)
{
	MTH_tdxReal xFactor;

	gs_xFactor = xFactor = MTH_M_xMul( (float)_ulDeltaT, 0.0128f );

	a3_xSinEffectBase[0] += a3_lSinEffectFreq[0] * xFactor;
	a3_xSinEffectBase[1] += a3_lSinEffectFreq[1] * xFactor;
	a3_xSinEffectBase[2] += a3_lSinEffectFreq[2] * xFactor;
}
#include "GLI/Object.h"
#include "GEO/GeoObj.h"

static float GLI_PC_xSinusPhaseScale = 1.0f; /* 0x004A0700 */

/* 0x00423D00 */
void __cdecl GLI_DoSinusEffetOnRLI(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobals,
                                                  long   lFirstVertex,
                                                  long   lNbVertices)
{
    MTH_tdxReal      *p_xColor;
    MTH_tdxReal      *p_xLastColor;
    MTH3D_tdstVector *p_stPoint;
    float  fIdx;

    p_xColor = &p_stGlobals->GLI_aDEF_stColorsRLID[lFirstVertex].xR;
    p_xLastColor = p_xColor + lNbVertices * 4;
    p_stPoint = p_stGlobals->p_stObj->d_stListOfPoints;
    for (; p_xColor < p_xLastColor;) {

        fIdx = (a3_xSinEffectBase[0] + (p_stPoint->xY + p_stPoint->xZ + p_stPoint->xX)
                + GLI_PC_g_xFloatToIntMagic) * GLI_PC_xSinusPhaseScale;
        *p_xColor++ = a3_lSinRLIBase[0] + a64_fSinTable[(MTH_M_ulInterpretFloatAsLong(fIdx)) & 0x3f] * a3_lSinRLIAmp[0];
        *p_xColor++ = a3_lSinRLIBase[1] + a64_fSinTable[(MTH_M_ulInterpretFloatAsLong(fIdx)) & 0x3f] * a3_lSinRLIAmp[1];
        *p_xColor++ = a3_lSinRLIBase[2] + a64_fSinTable[(MTH_M_ulInterpretFloatAsLong(fIdx)) & 0x3f] * a3_lSinRLIAmp[2];
        p_xColor++;
        p_stPoint++;
    }
}

void __cdecl GLI_vSinusEffetOn3DVertex(float *p_xPoint)
{
    MTH_tdxReal xBase;
    MTH_tdxReal xNewX, xNewY;
    MTH_tdxReal xIndex;

    if (GLI_BIG_GLOBALS->lDisplayMenuIsDetected != 0) {
        xBase = GLI_fSinEffectBase;
    } else {
        xBase = GLI_PC_g_xFloatToIntMagic;
    }

    xIndex = xBase + a3_xSinEffectBase[0] + p_xPoint[1] + p_xPoint[2];
    xNewX = p_xPoint[0] + a64_fSinTable[(MTH_M_ulInterpretFloatAsLong(xIndex)) & 0x3f] * stSinEffectAmp.xX;
    xIndex = p_xPoint[0] + xBase + a3_xSinEffectBase[1] + p_xPoint[2];
    xNewY = p_xPoint[1] + a64_fSinTable[(MTH_M_ulInterpretFloatAsLong(xIndex)) & 0x3f] * stSinEffectAmp.xY;
    xIndex = p_xPoint[0] + xBase + a3_xSinEffectBase[2] + p_xPoint[1];
    p_xPoint[2] = p_xPoint[2] + a64_fSinTable[(MTH_M_ulInterpretFloatAsLong(xIndex)) & 0x3f] * stSinEffectAmp.xZ;
    p_xPoint[0] = xNewX;
    p_xPoint[1] = xNewY;
}

/* 0x00423E60 */
void __cdecl GLI_vSetSinusEffectOnRLIAmp(MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue)
{
    a3_lSinRLIAmp[0] = xRed;
    a3_lSinRLIAmp[1] = xGreen;
    a3_lSinRLIAmp[2] = xBlue;
}

/* 0x00423E80 */
void __cdecl GLI_vSetSinusEffectOnRLIBase(MTH_tdxReal xRed, MTH_tdxReal xGreen, MTH_tdxReal xBlue)
{
    a3_lSinRLIBase[0] = xRed;
    a3_lSinRLIBase[1] = xGreen;
    a3_lSinRLIBase[2] = xBlue;
}

/* 0x00423EA0 */
void __cdecl GLI_vSetSinEffetBase(MTH_tdxReal xBase)
{
    GLI_fSinEffectBase = xBase;
}

/* 0x00423EB0 */
void __cdecl GLI_vSaveSinusContext(void)
{
    a3_lSinEffectFreqSaved[0] = a3_lSinEffectFreq[0];
    a3_lSinEffectFreqSaved[1] = a3_lSinEffectFreq[1];
    a3_lSinEffectFreqSaved[2] = a3_lSinEffectFreq[2];
    a3_xSinEffectBaseSaved[0] = a3_xSinEffectBase[0];
    a3_xSinEffectBaseSaved[1] = a3_xSinEffectBase[1];
    a3_xSinEffectBaseSaved[2] = a3_xSinEffectBase[2];
    stSinEffectAmpSaved = stSinEffectAmp;
    stSinEffectVectorSaved = stSinEffectVector;
    xSinusEffectDepthStartSaved = xSinusEffectDepthStart;
    g_cSinusEffectStateSaved = g_cSinusEffectState;
    g_cSinusEffectFlagSaved = g_cSinusEffectFlag;
}

/* 0x00423F60 */
void __cdecl GLI_vRestoreSinusContext(void)
{
    a3_lSinEffectFreq[0] = a3_lSinEffectFreqSaved[0];
    a3_lSinEffectFreq[1] = a3_lSinEffectFreqSaved[1];
    a3_lSinEffectFreq[2] = a3_lSinEffectFreqSaved[2];
    a3_xSinEffectBase[0] = a3_xSinEffectBaseSaved[0];
    a3_xSinEffectBase[1] = a3_xSinEffectBaseSaved[1];
    a3_xSinEffectBase[2] = a3_xSinEffectBaseSaved[2];
    stSinEffectAmp = stSinEffectAmpSaved;
    stSinEffectVector = stSinEffectVectorSaved;
    xSinusEffectDepthStart = xSinusEffectDepthStartSaved;
    g_cSinusEffectState = g_cSinusEffectStateSaved;
    g_cSinusEffectFlag = g_cSinusEffectFlagSaved;
}

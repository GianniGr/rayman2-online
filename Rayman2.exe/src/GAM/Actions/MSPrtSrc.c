#define D_MSPrtSrc_StructureDefine
#define D_MSPrtSrc_VariableDefine
#include "SAI/SAI.h"
#include "GAM.h"
#include "ERM/CpaError.h"
#include "GAM/effect.h"
#include "POS.h"
#include "SPO.h"

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "MTH/MTH2D.h"
#include "GEO.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"
#include "PRT/PrtSyst.h"
#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"
#include "GAM/Actions/MSPrtSrc.h"
#include "GAM/Actions/Specif/PC_MSPrtSrc.h"
#include "GAM/Actions/SectInfo.h"

extern ACP_tdxBool  fn_bIsInFix(struct tdstEngineObject_ *p_stObject);

#include "GAM/ErrGame.h"
#include "GAM/Macros.h"

#define C_PrtSrc_SAIInitFlags (SAI_eInitWhenPlayerDead|SAI_eInitWhenReinitTheMap|SAI_eInitWhenMapLoaded)

/* 0x0042DB20 */
void fn_p_stMSPrtSrcSetGenerator(MS_tdxHandleToMSPrtSrc h_MSPrtSrc,tdxHandleToParticleGenerator _p_stPrtGenerator)
{
	h_MSPrtSrc->p_stParticleGenerator = (tdstParticleGenerator*)_p_stPrtGenerator;
}

/* 0x0042DB30 */
GAM_tdxHandleToFootPathEffect fn_hMSPrtSrcGetFootPath(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
	return ( h_MSPrtSrc->hFootPath );
}

/* 0x0042DE30 */
GAM_tdxHandleToWaterStreakEffect fn_hMSPrtSrcGetWaterStreakGenerator(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
    return h_MSPrtSrc->hWaterStreakGenerator;
}

#include "GAM/ZeMem.h"
#include "GAM/InitEnum.h"

ACP_tdxBool __cdecl fn_bIsGeneratorPointInCorrectEnvironment(HIE_tdxHandleToSuperObject _hActiveSector,
                                                               MTH3D_tdstVector *_p_stAbsolutePoint,
                                                               long _lEnvironmentMask,
                                                               MTH_tdxReal *_p_xDepthCorrection)
{
    (void)_hActiveSector;
    (void)_p_stAbsolutePoint;
    (void)_lEnvironmentMask;
    (void)_p_xDepthCorrection;
    return FALSE;
}

#include "PRT/PrtMeca.h"

/* 0x00414680 */
unsigned long __cdecl fn_ulMSPrtSrcSizeOf(void)
{
	return(sizeof(struct tdstMSPrtSrc_));
}

/* 0x00414690 */
void __cdecl fn_vMSPrtSrcAlloc(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject == NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_MSPrtSrc != NULL)
        M_GameFatalError(E_uwGameMiniStructAllocAlreadyAlloc);

    p_stObject->h_MSPrtSrc = fn_h_MSPrtSrcRealAlloc();
    fn_vMSPrtSrcInitValueSAI(p_stObject->h_MSPrtSrc);
}

/* 0x00414710 */
MS_tdxHandleToMSPrtSrc __cdecl fn_h_MSPrtSrcRealAlloc(void)
{
    MS_tdxHandleToMSPrtSrc h_MSPrtSrc;
    h_MSPrtSrc = (MS_tdxHandleToMSPrtSrc)M_p_GameMallocInHLM(fn_ulMSPrtSrcSizeOf());
    return(h_MSPrtSrc);
}

/* 0x00414720 */
void __cdecl fn_vMSPrtSrcFree(struct tdstEngineObject_ *p_stObject)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_MSPrtSrc==NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    fn_vMSPrtSrcFreeInitValueSAI(p_stObject->h_MSPrtSrc);
    M_GameFreeInHLM(p_stObject->h_MSPrtSrc);
}

/* 0x004147B0 */
void __cdecl fn_vMSPrtSrcInit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
    if (p_stObject==NULL)
        M_GameFatalError(E_uwGameMiniStructObjectNull);

    if (p_stObject->h_MSPrtSrc==NULL)
        M_GameFatalError(E_uwGameMiniStructNull);

    switch (eObjectInit)
    {
    case OTI_ReinitTheMap:
        {
            GAM_tdxHandleToFootPathEffect hFootPath;
            hFootPath = fn_hMSPrtSrcGetFootPath( p_stObject->h_MSPrtSrc );
            if (hFootPath != NULL)
                fn_v_FootPath_ReInit( hFootPath );
        }
        break;
    case OTI_LoadSavedGame:
        break;
    case OTI_MapLoaded:
        if (fn_bIsInFix(p_stObject))
        {

            p_stObject->h_MSPrtSrc->p_stParticleGenerator = NULL;
            p_stObject->h_MSPrtSrc->hWaterStreakGenerator = NULL;
            p_stObject->h_MSPrtSrc->ucGeneratorActivation = 0;
            p_stObject->h_MSPrtSrc->ucCanGenerate = 0;
        }
        else
        {
            fn_vMSPrtSrcInitMinMaxPoints(p_stObject->h_MSPrtSrc);
            fn_vMSPrtSrcInitValueSAI(p_stObject->h_MSPrtSrc);
            fn_vMSPrtSrcSavedValueSAI(p_stObject->h_MSPrtSrc);
        }
        break;
    case OTI_AlwaysCreated:
    case OTI_PlayerDead:
        break;
    default:
        break;
    }
}

/* 0x004148A0 */
void __cdecl fn_vMSPrtSrcDesinit(struct tdstEngineObject_ *p_stObject, enum tdeObjectTreeInit_ eObjectInit)
{
	if (p_stObject==NULL)
		M_GameFatalError(E_uwGameMiniStructObjectNull);

	if (p_stObject->h_MSPrtSrc==NULL)
		M_GameFatalError(E_uwGameMiniStructNull);

	switch(eObjectInit)
	{
		case OTI_ReinitTheMap:
			break;
		case OTI_MapLoaded:
			break;
		case OTI_AlwaysCreated:
		case OTI_PlayerDead:
			break;
	default:
	 break;
	}
}

/* 0x00414910 */
void __cdecl fn_vMSPrtSrcCopyClone(struct tdstEngineObject_ * _p_stObjectDest, struct tdstEngineObject_ * _p_stObjectSrc)
{
    memcpy(_p_stObjectDest->h_MSPrtSrc, _p_stObjectSrc->h_MSPrtSrc, fn_ulMSPrtSrcSizeOf());
}

/* 0x00414940 */
void __cdecl fn_vMSPrtSrcInitValueSAI(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{

    if( h_MSPrtSrc->p_stParticleGenerator!=NULL )
        SAI_fn_bInsertPointerInTable((void*)&h_MSPrtSrc->p_stParticleGenerator, C_PrtSrc_SAIInitFlags);
    SAI_fn_bInsertCharInTable((void *)&h_MSPrtSrc->ucGeneratorActivation, C_PrtSrc_SAIInitFlags);
}

/* 0x00414970 */
void __cdecl fn_vMSPrtSrcFreeInitValueSAI(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{

    SAI_fn_bRemoveValueFromTable((void*)&h_MSPrtSrc->p_stParticleGenerator, C_PrtSrc_SAIInitFlags);
    SAI_fn_bRemoveValueFromTable((void *)&h_MSPrtSrc->ucGeneratorActivation, C_PrtSrc_SAIInitFlags);
}

/* 0x00414990 */
void __cdecl fn_vMSPrtSrcSetGeneratorActivation(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, unsigned char _ucGeneratorActivation)
{
	h_MSPrtSrc->ucGeneratorActivation = _ucGeneratorActivation;
}

/* 0x004149A0 */
void __cdecl fn_vMSPrtSrcSourceGenerateParticles( HIE_tdxHandleToSuperObject _hCharacter)
{
	MS_tdxHandleToMSPrtSrc hMSPrtSrc;

   	MTH_tdxReal xTime;

	hMSPrtSrc = M_GetMSHandle(_hCharacter,MSPrtSrc);
	if( !hMSPrtSrc )
		return;
	if( !hMSPrtSrc->p_stParticleGenerator )
		return;
	fn_vMSPrtSrcUpdateLinkedEnvironment(_hCharacter,hMSPrtSrc);

	if( hMSPrtSrc->ucGeneratorActivation!=0 )
	{
		if( hMSPrtSrc->ucCanGenerate )
		{

			xTime = MTH_M_xMul(MTH_M_xLongToReal(g_stEngineStructure.stEngineTimer.ulCurrentTimerCount), MTH_M_xConstFloatToReal(0.001f));

			PRT_fn_vSourceGenerateParticle
				(
					hMSPrtSrc->p_stParticleGenerator->p_stPrtSys,
					hMSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
					HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter),
					xTime
				);
		}
	}
}

/* 0x00414A10 */
void __cdecl fn_vMSPrtSrcInitMinMaxPoints(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
    tdstParticleGenerator * p_stPrtGen;

    p_stPrtGen = h_MSPrtSrc->p_stParticleGenerator;
    if( !p_stPrtGen )
        return;
    if( !p_stPrtGen->ucLinkedToEnvironment )
        return;
    if( !p_stPrtGen->p_stPrtEnv )
        return;
    if( p_stPrtGen->p_stPrtEnv->ulEnvType == PRT_C_ulAlignedBoxEnv )
    {

        MTH3D_M_vCopyVector( &p_stPrtGen->stMinPoint, &p_stPrtGen->p_stPrtEnv->stMinPoint);
        MTH3D_M_vCopyVector( &p_stPrtGen->stMaxPoint, &p_stPrtGen->p_stPrtEnv->stMaxPoint);
    }
    else
    {

        MTH3D_M_vCopyVector( &p_stPrtGen->stMinPoint, &p_stPrtGen->p_stPrtEnv->stSphereCenter);
    }
}

ACP_tdxBool __cdecl fn_bIsGeneratorActiveInThisEnvironment(HIE_tdxHandleToSuperObject _hCharacterSource, tdstParticleGenerator *_p_stGenerator);

/* 0x00414A70 */
void __cdecl fn_vMSPrtSrcUpdateLinkedEnvironment(HIE_tdxHandleToSuperObject _hCharacter, MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
	MTH3D_tdstVector stMinPoint,stMaxPoint;
	tdstParticleGenerator * p_stPrtGen;
	MTH_tdxReal xDepth = MTH_C_ZERO;	/* no correction: fn_bIsGeneratorPointInCorrectEnvironment sets none */

	p_stPrtGen = h_MSPrtSrc->p_stParticleGenerator;
	h_MSPrtSrc->ucCanGenerate = 1;
	while( p_stPrtGen )
	{
		if( !p_stPrtGen->ucLinkedToEnvironment )
			return;
		if( !p_stPrtGen->p_stPrtEnv )
			return;
		if( !fn_bIsGeneratorActiveInThisEnvironment(_hCharacter,p_stPrtGen) )
		{
			h_MSPrtSrc->ucCanGenerate = 0;

		}
		else
		{
			if( p_stPrtGen->p_stPrtEnv->ulEnvType == PRT_C_ulAlignedBoxEnv )
			{

				POS_fn_vGetTranslationVector( HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter), &stMinPoint);
				MTH3D_M_vAddVector( &stMaxPoint,&stMinPoint, &p_stPrtGen->stMaxPoint);
				MTH3D_M_vAddVector( &stMinPoint,&stMinPoint, &p_stPrtGen->stMinPoint);
				if( !fn_bIsGeneratorPointInCorrectEnvironment(fn_h_SectInfoGetCurrentSector(M_GetMSHandle(_hCharacter,SectInfo)),&stMinPoint,p_stPrtGen->lEnvironmentMask,&xDepth) )
				{
					stMinPoint.xZ += xDepth;
				}
				if( !fn_bIsGeneratorPointInCorrectEnvironment(fn_h_SectInfoGetCurrentSector(M_GetMSHandle(_hCharacter,SectInfo)),&stMaxPoint,p_stPrtGen->lEnvironmentMask,&xDepth) )
				{
					h_MSPrtSrc->ucCanGenerate = 0;

				}
				else
				{
					if( stMinPoint.xZ >= stMaxPoint.xZ )
					{
						h_MSPrtSrc->ucCanGenerate = 0;

					}
					else
					{

						PRT_M_vSetMinMaxPointParticlesEnvironment( p_stPrtGen->p_stPrtEnv,&stMinPoint,&stMaxPoint);
					}
				}
			}
			else
			{

				POS_fn_vMulMatrixVertex( &p_stPrtGen->p_stPrtEnv->stSphereCenter, HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacter), &p_stPrtGen->stMinPoint);
			}
		}
		p_stPrtGen = p_stPrtGen->p_stLinkedPrtGen;
	}
}

/* 0x00414C20 */
ACP_tdxBool __cdecl fn_bIsGeneratorActiveInThisEnvironment(HIE_tdxHandleToSuperObject _hCharacterSource, tdstParticleGenerator *_p_stGenerator)
{
	POS_tdxHandleToPosition hSourceMatrix;
	HIE_tdxHandleToSuperObject hActiveSector;
	MTH3D_tdstVector stTmpPoint;
	MTH_tdxReal xDepth;

	if( !_p_stGenerator->ucLinkedToEnvironment )
		return TRUE;
	hSourceMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(_hCharacterSource);
	hActiveSector = fn_h_SectInfoGetCurrentSector(M_GetMSHandle(_hCharacterSource,SectInfo));
	POS_fn_vMulMatrixVertex(&stTmpPoint,hSourceMatrix,&_p_stGenerator->p_stPrtSrc->stVertex1);
	if( !fn_bIsGeneratorPointInCorrectEnvironment(hActiveSector,&stTmpPoint,_p_stGenerator->lEnvironmentMask,&xDepth) )
		return FALSE;
	POS_fn_vMulMatrixVertex(&stTmpPoint, hSourceMatrix, &_p_stGenerator->p_stPrtSrc->stVertex2);
	if( !fn_bIsGeneratorPointInCorrectEnvironment(hActiveSector,&stTmpPoint,_p_stGenerator->lEnvironmentMask,&xDepth) )
		return FALSE;
	POS_fn_vMulMatrixVertex(&stTmpPoint, hSourceMatrix, &_p_stGenerator->p_stPrtSrc->stVertex3);
	if( !fn_bIsGeneratorPointInCorrectEnvironment(hActiveSector,&stTmpPoint,_p_stGenerator->lEnvironmentMask,&xDepth) )
		return FALSE;
	return TRUE;
}

/* 0x00414D00 */
void __cdecl fn_vMSPrtSrcSetGenerationModeNone(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
    if( !h_MSPrtSrc )
        return;
    if( !h_MSPrtSrc->p_stParticleGenerator )
        return;
    PRT_M_vSetGenerationModeParticlesSource
        (
            h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
            PRT_C_ucNoGeneration
        );
}

/* 0x00414D20 */
void __cdecl fn_vMSPrtSrcSetGenerationModeContinuous(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
    if( !h_MSPrtSrc )
        return;
    if( !h_MSPrtSrc->p_stParticleGenerator )
        return;
    PRT_M_vSetGenerationModeParticlesSource
        (
            h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
            PRT_C_ucContinousGeneration
        );
}

/* 0x00414D40 */
void __cdecl fn_vMSPrtSrcSetGenerationModeCrenel(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, ACP_tdxIndex _xNb1, ACP_tdxIndex _xNb2)
{
	if( !h_MSPrtSrc )
		return;
	if( !h_MSPrtSrc->p_stParticleGenerator )
		return;
	PRT_M_vSetGenerationModeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			PRT_C_ucCrenelGeneration
		);

	PRT_M_vSetNbFramesCrenelParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			_xNb1,
			_xNb2
		);
}

/* 0x00414D80 */
void __cdecl fn_vMSPrtSrcSetGenerationModeProbability(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, MTH_tdxReal _xProbability)
{
	if( !h_MSPrtSrc )
		return;
	if( !h_MSPrtSrc->p_stParticleGenerator )
		return;
	PRT_M_vSetGenerationModeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			PRT_C_ucProbabilistGeneration
		);
	PRT_M_vSetGenerationProbabilityParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			_xProbability
		);
}

/* 0x00414DA0 */
void __cdecl fn_vMSPrtSrcSetGenerationNumberConstant(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, ACP_tdxIndex _xNumber)
{
	if( !h_MSPrtSrc )
		return;
	if( !h_MSPrtSrc->p_stParticleGenerator )
		return;
	PRT_M_vSetNbParticlesToGenerateModeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			PRT_C_ucConstantNb
		);
	PRT_M_vSetNbParticlesToGenerateParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			(unsigned char)_xNumber
		);
}

/* 0x00414DD0 */
void __cdecl fn_vMSPrtSrcSetGenerationNumberProbabilist(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, ACP_tdxIndex _xMin, ACP_tdxIndex _xMax)
{
	if( !h_MSPrtSrc )
		return;
	if( !h_MSPrtSrc->p_stParticleGenerator )
		return;
	PRT_M_vSetNbParticlesToGenerateModeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			PRT_C_ucProbabilistNb
		);
	PRT_M_vSetNbMinMaxParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			_xMin,_xMax
		);
}

/* 0x00414E00 */
void __cdecl fn_vMSPrtSrcSetParticlesInfiniteLifeTime(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
    if( !h_MSPrtSrc )
        return;
    if( !h_MSPrtSrc->p_stParticleGenerator )
        return;
    PRT_M_vSetLifeModeParticlesSource
        (
            h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
            PRT_C_ucNoLifeTime
        );
}

/* 0x00414E20 */
void __cdecl fn_vMSPrtSrcSetParticlesConstantLifeTime(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, MTH_tdxReal _xLifeTime)
{
	if( !h_MSPrtSrc )
		return;
	if( !h_MSPrtSrc->p_stParticleGenerator )
		return;
	PRT_M_vSetLifeModeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			PRT_C_ucConstantLifeTime
		);
	PRT_M_vSetLifeTimeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			_xLifeTime
		);

}

/* 0x00414E40 */
void __cdecl fn_vMSPrtSrcSetParticlesProbabilistLifeTime(MS_tdxHandleToMSPrtSrc h_MSPrtSrc, MTH_tdxReal _xMinTime, MTH_tdxReal _xMaxTime)
{
	if( !h_MSPrtSrc )
		return;
	if( !h_MSPrtSrc->p_stParticleGenerator )
		return;
	PRT_M_vSetLifeModeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			PRT_C_ucProbabilistLifeTime
		);
	PRT_M_vSetMinMaxLifeTimeParticlesSource
		(
			h_MSPrtSrc->p_stParticleGenerator->p_stPrtSrc,
			_xMinTime,
			_xMaxTime
		);
}
#include "PRT/PrtSrc.h"

/* 0x00414e70 */
void __cdecl GAM_PC_fn_vMSPrtSrcSetParticuleRate(float xRate)
{
    PRT_fn_vSetNbParticlesFactor(xRate);
}

void __cdecl fn_vMSPrtSrcSavedValueSAI(MS_tdxHandleToMSPrtSrc h_MSPrtSrc)
{
    (void)h_MSPrtSrc;
}

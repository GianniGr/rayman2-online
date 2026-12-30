#include "acp_base.h"
#include "MTH/MTH3D.h"
#include "RND/RND.h"
#include "MEC/MecBase.h"
#include "GMT/GmtProto.h"
#include "GEO.h"
#include "GLI.h"
#include "COL/COL.h"

#include "PRT/SegmtPrt.h"

/* 0x00446C40 */
void PRT_fn_vGenerateSegmentParticle ( MTH3D_tdstVector *_p_stParticlePosition,
                                       MTH3D_tdstVector *_p_stParticleSpeed,
                                       PRT_tdstSegmentParticle *_p_stSegmentParticle,
                                       PRT_tdstSegmentCommonData *_p_stSegmentCommonData,
                                       PRT_tdstParticlesSource *_p_stParticlesSource,
                                       POS_tdstCompletePosition *_p_stSourceMatrix,
                                       MTH_tdxReal _xTimeT )
{
  MTH3D_tdstVector stSpeedVariation;
  MTH_tdxReal xC1;
  MTH_tdxReal xC2;
  MTH_tdxReal xC3;
  MTH_tdxReal xC4;
  MTH3D_tdstVector stTrans;

  MTH3D_M_vSetVectorElements ( &stSpeedVariation,
    RND_fn_xGetRealRandomValue ( 0, MTH_M_xNeg ( _p_stParticlesSource->xSpeedRange ), _p_stParticlesSource->xSpeedRange ),
    RND_fn_xGetRealRandomValue ( 0, MTH_M_xNeg ( _p_stParticlesSource->xSpeedRange ), _p_stParticlesSource->xSpeedRange ),
    RND_fn_xGetRealRandomValue ( 0, MTH_M_xNeg ( _p_stParticlesSource->xSpeedRange ), _p_stParticlesSource->xSpeedRange ) );

  MTH3D_M_vMullAddVector ( _p_stParticleSpeed, _p_stParticlesSource->xSpeed, &(_p_stParticlesSource->stNormal), &stSpeedVariation );
  if ( (_p_stParticlesSource->ucLinkMode == PRT_C_ucRotationLink) || (_p_stParticlesSource->ucLinkMode == PRT_C_ucRotAndTransLink) )
  {
    POS_fn_vMulMatrixVector ( _p_stParticleSpeed, _p_stSourceMatrix, _p_stParticleSpeed );
  }

  if ( _p_stParticlesSource->ucGeometryMode == PRT_C_ucPoint )
  {
    MTH3D_M_vCopyVector ( _p_stParticlePosition, &(_p_stParticlesSource->stVertex1) );
  }
  else
  if ( _p_stParticlesSource->ucGeometryMode == PRT_C_ucQuad )
  {

    xC2 = RND_fn_xGetRealRandomValue ( 0, MTH_C_ZERO, MTH_C_ONE );
    xC3 = RND_fn_xGetRealRandomValue ( 0, MTH_C_ZERO, MTH_C_ONE );
    xC1 = MTH_M_xSub ( MTH_M_xSub ( MTH_C_ONE, xC2 ), xC3 );
    _p_stParticlePosition->xX = xC1*_p_stParticlesSource->stVertex1.xX + xC2*_p_stParticlesSource->stVertex2.xX + xC3*_p_stParticlesSource->stVertex3.xX;
    _p_stParticlePosition->xY = xC1*_p_stParticlesSource->stVertex1.xY + xC2*_p_stParticlesSource->stVertex2.xY + xC3*_p_stParticlesSource->stVertex3.xY;
    _p_stParticlePosition->xZ = xC1*_p_stParticlesSource->stVertex1.xZ + xC2*_p_stParticlesSource->stVertex2.xZ + xC3*_p_stParticlesSource->stVertex3.xZ;
  }
  else
  if ( _p_stParticlesSource->ucGeometryMode == PRT_C_ucParallelepipede )
  {

    xC2 = RND_fn_xGetRealRandomValue ( 0, MTH_C_ZERO, MTH_C_ONE );
    xC3 = RND_fn_xGetRealRandomValue ( 0, MTH_C_ZERO, MTH_C_ONE );
    xC4 = RND_fn_xGetRealRandomValue ( 0, MTH_C_ZERO, MTH_C_ONE );
    xC1 = MTH_M_xSub ( MTH_M_xSub ( MTH_M_xSub ( MTH_C_ONE, xC2 ), xC3 ), xC4 );
    _p_stParticlePosition->xX = xC1*_p_stParticlesSource->stVertex1.xX + xC2*_p_stParticlesSource->stVertex2.xX + xC3*_p_stParticlesSource->stVertex3.xX + xC4*_p_stParticlesSource->stVertex4.xX;
    _p_stParticlePosition->xY = xC1*_p_stParticlesSource->stVertex1.xY + xC2*_p_stParticlesSource->stVertex2.xY + xC3*_p_stParticlesSource->stVertex3.xY + xC4*_p_stParticlesSource->stVertex4.xY;
    _p_stParticlePosition->xZ = xC1*_p_stParticlesSource->stVertex1.xZ + xC2*_p_stParticlesSource->stVertex2.xZ + xC3*_p_stParticlesSource->stVertex3.xZ + xC4*_p_stParticlesSource->stVertex4.xZ;
  }

  if ( _p_stParticlesSource->ucLinkMode == PRT_C_ucRotAndTransLink )
  {
    POS_fn_vMulMatrixVertex( _p_stParticlePosition, _p_stSourceMatrix, _p_stParticlePosition );
  }
  else
  if ( _p_stParticlesSource->ucLinkMode == PRT_C_ucTranslationLink )
  {
    POS_fn_vGetTranslationVector( _p_stSourceMatrix, &stTrans );
    MTH3D_M_vAddVector ( _p_stParticlePosition, &stTrans, _p_stParticlePosition );
  }
  else
  if ( _p_stParticlesSource->ucLinkMode == PRT_C_ucRotationLink )
  {
    POS_fn_vMulMatrixVector ( _p_stParticlePosition, _p_stSourceMatrix, _p_stParticlePosition );
  }

  MTH3D_M_vCopyVector ( _p_stParticlePosition+1, _p_stParticlePosition );

  _p_stSegmentParticle->stPointColor = _p_stSegmentCommonData->stPointColor;
  _p_stSegmentParticle->stLastPointColor = _p_stSegmentCommonData->stLastPointColor;

  if ( _p_stParticlesSource->ucLifeMode == PRT_C_ucNoLifeTime )
  {
    _p_stSegmentParticle->xDeathDate = MTH_C_InfinitPlus;
  }
  else
  if ( _p_stParticlesSource->ucLifeMode == PRT_C_ucConstantLifeTime )
  {
    _p_stSegmentParticle->xDeathDate = MTH_M_xAdd ( _xTimeT, _p_stParticlesSource->xMinTime );
  }
  else
  if ( _p_stParticlesSource->ucLifeMode == PRT_C_ucProbabilistLifeTime )
  {
    _p_stSegmentParticle->xDeathDate = MTH_M_xAdd ( _xTimeT, RND_fn_xGetRealRandomValue ( 0, _p_stParticlesSource->xMinTime, _p_stParticlesSource->xMaxTime ) );
  }
}

/* 0x00446F70 */
void PRT_fn_vSourceGenerateSegmentParticle ( PRT_tdstParticlesSystem *_p_stParticlesSystem,
                                             PRT_tdstParticlesSource *_p_stParticlesSource,
                                             POS_tdstCompletePosition *_p_stSourceMatrix,
                                             MTH_tdxReal _xTimeT )
{
  PRT_tdstSegmentParticle *p_stSegmentParticle;
  MTH3D_tdstVector *p_stParticlePosition;
  MTH3D_tdstVector *p_stParticleSpeed;
  long lNbParticlesToInject;
  ACP_tdxIndex xIndex;

  if ( PRT_fn_bComputeParticlesGeneration ( _p_stParticlesSource ) )
  {
    lNbParticlesToInject = MTH_M_xRealToLong ( MTH_M_xMul ( MTH_M_xLongToReal ( PRT_fn_xComputeNbParticlesToInject ( _p_stParticlesSource ) ), PRT_g_xNbParticlesFactor ) );

    if ( lNbParticlesToInject > 0 )
    {
      if ( _p_stParticlesSystem->xNbActiveParticles + lNbParticlesToInject > _p_stParticlesSystem->xNbParticles )
      {
        lNbParticlesToInject = _p_stParticlesSystem->xNbParticles - _p_stParticlesSystem->xNbActiveParticles;
      }

      p_stSegmentParticle = (PRT_tdstSegmentParticle *)(_p_stParticlesSystem->d_stListOfParticles) + _p_stParticlesSystem->xNbActiveParticles;
      p_stParticlePosition = _p_stParticlesSystem->hParticlesSystemObject->d_stListOfPoints + 2*_p_stParticlesSystem->xNbActiveParticles;
      p_stParticleSpeed = _p_stParticlesSystem->d_stSpeed + _p_stParticlesSystem->xNbActiveParticles;
      _p_stParticlesSystem->xNbActiveParticles += (short)lNbParticlesToInject;

      for ( xIndex = 0 ; xIndex < lNbParticlesToInject ; xIndex ++ )
      {

        PRT_fn_vGenerateSegmentParticle ( p_stParticlePosition, p_stParticleSpeed,
                                          p_stSegmentParticle, (PRT_tdstSegmentCommonData *)(_p_stParticlesSystem->p_stCommonData),
                                          _p_stParticlesSource, _p_stSourceMatrix, _xTimeT );

        p_stSegmentParticle ++;
        p_stParticlePosition ++;
        p_stParticlePosition ++;
        p_stParticleSpeed ++;
      }
    }
  }
}

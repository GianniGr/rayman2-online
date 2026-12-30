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
#include "POS.h"
#include "PRT/PrtSrc.h"
#include "PRT/PrtSyst.h"

#include "PRT/PointPrt.h"
#include "PRT/SegmtPrt.h"
#include "PRT/SprtPrt.h"
#include "PRT/PrtMeca.h"

void PRT_fn_vSourceGenerateParticle
	(
		PRT_tdstParticlesSystem *_p_stParticlesSystem,
        PRT_tdstParticlesSource *_p_stParticlesSource,
        POS_tdstCompletePosition *_p_stSourceMatrix,
        MTH_tdxReal _xTimeT
	)
{
	switch ( _p_stParticlesSystem->xParticlesType )
	{
		case PRT_C_xSpriteParticles :
			PRT_fn_vSourceGenerateSpriteParticle ( _p_stParticlesSystem, _p_stParticlesSource, _p_stSourceMatrix, _xTimeT );
			break;
		case PRT_C_xPointParticles :
			PRT_fn_vSourceGeneratePointParticle ( _p_stParticlesSystem, _p_stParticlesSource, _p_stSourceMatrix, _xTimeT );
			break;
		case PRT_C_xSegmentParticles :
			PRT_fn_vSourceGenerateSegmentParticle ( _p_stParticlesSystem, _p_stParticlesSource, _p_stSourceMatrix, _xTimeT );
			break;
		default :
			break;
  }
}

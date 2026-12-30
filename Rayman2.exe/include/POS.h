#ifndef POSITION_H
#define POSITION_H

#include "POS/PosPubSt.h"
#include "POS/PosProto.h"
/* the position _xFactor of the way between two others (POS/PosBlend.c) */
void POS_fn_vBlendPosition(POS_tdstCompletePosition *_hDest, POS_tdstCompletePosition *_hPrev, POS_tdstCompletePosition *_hNext, MTH_tdxReal _xFactor);
unsigned char POS_fn_bIsBlendJump(POS_tdstCompletePosition *_hPrev, POS_tdstCompletePosition *_hNext, MTH_tdxReal _xMaxSqrMove, MTH_tdxReal _xMinTrace);

#endif

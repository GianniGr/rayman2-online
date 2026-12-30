#ifndef SND_SNDREAL_H
#define SND_SNDREAL_H

#include "SND/snddef.h"
#include "SND/sndtype.h"

#define M_MulIntRealSnd(i,r) ((i)*(r))
#define M_RealToDoubleSnd(r) (((double)r)/(0x10000))
#define M_DoubleToRealSnd(d) ((SndReal)((d)*0x10000))
#define M_DivIntIntRealSnd(a,b) ((SndReal)(((a)<<16)/(b)))
#define M_RealToIntSnd(r) ((r)>>16)
#define M_IntToRealSnd(r) ((r)<<16)
#define M_Fixed1616ToRealSnd(r) (r)

#define M_HighestIntAbsValueRealSnd (0x7FFF)
#define M_LowestDoubleAbsValueRealSnd (0.0000153)

SndReal		SND_CALL SND_fn_rMulRealRealSnd(SndReal r1,SndReal r2);
SndReal		SND_CALL SND_fn_rMulRealRealQuickSnd(SndReal r1,SndReal r2);
SndReal		SND_CALL SND_fn_rDivRealRealSnd(SndReal r1,SndReal r2);
void			SND_CALL SND_fn_vSndRealTwinToSndReal(SndRealTwin,SndReal*,SndReal*);

#endif

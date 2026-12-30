#include <stdlib.h>
#include "SND/snddef.h"

#include "SND/sndtype.h"

#include "SND/sndreal.h"
#include "SND/sndrnd.h"

#undef RAND_MAX
#define RAND_MAX 32767

/* 0x00458830 */
SndReal SND_fn_rGetRandomSnd(SndReal max)
{
	return SND_fn_rMulRealRealQuickSnd(SND_fn_rDivRealRealSnd(rand(), RAND_MAX) ,max);
}


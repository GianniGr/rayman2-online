#pragma once

#include "SND/snddef.h"

#include "SND/sndtype.h"
#include "SND/sound3D.h"
#include "SND/sndfile.h"
#include "SND/snderr.h"
#include "SND/sndmem.h"
#include "SND/sndreal.h"
#include "SND/sndldbin.h"

#include <stdlib.h>

SndBool __stdcall SND_fn_bCanFreeDataMPEG(void);

#ifndef abss
#define abss(a) labs(a)
#endif

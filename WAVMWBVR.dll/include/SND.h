#ifndef _SND_H_
#define _SND_H_

#include "SND/snddef.h"

#include "SND/sndtype.h"
#include "SND/sound3D.h"

#include "SND/sndfile.h"

#include "SND/snderr.h"
#include "SND/sndmem.h"

#include "SND/sndreal.h"

#include "SND/sndload.h"

#include "SND/sndldbin.h"

#ifndef abss
#define abss( a )	( ( ( a ) < 0 ) ? -( a ) : ( a ) )
#endif

#endif

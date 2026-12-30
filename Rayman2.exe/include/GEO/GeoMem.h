#pragma once

#include "GEO/MMGGEO.h"

extern void
GEO_xInitGEOError();

extern void
GEO_xCreateMemoryChannel(unsigned char ucChannel,unsigned long ulSize);

extern void
GEO_xSelectMemoryChannel(unsigned char ucChannel);

extern void
GEO_xDeleteMemoryChannel(unsigned char ucChannel);

#ifndef COMPU64_RAMBITIO_H
#define COMPU64_RAMBITIO_H
#include "CMP/Specif/PC_BitIO.h"

void          OutputBit(BIT_FILE *bit_file, int bit);  /* 0x0048DBE0 */

void          OutputBits(BIT_FILE *bit_file, unsigned long code, int count); /* 0x0048DC80 */

int           InputBit(BIT_FILE *bit_file);    /* 0x0048DD40 */

unsigned long InputBits(BIT_FILE *bit_file, int bit_count);  /* 0x0048DDD0 */

#endif

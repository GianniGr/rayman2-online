#ifndef CMP_SPECIF_PC_BITIO_H
#define CMP_SPECIF_PC_BITIO_H
#include <stdio.h>

typedef struct bit_file {
    FILE          *file;
    unsigned char  mask;
    int            rack;
    int            pacifier_counter;
} BIT_FILE;

BIT_FILE     *OpenOutputBitFile(char *name);   /* 0x0048DA90 */

BIT_FILE     *OpenInputBitFile(char *name);    /* 0x0048DAE0 */

void          CloseOutputBitFile(BIT_FILE *bit_file);  /* 0x0048DB30 */

void          CloseInputBitFile(BIT_FILE *bit_file);   /* 0x0048DBC0 */

#endif

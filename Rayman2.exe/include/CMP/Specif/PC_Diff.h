#ifndef CMP_SPECIF_PC_DIFF_H
#define CMP_SPECIF_PC_DIFF_H

extern unsigned char SAI_PC_g_ucScrambleKey;               /* 0x004A6798 */

extern char SAI_PC_g_cEndOfStream;                         /* 0x004B9C38 */

extern int  SAI_PC_g_lNbScrambledBytes;                    /* 0x004B9C3C */

extern int  SAI_PC_g_lDataLength;                          /* 0x004B9C40 */

typedef struct SAI_PC_tdstBlockBuffer_
{
    char a_cDictionary[256 * 8];
    char a8_cCurrentBlock[8];
} SAI_PC_tdstBlockBuffer;

extern SAI_PC_tdstBlockBuffer SAI_PC_g_stBlockBuffer;      /* 0x004F6760 */

extern signed char SAI_PC_g_cChecksum;                     /* 0x004F6F68 */

unsigned char SAI_PC_fn_ucReverseBits(unsigned char v);          /* 0x0048D420 */

unsigned char SAI_PC_fn_ucReadScrambledByte(FILE *f);            /* 0x0048D450 */

void SAI_PC_fn_vWriteScrambledByteAtStart(unsigned char b, FILE *f); /* 0x0048D470 */

unsigned long SAI_PC_fn_ulReadScrambledLong(FILE *f);            /* 0x0048D4B0 */

void SAI_PC_fn_vWriteScrambledLong(unsigned long v, FILE *f);    /* 0x0048D4D0 */

int  SAI_PC_fn_lCountedGetc(FILE *f);                            /* 0x0048D500 */

int  SAI_PC_fn_lScrambledPutc(int v, FILE *f);                   /* 0x0048D530 */

int  SAI_PC_fn_lScrambledGetc(FILE *f);                          /* 0x0048D5A0 */

int  SAI_PC_fn_lCountedPutc(int c, FILE *f);                     /* 0x0048D610 */

void SAI_PC_fn_vResetBlockDictionary(void);                      /* 0x0048D660 */

void SAI_PC_fn_vEncodeBlockDictionary(FILE *in, FILE *out);      /* 0x0048D6B0 */

void SAI_PC_fn_vDecodeBlockDictionary(FILE *in, FILE *out);      /* 0x0048D890 */

#endif

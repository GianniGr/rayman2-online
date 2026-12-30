#ifndef MMG_SPECIF_PC_SNA_H
#define MMG_SPECIF_PC_SNA_H
#include <stddef.h>

typedef unsigned char (__cdecl *SNA_PC_tdpfnRawRead)(void *_p_vBuffer, size_t _ulBytes,
                                                     void *_p_stFile);

typedef struct SNA_PC_tdstStream_
{
    void                *hFile;
    unsigned long        ulValid;
    union
    {
        unsigned long    ulWord;
        unsigned char    a_ucByte[4];
    }                    uCarry;
    unsigned char        ucCarryUsed;
    unsigned long        ulChecksum;
    union
    {
        unsigned long    ulState;
        unsigned char    a_ucByte[4];
    }                    uKey;
    unsigned char        ucFlags;
    unsigned long        ulZeroedWithKey;
    unsigned long        ulZeroedOnInit;
    SNA_PC_tdpfnRawRead  pfn_bRawRead;
    SNA_PC_tdpfnRawRead  pfn_bRawReadPlain;
} SNA_PC_tdstStream;

#define SNA_PC_C_ulStreamSeed   0x6AB5CC79UL   /* 0x00450A1F */

unsigned long __cdecl SNA_fn_bFseek(void *_p_stFile, long _lDistance,
                                    int _iOrigin);                /* 0x00450EE0 */

unsigned char __cdecl SNA_fn_bReadAndDecryptFromFile(void *_p_vBuffer, size_t _ulBytes,
                                            void *_p_stFile);      /* 0x00451090 */

unsigned char __cdecl SNA_fn_bReadFromFile(void *_p_vBuffer, size_t _ulBytes,
                                           void *_p_stFile);       /* 0x004512C0 */

unsigned char __cdecl SNA_fn_bFClose(void *_p_stFile);         /* 0x00450C40 */

unsigned char __cdecl SNA_fn_bFOpen(const char *_szPath, char _cMode,
                                       unsigned char _ucFlags,
                                       void *_p_stFile);           /* 0x00450A80 */

void          __cdecl SNA_fn_vInitFile(unsigned char _ucFlags,
                                         void *_p_stFile);         /* 0x00450A00 */

unsigned char __cdecl SNA_fn_bFileUseEncryption(SNA_PC_tdstStream *_p_stFile);  /* 0x00450EC0 */

unsigned char __cdecl SNA_fn_bFileUseChecksum(SNA_PC_tdstStream *_p_stFile);  /* 0x00450EB0 */

size_t __cdecl SNA_fn_ulFRead(void   *_p_vBuffer,
                              size_t  _ulSize,
                              size_t  _ulCount,
                              SNA_PC_tdstStream *_p_stFile);

#endif

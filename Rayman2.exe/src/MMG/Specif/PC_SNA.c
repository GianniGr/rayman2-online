#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "cpa_std.h"

#include "MMG/Specif/PC_SNA.h"
#include "MMG/Specif/PC_SnaFile.h"
#include "MMG/Specif/PC_Init.h"

/* 0x00450A00 */
void __cdecl SNA_fn_vInitFile(unsigned char _ucFlags, void *_p_stFile)
{
    SNA_PC_tdstStream *p_stStream = (SNA_PC_tdstStream *)_p_stFile;

    p_stStream->ulChecksum        = 0;
    p_stStream->ucCarryUsed       = 0;
    p_stStream->ucFlags           = _ucFlags;
    p_stStream->ulZeroedOnInit    = 0;
    p_stStream->pfn_bRawReadPlain = SNA_fn_bReadFromFile;

    if (SNA_fn_bFileUseEncryption(_p_stFile) != 0) {
        p_stStream->uKey.ulState  = SNA_PC_C_ulStreamSeed;
        p_stStream->ulZeroedWithKey = 0;
        /* Copy protection removed: flag bit 2 (read through the code-pool stubs) reads directly. */
        p_stStream->pfn_bRawRead  = SNA_fn_bReadAndDecryptFromFile;
    } else {
        p_stStream->uKey.ulState  = 0;
        p_stStream->ulZeroedWithKey = 0;
        p_stStream->pfn_bRawRead  = SNA_fn_bReadFromFile;
    }
}

/* 0x00450A80 */
unsigned char __cdecl SNA_fn_bFOpen(const char *_szPath, char _cMode,
                                       unsigned char _ucFlags, void *_p_stFile)
{
    SNA_PC_tdstStream *p_stStream;
    unsigned long ulAccess = 0;
    unsigned long ulAttributes;

    p_stStream = (SNA_PC_tdstStream *)_p_stFile;
    SNA_fn_vInitFile(_ucFlags, _p_stFile);

    switch ((unsigned char)_cMode) {
    case 1:
        ulAccess   = SNA_PC_C_ulAccessWrite;
        ulAttributes = SNA_fn_ulGetFileAttributes(_szPath);
        if ((ulAttributes & SNA_PC_C_ulAttributeReadOnly) != 0) {
            SNA_fn_bSetFileAttributes(_szPath, ulAttributes & ~SNA_PC_C_ulAttributeReadOnly);
        }
        break;
    case 2:
        ulAccess   = SNA_PC_C_ulAccessRead;
        break;
    default:
        break;
    }

    p_stStream->hFile = SNA_fn_hOpenFile(_szPath, ulAccess);
    p_stStream->ulValid = (p_stStream->hFile != SNA_PC_C_hInvalidFile);
    return (unsigned char)p_stStream->ulValid;
}

/* 0x00450C40 */
unsigned char __cdecl SNA_fn_bFClose(void *_p_stFile)
{
    SNA_PC_tdstStream *p_stStream = (SNA_PC_tdstStream *)_p_stFile;
    long bOk;

    p_stStream->ucCarryUsed = 0;
    bOk = SNA_fn_bCloseFile(p_stStream->hFile);
    p_stStream->hFile = SNA_PC_C_hInvalidFile;
    return (unsigned char)(bOk == 0);
}

size_t __cdecl SNA_fn_ulFRead(void   *_p_vBuffer,
                              size_t  _ulSize,
                              size_t  _ulCount,
                              SNA_PC_tdstStream *_p_stFile)
{
    if (_ulSize * _ulCount == 0)
        return 0;
    if (!_p_stFile->pfn_bRawRead(_p_vBuffer, _ulSize * _ulCount, _p_stFile))
        return 0;

    if (SNA_fn_bFileUseChecksum(_p_stFile))
    {
        unsigned long  ulRemain = _ulSize * _ulCount;
        unsigned char *p_ucIn = (unsigned char *)_p_vBuffer;
        unsigned char  ucFill;
        unsigned char  ucTail;

        if (_p_stFile->ucCarryUsed != 0)
        {
            ucFill = (unsigned char)min(ulRemain, 4u - _p_stFile->ucCarryUsed);
            memcpy(&_p_stFile->uCarry.a_ucByte[_p_stFile->ucCarryUsed], p_ucIn, ucFill);
            _p_stFile->ucCarryUsed += ucFill;
            p_ucIn += ucFill;
            ulRemain -= ucFill;
            if (_p_stFile->ucCarryUsed == 4)
            {
                _p_stFile->ulChecksum ^= _p_stFile->uCarry.ulWord;
                _p_stFile->ucCarryUsed = 0;
            }
        }

        ucTail = (unsigned char)(ulRemain & 3);
        for (ulRemain >>= 2; ulRemain != 0; ulRemain--)
        {
            _p_stFile->ulChecksum ^= *(unsigned long *)p_ucIn;
            p_ucIn += 4;
        }

        if (ucTail != 0)
        {
            memcpy(&_p_stFile->uCarry.a_ucByte[_p_stFile->ucCarryUsed], p_ucIn, ucTail);
            _p_stFile->ucCarryUsed += ucTail;
        }
    }

    return _ulCount;
}

/* 0x00450EB0 */
unsigned char __cdecl SNA_fn_bFileUseChecksum(SNA_PC_tdstStream *_p_stFile)
{
    return _p_stFile->ucFlags & 1u;
}

/* 0x00450EC0 */
unsigned char __cdecl SNA_fn_bFileUseEncryption(SNA_PC_tdstStream *_p_stFile)
{
    return (unsigned char)((_p_stFile->ucFlags >> 1) & 1u);
}

/* 0x00450EE0 */
unsigned long __cdecl SNA_fn_bFseek(void *_p_stFile, long _lDistance, int _iOrigin)
{
    SNA_PC_tdstStream *p_stStream = (SNA_PC_tdstStream *)_p_stFile;
    unsigned long  ulOrigin;
    long           lDistance = _lDistance;

    if (_iOrigin == 1 && SNA_fn_bFileUseEncryption(_p_stFile) != 0) {
        long lCount = labs(lDistance);

        if (lDistance > 0) {
            while (lCount--) {
                p_stStream->uKey.a_ucByte[0] += p_stStream->uKey.a_ucByte[2];
                p_stStream->uKey.a_ucByte[1] += p_stStream->uKey.a_ucByte[3];
            }
        } else {
            while (lCount--) {
                p_stStream->uKey.a_ucByte[0] -= p_stStream->uKey.a_ucByte[2];
                p_stStream->uKey.a_ucByte[1] -= p_stStream->uKey.a_ucByte[3];
            }
        }
    }

    if (_iOrigin == 0) {
        ulOrigin = SNA_PC_C_ulSeekBegin;
    } else {
        ulOrigin = (_iOrigin == 2) ? SNA_PC_C_ulSeekEnd : SNA_PC_C_ulSeekCurrent;
    }
    return SNA_fn_ulSeekFile(p_stStream->hFile, _lDistance, ulOrigin);
}

/* 0x00451090 */
unsigned char __cdecl SNA_fn_bReadAndDecryptFromFile(void *_p_vBuffer, size_t _ulBytes,
                                            void *_p_stFile)
{
    unsigned char *p_ucBuffer = (unsigned char *)_p_vBuffer;
    unsigned char *p_ucEnd    = p_ucBuffer + _ulBytes;
    SNA_PC_tdstStream *p_stStream = (SNA_PC_tdstStream *)_p_stFile;
    unsigned long  ulBytesRead;
    long           bOk;

    bOk = SNA_fn_bReadFile(p_stStream->hFile, _p_vBuffer, (unsigned long)_ulBytes, &ulBytesRead);
    p_stStream->ulValid = (unsigned long)bOk;
    if (ulBytesRead != (unsigned long)_ulBytes) {
        return 0;
    }

    for (; p_ucBuffer < p_ucEnd; p_ucBuffer++) {
        uint32_t s;
        uint32_t q;
        *p_ucBuffer ^= p_stStream->uKey.a_ucByte[1];
        s = p_stStream->uKey.ulState ^ 0x075BD924u;
        q = s / 127773u;
        p_stStream->uKey.ulState = s * 16807u - q * 0x7FFFFFFFu;
    }
    return 1;
}

/* 0x004512C0 */
unsigned char __cdecl SNA_fn_bReadFromFile(void *_p_vBuffer, size_t _ulBytes,
                                           void *_p_stFile)
{
    SNA_PC_tdstStream *p_stStream = (SNA_PC_tdstStream *)_p_stFile;
    unsigned long ulBytesRead;
    long      bOk;

    bOk = SNA_fn_bReadFile(p_stStream->hFile, _p_vBuffer, (unsigned long)_ulBytes, &ulBytesRead);
    p_stStream->ulValid = (unsigned long)bOk;
    return (unsigned char)(ulBytesRead == (unsigned long)_ulBytes);
}

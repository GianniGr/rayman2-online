#include "FIL/Specif/PC_File.h"
#include "FIL/Specif/PC_ConcatFile.h"
#include "ERM/CpaError.h"
#include "GLI/Memory.h"

#include "cpa_std.h"
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    unsigned int   attrib;
    unsigned int   time_create;
    unsigned int   time_access;
    unsigned int   time_write;
    unsigned int   size;
    char           name[260];
} FIL_tdstFindData32;

#define s_fseek       fseek
#define s_fread       fread
#define s_ftell       ftell
#define s_fclose      fclose
#define s_fopen       fopen

/* 0x004fb640 */
typedef struct {
    char     aucFourCc[4];     /* 0x004fb640 */
    uint32_t ulPayloadSize;    /* 0x004fb644 */
    char     aucType[4];       /* 0x004fb648 */
} FIL_tdstRiffHeaderScratch;
typedef struct {
    char     aucFourCc[4];     /* 0x004fb650 */
    uint32_t ulChunkSize;      /* 0x004fb654 */
} FIL_tdstRiffChunkScratch;
typedef char FIL_RiffScratch_size_check[
    (sizeof(FIL_tdstRiffHeaderScratch) == 0x0C &&
     sizeof(FIL_tdstRiffChunkScratch)  == 0x08) ? 1 : -1];
/* 0x4FB640 */
FIL_tdstRiffHeaderScratch FIL_g_stRiffHeaderScratch;
FIL_tdstRiffChunkScratch  FIL_g_stRiffChunkScratch;
#define FIL_g_aucRiffHeaderScratch ((char *)&FIL_g_stRiffHeaderScratch)
#define FIL_g_aucRiffTypeScratch   ((char *)FIL_g_stRiffHeaderScratch.aucType)
#define FIL_g_aucRiffChunkScratch  ((char *)&FIL_g_stRiffChunkScratch)

#include "FIL/FIL_Pub.h"

FIL_tdxHandleToFileInConcatFile FIL_g_hHandleToFileInConcatFile = NULL;

#define FIL_g_szSearchPathPrefix ("")

#pragma pack(push, 1)
typedef struct
{
    unsigned short usType;
    unsigned long  ulSize;
    unsigned long  ulReserved;
    unsigned long  ulOffBits;
} FIL_tdstPcBmpFileHeader;

/* 0x00492C8C */
typedef struct
{
    unsigned long  ulSize;
    long           lWidth;
    long           lHeight;
    unsigned short usPlanes;
    unsigned short usBitCount;
    unsigned long  ulCompression;
    unsigned long  ulSizeImage;
    unsigned long  ulXPelsPerMeter;
    unsigned long  ulYPelsPerMeter;
    unsigned long  ulClrUsed;
    unsigned long  ulClrImportant;
} FIL_tdstPcBmpInfoHeader;

typedef struct
{
    FIL_tdstPcBmpFileHeader stFileHeader;
    FIL_tdstPcBmpInfoHeader stInfoHeader;
} FIL_tdstPcBmpHeader;
#pragma pack(pop)

/* 0x00492CBC */
typedef struct
{
    FIL_tdstPcBmpHeader stHeader;
    unsigned char      *p_ucPixels;
} FIL_tdstPcBmp;
#include "FIL/Specif/PC_Ini.h"

void FIL_fn_vSaveBMPInFile(char *p_szFileName,unsigned char *p_ucSource,unsigned long ulWidth,unsigned long ulHeight,unsigned char ucNumberOfBytesInFile,unsigned char ucNumberOfBytesInSource)
{
    FILE                    *pFile;
    long                     lX;
    long                     lY;
    unsigned long            ulImageSize;
    FIL_tdstPcBmp            stBmp;

    ulImageSize = ulHeight * ulWidth * ucNumberOfBytesInFile;

    stBmp.stHeader.stFileHeader.usType     = 0x4d42;
    stBmp.stHeader.stFileHeader.ulSize     = ulImageSize + sizeof(stBmp.stHeader);
    stBmp.stHeader.stFileHeader.ulReserved = 0;
    stBmp.stHeader.stFileHeader.ulOffBits  = sizeof(stBmp.stHeader);

    stBmp.stHeader.stInfoHeader.ulSize          = sizeof(stBmp.stHeader.stInfoHeader);
    stBmp.stHeader.stInfoHeader.lWidth          = ulWidth;
    stBmp.stHeader.stInfoHeader.lHeight         = ulHeight;
    stBmp.stHeader.stInfoHeader.usPlanes        = 1;
    stBmp.stHeader.stInfoHeader.usBitCount      = (unsigned short)(ucNumberOfBytesInFile << 3);
    stBmp.stHeader.stInfoHeader.ulCompression   = 0;
    stBmp.stHeader.stInfoHeader.ulSizeImage     = ulImageSize;
    stBmp.stHeader.stInfoHeader.ulXPelsPerMeter = 0;
    stBmp.stHeader.stInfoHeader.ulYPelsPerMeter = 0;
    stBmp.stHeader.stInfoHeader.ulClrUsed       = 0;
    stBmp.stHeader.stInfoHeader.ulClrImportant  = 0;
    stBmp.p_ucPixels = p_ucSource;

    FIL_fn_bValidatePath(FIL_g_szSearchPathPrefix, p_szFileName);

    pFile = fopen(p_szFileName, "wb");
    if (pFile != NULL) {
        fwrite(&stBmp.stHeader.stFileHeader, sizeof(stBmp.stHeader.stFileHeader), 1, pFile);
        fwrite(&stBmp.stHeader.stInfoHeader, sizeof(stBmp.stHeader.stInfoHeader), 1, pFile);
        lY = (long)ulHeight;
        while (--lY >= 0)
        {
            for (lX = 0; lX < (long)ulWidth; lX++)
            {
                fwrite(&stBmp.p_ucPixels[(lY * ulWidth + lX) * ucNumberOfBytesInSource], 1, ucNumberOfBytesInFile, pFile);
            }
        }
        fclose(pFile);
    }
}

/* 0x00492D80 */
void __cdecl FIL_fn_vFreeBMP(unsigned char **pp_ucMemory)
{
    if (*pp_ucMemory != NULL) {
        TMP_fn_vFree((void **)pp_ucMemory);
    }
    *pp_ucMemory = NULL;
}

FIL_tdxHandleToConcatFile __cdecl FIL_fn_hCreateConcatFileHandle(unsigned long ulNumberOfPath,
                                             unsigned long ulNumberOfFiles)
{
    FIL_tdstConcatFile *hConcatFile;

    hConcatFile = (FIL_tdstConcatFile *)TMP_fnp_vMalloc(sizeof(FIL_tdstConcatFile));
    hConcatFile->ulNumberOfPath = ulNumberOfPath;
    hConcatFile->ulNumberOfFile = ulNumberOfFiles;

    if (ulNumberOfPath != 0) {
        hConcatFile->d_szPathList =
            (char **)TMP_fnp_vMalloc(ulNumberOfPath * sizeof(char *));
    } else {
        hConcatFile->d_szPathList = NULL;
    }

    hConcatFile->d_stConcatFileElement =
        (FIL_tdstConcatFileElement *)TMP_fnp_vMalloc(
            ulNumberOfFiles * sizeof(FIL_tdstConcatFileElement));

    return hConcatFile;
}

void __cdecl fn_vDestroyConcatFileHandle(FIL_tdxHandleToConcatFile hConcatFile)
{
    unsigned long i;

    if (hConcatFile->d_szPathList != NULL) {
        for (i = 0; i < hConcatFile->ulNumberOfPath; ++i) {
            TMP_fn_vFree((void **)&hConcatFile->d_szPathList[i]);
        }
        TMP_fn_vFree((void **)&hConcatFile->d_szPathList);
    }

    if (hConcatFile->d_stConcatFileElement != NULL) {
        for (i = 0; i < hConcatFile->ulNumberOfFile; ++i) {
            TMP_fn_vFree((void **)&hConcatFile->d_stConcatFileElement[i].p_szFileName);
        }
        TMP_fn_vFree((void **)&hConcatFile->d_stConcatFileElement);
    }

    TMP_fn_vFree((void **)&hConcatFile);
}

/* 0x00492e80 */
unsigned char __cdecl FIL_fn_bSetConcatPathElement(FIL_tdxHandleToConcatFile hConcatFile,
                                                    unsigned long ulPathNumber,
                                                    char *p_szPathName)
{
    unsigned char bResult;

    bResult = 0;
    if (ulPathNumber < hConcatFile->ulNumberOfPath) {
        hConcatFile->d_szPathList[ulPathNumber] = (char *)TMP_fnp_vMalloc(strlen(p_szPathName) + 1);
        strcpy(hConcatFile->d_szPathList[ulPathNumber], p_szPathName);
        bResult = 1;
    }
    return bResult;
}

/* 0x00492ef0 */
unsigned char __cdecl FIL_fn_bSetConcatFileElement(FIL_tdxHandleToConcatFile hConcatFile,
                                                    unsigned long ulFileNumber,
                                                    char *p_szFileName)
{
    unsigned char bResult;

    bResult = 0;
    if (ulFileNumber < hConcatFile->ulNumberOfFile) {
        hConcatFile->d_stConcatFileElement[ulFileNumber].p_szFileName = (char *)TMP_fnp_vMalloc(strlen(p_szFileName) + 1);
        strcpy(hConcatFile->d_stConcatFileElement[ulFileNumber].p_szFileName, p_szFileName);
        bResult = 1;
    }
    return bResult;
}

/* 0x00492f60 */
void __cdecl FIL_fn_vBuildConcatCompleteFileName(char *szCompleteFilename,
                                                  FIL_tdxHandleToConcatFile hConcatFile,
                                                  unsigned long ulIndex)
{
    FIL_tdstConcatFile *pConcatFile = (FIL_tdstConcatFile *)hConcatFile;
    FIL_tdstConcatFileElement *pEntry = &pConcatFile->d_stConcatFileElement[ulIndex];

    if (pEntry->lPathNumber == -1L) {
        strcpy(szCompleteFilename, pEntry->p_szFileName);
    } else {
        sprintf(szCompleteFilename, "%s\\%s",
                pConcatFile->d_szPathList[pEntry->lPathNumber],
                pEntry->p_szFileName);
    }
}

long __cdecl fn_lCheckForFileinAVI(FILE *pFile,
                              const char *szSectionName,
                              const char *szExtension)
{
    long lResult;
    long lScanEnd;
    long lPos;
    unsigned char ucNameLength;
    char szRecordName[260];

    lResult = -1;
    if ((s_fseek(pFile, 0, SEEK_SET) == 0) &&
        (s_fread(FIL_g_aucRiffHeaderScratch, 1, sizeof(FIL_g_stRiffHeaderScratch), pFile) == sizeof(FIL_g_stRiffHeaderScratch)) &&
        (strncmp(FIL_g_aucRiffHeaderScratch, "RIFF", 4) == 0) &&
        (strncmp(FIL_g_aucRiffTypeScratch, "AVI ", 4) == 0))
    {
        lScanEnd = (long)(FIL_g_stRiffHeaderScratch.ulPayloadSize + 8);
        ucNameLength = 0;
        lPos = s_ftell(pFile);
        while ((lPos != -1) && (lPos < lScanEnd))
        {
            if (s_fread(FIL_g_aucRiffChunkScratch, 1, 8, pFile) != 8)
                break;
            if ((strncmp(FIL_g_aucRiffChunkScratch, szExtension, 4) == 0) &&
                (s_fread(&ucNameLength, 1, 1, pFile) == 1) &&
                (s_fread(szRecordName, 1, ucNameLength, pFile) == ucNameLength) &&
                ((strlen(szSectionName) == 0) || (_stricmp(szRecordName, szSectionName) == 0)))
            {
                lResult = s_ftell(pFile);
                break;
            }
            if (s_fseek(pFile, (long)((FIL_g_stRiffChunkScratch.ulChunkSize & 1) + FIL_g_stRiffChunkScratch.ulChunkSize), SEEK_CUR) != 0)
                break;
            lPos = s_ftell(pFile);
        }
    }
    return lResult;
}

/* 0x00493170 */
FILE * __cdecl fn_p_stExtendedFopenForCNTinAVI(char *szSectionAtPath, long *p_lOffset)
{
    char *pcAt;
    char *pcDot;
    FILE *pFile;
    long  lOffset;

    char szSection[260];
    char szFilePath[260];
    char szExtension[8];

    *p_lOffset = 0;

    pcAt = strrchr(szSectionAtPath, '@');
    if (pcAt != NULL) {

        strcpy(szFilePath, pcAt + 1);
        strcpy(szSection, szSectionAtPath);
        szSection[pcAt - szSectionAtPath] = '\0';

        pcDot = strrchr(szSection, '.');
        if (pcDot != NULL) {

            memset(szExtension, 0, 5);
            strncpy(szExtension, pcDot, 4);
            *pcDot = '\0';
        } else {

            memcpy(szExtension, ".CNT", 5);
        }
    } else {

        strcpy(szFilePath, szSectionAtPath);
        szSection[0] = '\0';
        memcpy(szExtension, ".CNT", 5);
    }

    _strupr(szSection);
    _strupr(szExtension);

    pFile = s_fopen(szFilePath, "rb");
    if (pFile != NULL) {
        lOffset = fn_lCheckForFileinAVI(pFile, szSection, szExtension);
        *p_lOffset = lOffset;
        if (lOffset == -1) {

            *p_lOffset = 0;
            rewind(pFile);
        }
    }
    return pFile;
}

/* 0x00493300 */
FIL_tdxHandleToConcatFile __cdecl FIL_fn_vOpenConcatFile(char *p_szFilename)
{
    FILE               *pFile;
    long                lSectionBase;
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int        ulNumberOfPath;
    unsigned int        ulNumberOfFile;
    FIL_tdxHandleToConcatFile hConcatFile;
    unsigned char       ucComputedCheckSum;
    unsigned long       i, j;
    unsigned int        ulNameLen;
    char                szNameBuf[260];

    hConcatFile = NULL;
    lSectionBase = 0;
    pFile = fn_p_stExtendedFopenForCNTinAVI(p_szFilename, &lSectionBase);
    if (pFile != NULL)
    {
        s_fread(&ulNumberOfPath, 4, 1, pFile);
        s_fread(&ulNumberOfFile, 4, 1, pFile);
        hConcatFile = FIL_fn_hCreateConcatFileHandle(ulNumberOfPath, ulNumberOfFile);
        s_fread(&hConcatFile->bUseXorCode,   1, 1, pFile);
        s_fread(&hConcatFile->bUseCheckSum,  1, 1, pFile);
        hConcatFile->p_stFile = pFile;
        s_fread(&hConcatFile->ucPathXorCode, 1, 1, pFile);

        ucComputedCheckSum = 0;
        for (i = 0; i < hConcatFile->ulNumberOfPath; i++)
        {
            s_fread(&ulNameLen, 4, 1, pFile);
            s_fread(szNameBuf, 1, ulNameLen, pFile);
            szNameBuf[ulNameLen] = '\0';
            if (hConcatFile->bUseXorCode || hConcatFile->bUseCheckSum)
            {
                for (j = 0; j < ulNameLen; j++)
                {
                    if (hConcatFile->bUseXorCode)
                        szNameBuf[j] ^= hConcatFile->ucPathXorCode;
                    if (hConcatFile->bUseCheckSum)
                        ucComputedCheckSum += szNameBuf[j];
                }
            }
            FIL_fn_bSetConcatPathElement(hConcatFile, i, szNameBuf);
        }

        s_fread(&hConcatFile->ucPathCheckSum, 1, 1, pFile);

        if (hConcatFile->ucPathCheckSum != ucComputedCheckSum)
        {
            Erm_fn_ClearLastError(0);
            Erm_fn_v_UpdateLastError(6, g_ucFILModuleId, 0, 4,
                                    (long)-1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, p_szFilename);
        }

        for (i = 0; i < hConcatFile->ulNumberOfFile; i++)
        {
            s_fread(&hConcatFile->d_stConcatFileElement[i].lPathNumber, 4, 1, pFile);
            s_fread(&ulNameLen, 4, 1, pFile);
            s_fread(szNameBuf, 1, ulNameLen, pFile);
            szNameBuf[ulNameLen] = '\0';
            if (hConcatFile->bUseXorCode)
            {
                for (j = 0; j < ulNameLen; j++)
                    szNameBuf[j] ^= hConcatFile->ucPathXorCode;
            }
            FIL_fn_bSetConcatFileElement(hConcatFile, i, szNameBuf);
            s_fread(&hConcatFile->d_stConcatFileElement[i].ulXorCode,    4, 1, pFile);
            s_fread(&hConcatFile->d_stConcatFileElement[i].ulCheckSum,   4, 1, pFile);
            s_fread(&hConcatFile->d_stConcatFileElement[i].lOffset,      4, 1, pFile);
            s_fread(&hConcatFile->d_stConcatFileElement[i].ulFileLength, 4, 1, pFile);
            hConcatFile->d_stConcatFileElement[i].lOffset += lSectionBase;
        }
    }
    return hConcatFile;
}

/* The blocks of a container read last (docs/DEVIATIONS.md 112): a level takes about 360 textures of a few KB
   from Textures.cnt, most of them near each other but not in order; one seek each took most of the
   level change on a slow disk. FIL_C_lNbBlocks * FIL_C_ulBlockSize bytes while a level loads; a target
   with little memory does with 4 blocks (measured: 1.7 s instead of 1.5 s, without blocks 4.4 s). */
#define FIL_C_ulBlockSize   0x10000UL
#define FIL_C_lNbBlocks     16

typedef struct
{
    unsigned long ulNumber;     /* place in the file / FIL_C_ulBlockSize */
    unsigned long ulSize;       /* bytes there; 0: none */
    unsigned long ulLastUse;
} FIL_tdstBlock;

static FIL_tdstBlock    gs_a_stBlock[FIL_C_lNbBlocks];
static unsigned char   *gs_d_ucBlocks = NULL;
static FILE            *gs_p_stBlockFile = NULL;    /* the file they come from */
static unsigned long    gs_ulBlockUse = 0;
static unsigned long    gs_ulBlockPos = 0;          /* where that file stands */

static void fn_vFreeBlocks(void)
{
    free(gs_d_ucBlocks);
    gs_d_ucBlocks = NULL;
    gs_p_stBlockFile = NULL;
    memset(gs_a_stBlock, 0, sizeof(gs_a_stBlock));
}

/* the block ulNumber of gs_p_stBlockFile; NULL: not readable */
static unsigned char *fn_p_ucGetBlock(unsigned long ulNumber, unsigned long *p_ulSize)
{
    FIL_tdstBlock *p_stBlock = &gs_a_stBlock[0];
    unsigned char *p_ucData;
    long           i;

    for (i = 0; i < FIL_C_lNbBlocks; i++) {
        if (gs_a_stBlock[i].ulSize != 0 && gs_a_stBlock[i].ulNumber == ulNumber) {
            p_stBlock = &gs_a_stBlock[i];
            break;
        }
        if (gs_a_stBlock[i].ulLastUse < p_stBlock->ulLastUse)
            p_stBlock = &gs_a_stBlock[i];
    }
    p_ucData = gs_d_ucBlocks + (p_stBlock - gs_a_stBlock) * (long)FIL_C_ulBlockSize;
    if (i == FIL_C_lNbBlocks) {
        p_stBlock->ulSize = 0;
        if (gs_ulBlockPos != ulNumber * FIL_C_ulBlockSize
            && fseek(gs_p_stBlockFile, (long)(ulNumber * FIL_C_ulBlockSize), SEEK_SET) != 0) {
            gs_ulBlockPos = ULONG_MAX;
            return NULL;
        }
        p_stBlock->ulSize   = (unsigned long)fread(p_ucData, 1, FIL_C_ulBlockSize, gs_p_stBlockFile);
        p_stBlock->ulNumber = ulNumber;
        gs_ulBlockPos = ulNumber * FIL_C_ulBlockSize + p_stBlock->ulSize;
        if (p_stBlock->ulSize != FIL_C_ulBlockSize)
            gs_ulBlockPos = ULONG_MAX;      /* the end of the file, or an error: seek next time */
    }
    p_stBlock->ulLastUse = ++gs_ulBlockUse;
    *p_ulSize = p_stBlock->ulSize;
    return p_ucData;
}

/* fseek to ulPos and fread of ulSize bytes, through the blocks */
static unsigned long fn_ulReadThroughBlocks(FILE *p_stFile, unsigned long ulPos, unsigned long ulSize, unsigned char *p_ucDest)
{
    unsigned char *p_ucBlock;
    unsigned long  ulInBlock;
    unsigned long  ulPart;
    unsigned long  ulDone = 0;

    if (gs_p_stBlockFile != p_stFile) {
        fn_vFreeBlocks();
        if (ulSize < FIL_C_ulBlockSize)
            gs_d_ucBlocks = (unsigned char *)malloc(FIL_C_lNbBlocks * FIL_C_ulBlockSize);
        if (gs_d_ucBlocks != NULL)
            gs_p_stBlockFile = p_stFile;
        gs_ulBlockPos = ULONG_MAX;
    }
    if (gs_d_ucBlocks == NULL || ulSize >= FIL_C_ulBlockSize) {     /* a picture of its own, or no memory */
        gs_ulBlockPos = ULONG_MAX;
        fseek(p_stFile, (long)ulPos, SEEK_SET);
        return (unsigned long)fread(p_ucDest, 1, ulSize, p_stFile);
    }
    while (ulDone < ulSize) {
        p_ucBlock = fn_p_ucGetBlock((ulPos + ulDone) / FIL_C_ulBlockSize, &ulInBlock);
        ulPart = (ulPos + ulDone) % FIL_C_ulBlockSize;
        if (p_ucBlock == NULL || ulPart >= ulInBlock)
            break;
        ulInBlock -= ulPart;
        if (ulInBlock > ulSize - ulDone)
            ulInBlock = ulSize - ulDone;
        memcpy(p_ucDest + ulDone, p_ucBlock + ulPart, ulInBlock);
        ulDone += ulInBlock;
    }
    return ulDone;
}

/* 0x00493590 */
void __cdecl FIL_fn_vCloseConcatFile(FIL_tdxHandleToConcatFile *hConcatFile)
{
    if (*hConcatFile != NULL) {
        if (((FIL_tdstConcatFile *)*hConcatFile)->p_stFile == gs_p_stBlockFile)
            fn_vFreeBlocks();
        fclose(((FIL_tdstConcatFile *)*hConcatFile)->p_stFile);
        fn_vDestroyConcatFileHandle(*hConcatFile);
        *hConcatFile = NULL;
    }
}

/* 0x004935c0 */
FIL_tdxHandleToFileInConcatFile __cdecl FIL_fn_hOpenFileInConcatFile(
    FIL_tdxHandleToConcatFile hConcatFile,
    char *p_szPath,
    char *p_szFilename)
{
    unsigned char bFound;
    char *pcBasename;
    char *pcSlash;
    FIL_tdstFileInConcatFile *pHandle;
    unsigned long uLen;
    FILE *pFile;
    unsigned long ulIdx;
    char szCompleteName[260];

    pHandle = NULL;
    bFound  = 0;

    while ((pcSlash = strchr(p_szFilename, '/')) != NULL)
        *pcSlash = '\\';

    pcBasename = strrchr(p_szFilename, '\\');
    if (pcBasename == NULL)
        pcBasename = p_szFilename;
    else
        pcBasename++;

    if (hConcatFile != NULL)
    {
        for (ulIdx = 0; (ulIdx < hConcatFile->ulNumberOfFile) && !bFound; ulIdx++)
        {
            if (_stricmp(pcBasename, hConcatFile->d_stConcatFileElement[ulIdx].p_szFileName) == 0)
            {

                FIL_fn_vBuildConcatCompleteFileName(szCompleteName, hConcatFile, ulIdx);
                if (_stricmp(p_szFilename, szCompleteName) == 0)
                {
                    bFound  = 1;
                    pHandle = (FIL_tdstFileInConcatFile *)TMP_fnp_vMalloc(sizeof(FIL_tdstFileInConcatFile));
                    pHandle->bUseConcatFile   = 1;
                    pHandle->p_stFile         = hConcatFile->p_stFile;
                    pHandle->ulFileActualSeek = hConcatFile->d_stConcatFileElement[ulIdx].lOffset;
                    pHandle->ulFileEndSeek    = hConcatFile->d_stConcatFileElement[ulIdx].lOffset + hConcatFile->d_stConcatFileElement[ulIdx].ulFileLength;
                    if (hConcatFile->bUseXorCode == 0 && hConcatFile->bUseCheckSum == 0)
                    {
                        pHandle->ulFileXorCode  = 0;
                        pHandle->ulFileCheckSum = 0;
                    }
                    else
                    {
                        pHandle->ulFileXorCode  = hConcatFile->d_stConcatFileElement[ulIdx].ulXorCode;
                        pHandle->ulFileCheckSum = hConcatFile->d_stConcatFileElement[ulIdx].ulCheckSum;
                    }
                    pHandle->ulCacheCheckSum = 0;
                    if (hConcatFile->d_stConcatFileElement[ulIdx].ulFileLength > 0x40000)
                    {
                        pHandle->p_ucCache   = (unsigned char *)TMP_fnp_vMalloc(0x40000);
                        pHandle->ulCacheSize = 0x40000;
                    }
                    else
                    {
                        pHandle->p_ucCache   = (unsigned char *)TMP_fnp_vMalloc(hConcatFile->d_stConcatFileElement[ulIdx].ulFileLength);
                        pHandle->ulCacheSize = hConcatFile->d_stConcatFileElement[ulIdx].ulFileLength;
                    }
                    pHandle->ulCacheSeek = pHandle->ulCacheSize;
                }
            }
        }
    }

    if (!bFound) {
        sprintf(szCompleteName, "%s\\%s", p_szPath, p_szFilename);
        uLen  = FIL_fn_ulGetFileSize(szCompleteName);
        pFile = s_fopen(szCompleteName, "rb");
        if (pFile != NULL) {
            pHandle = (FIL_tdstFileInConcatFile *)TMP_fnp_vMalloc(sizeof(FIL_tdstFileInConcatFile));
            pHandle->bUseConcatFile   = 0;
            pHandle->p_stFile         = pFile;
            pHandle->ulFileActualSeek = 0;
            pHandle->ulFileEndSeek    = uLen;
            pHandle->ulFileXorCode    = 0;
            pHandle->ulFileCheckSum   = 0;
            pHandle->ulCacheCheckSum  = 0;
            if (uLen > 0x40000)
            {
                pHandle->p_ucCache   = (unsigned char *)TMP_fnp_vMalloc(0x40000);
                pHandle->ulCacheSize = 0x40000;
            }
            else
            {
                pHandle->p_ucCache   = (unsigned char *)TMP_fnp_vMalloc(uLen);
                pHandle->ulCacheSize = uLen;
            }
            pHandle->ulCacheSeek = pHandle->ulCacheSize;
        }
    }

    return pHandle;
}

/* 0x00493820 */
unsigned long __cdecl FIL_fn_ulReadFromFileToCacheinConcatFile(FIL_tdstFileInConcatFile *hHandleToFile)
{
    unsigned long ulBytesRead;
    unsigned long ulIdx;

    ulBytesRead = hHandleToFile->ulCacheSize;
    if (hHandleToFile->ulCacheSize + hHandleToFile->ulFileActualSeek > hHandleToFile->ulFileEndSeek)
        ulBytesRead = hHandleToFile->ulFileEndSeek - hHandleToFile->ulFileActualSeek;
    if (hHandleToFile->bUseConcatFile)
        ulBytesRead = fn_ulReadThroughBlocks(hHandleToFile->p_stFile, hHandleToFile->ulFileActualSeek, ulBytesRead, hHandleToFile->p_ucCache);
    else {
        fseek(hHandleToFile->p_stFile, hHandleToFile->ulFileActualSeek, SEEK_SET);
        ulBytesRead = fread(hHandleToFile->p_ucCache, 1, ulBytesRead, hHandleToFile->p_stFile);
    }
    hHandleToFile->ulFileActualSeek += ulBytesRead;
    hHandleToFile->ulCacheSeek = 0;
    hHandleToFile->ulCacheSize = ulBytesRead;

    if (hHandleToFile->ulFileXorCode || hHandleToFile->ulFileCheckSum)
    {
        for (ulIdx = 0; ulIdx < (ulBytesRead >> 2); ulIdx++)
        {
            /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
            if (hHandleToFile->ulFileXorCode)
                ((unsigned int *)hHandleToFile->p_ucCache)[ulIdx] ^= hHandleToFile->ulFileXorCode;
            if (hHandleToFile->ulFileCheckSum)
                hHandleToFile->ulCacheCheckSum += ((unsigned int *)hHandleToFile->p_ucCache)[ulIdx];
        }
    }
    return ulBytesRead;
}

/* 0x004938d0 */
void __cdecl FIL_fn_vCloseFileInConcatFile(FIL_tdxHandleToFileInConcatFile *hHandleToFile)
{

    if (((*hHandleToFile)->ulFileEndSeek == (*hHandleToFile)->ulFileActualSeek) &&
        ((*hHandleToFile)->ulFileCheckSum != 0) &&
        ((*hHandleToFile)->ulCacheCheckSum != (*hHandleToFile)->ulFileCheckSum)) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(6, g_ucFILModuleId, 0, 5,
                                (long)-1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, NULL);
    }

    if ((*hHandleToFile)->bUseConcatFile == 0) {
        fclose((*hHandleToFile)->p_stFile);
    }

    if (hHandleToFile != NULL) {
        if ((*hHandleToFile)->p_ucCache != NULL) {
            TMP_fn_vFree((void **)&(*hHandleToFile)->p_ucCache);
        }
        TMP_fn_vFree((void **)hHandleToFile);
        *hHandleToFile = NULL;
    }
}

/* 0x00493960 */
long __cdecl FIL_fn_lReadFileInConcatFile(void *p_vBuffer, long lSize, long lNumber,
                                          FIL_tdxHandleToFileInConcatFile hHandleToFile)
{
    unsigned long ulBytesNeeded;
    unsigned long ulAvailable;
    long          lItemsRead;
    unsigned char *pOut;

    lItemsRead = 0;
    if (hHandleToFile != NULL)
    {
        ulBytesNeeded = lSize * lNumber;
        if ((long)ulBytesNeeded > 0)
        {

            ulAvailable = hHandleToFile->ulFileEndSeek - hHandleToFile->ulFileActualSeek + hHandleToFile->ulCacheSize - hHandleToFile->ulCacheSeek;
            if (ulBytesNeeded > ulAvailable)
                ulBytesNeeded = ulAvailable;
            lItemsRead = (long)ulBytesNeeded / lSize;
            pOut = (unsigned char *)p_vBuffer;
            while (ulBytesNeeded)
            {
                if (ulBytesNeeded + hHandleToFile->ulCacheSeek <= hHandleToFile->ulCacheSize)
                {

                    memcpy(pOut, hHandleToFile->p_ucCache + hHandleToFile->ulCacheSeek, ulBytesNeeded);
                    hHandleToFile->ulCacheSeek += ulBytesNeeded;
                    pOut += ulBytesNeeded;
                    ulBytesNeeded = 0;
                }
                else if (hHandleToFile->ulCacheSeek < hHandleToFile->ulCacheSize)
                {

                    memcpy(pOut, hHandleToFile->p_ucCache + hHandleToFile->ulCacheSeek, hHandleToFile->ulCacheSize - hHandleToFile->ulCacheSeek);
                    ulBytesNeeded -= hHandleToFile->ulCacheSize - hHandleToFile->ulCacheSeek;
                    pOut += hHandleToFile->ulCacheSize - hHandleToFile->ulCacheSeek;
                    hHandleToFile->ulCacheSeek = hHandleToFile->ulCacheSize;
                }
                else
                    FIL_fn_ulReadFromFileToCacheinConcatFile(hHandleToFile);
            }
        }
    }
    return lItemsRead;
}

/* The RLE decode of FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture with the header values, the stream's cache and
   the write position in locals: a byte store into the bitmap no longer makes the compiler reload
   them, and the write steps by the bytes per pixel instead of a product per byte. A byte comes
   straight from the cache while it holds one, otherwise through the read, which refills the
   cache and answers the end of the file (the byte then keeps its value, as with the read alone).
   Same bytes written in the same order, same reads and seeks (docs/PLAN.md
   Performance). */
#define M_FIL_vReadByteOfDecode(_ucByte) \
    if (ulCacheSeek < ulCacheSize) { \
        (_ucByte) = p_ucCache[ulCacheSeek++]; \
    } else { \
        hStream->ulCacheSeek = ulCacheSeek; \
        FIL_fn_lReadFileInConcatFile(&(_ucByte), 1, 1, hStream); \
        p_ucCache   = hStream->p_ucCache; \
        ulCacheSeek = hStream->ulCacheSeek; \
        ulCacheSize = hStream->ulCacheSize; \
    }

static void FIL_fn_vDecodeGFPlanes(unsigned char *p_ucBitMap, unsigned long ulBpp,
                                   unsigned long ulImageSize, unsigned char ucRLECode,
                                   struct FIL_tdstFileInConcatFile_ *hStream)
{
    unsigned char *p_ucCache   = hStream->p_ucCache;
    unsigned long  ulCacheSeek = hStream->ulCacheSeek;
    unsigned long  ulCacheSize = hStream->ulCacheSize;
    unsigned char *p_ucDst;
    unsigned long  ulPlane, ulPixel, ulCount;
    unsigned char  ucByte = 0, ucRepeatVal = 0, ucRepeatCount = 0;

    for (ulPlane = 0; ulPlane < ulBpp; ulPlane++) {
        p_ucDst = p_ucBitMap + ulPlane;
        ulPixel = 0;
        while (ulPixel < ulImageSize) {
            M_FIL_vReadByteOfDecode(ucByte);
            if (ucByte == ucRLECode) {
                M_FIL_vReadByteOfDecode(ucRepeatVal);
                M_FIL_vReadByteOfDecode(ucRepeatCount);
                for (ulCount = ucRepeatCount; ulCount != 0; ulCount--) {
                    *p_ucDst = ucRepeatVal;
                    p_ucDst += ulBpp;
                }
                ulPixel += (unsigned long)ucRepeatCount;
            } else {
                *p_ucDst = ucByte;
                p_ucDst += ulBpp;
                ulPixel++;
            }
        }
    }
    hStream->ulCacheSeek = ulCacheSeek;
}

#undef M_FIL_vReadByteOfDecode

/* 0x00493a40 */
void __cdecl FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(FIL_tdxHandleToConcatFile hConcatFile,
                                         char       *p_szPath,
                                         char       *p_szFilename,
                                         FIL_tdstGF *pGF)
{
    struct FIL_tdstFileInConcatFile_ *hStream;
    FIL_tdstRealGFFileHeader hdr;
    unsigned long  uPlane, uPixel, k;
    unsigned char  ucByte, ucRepeatVal, ucRepeatCount;
    FIL_tdstFileHeader *p_stHeader = &pGF->stFileHeader;

    /* 0x493a5a */
    pGF->p_ucBitMap                = (unsigned char *)0;
    pGF->p_ucPalette               = (unsigned char *)0;
    p_stHeader->uwNbColorInPalette = 0;
    p_stHeader->ulWidth            = 0;
    p_stHeader->ulHeight           = 0;
    p_stHeader->ucBpp              = 0;
    p_stHeader->ucBpcInPalette     = 0;
    p_stHeader->ulImageSize        = 0;
    p_stHeader->ucFormat           = 0xff;

    hStream = (struct FIL_tdstFileInConcatFile_ *)
        FIL_fn_hOpenFileInConcatFile(hConcatFile, p_szPath, p_szFilename);
    if (hStream == NULL)
        return;

    FIL_fn_lReadFileInConcatFile(&hdr, sizeof(hdr), 1, hStream);

    p_stHeader->ulWidth     = hdr.ulWidth;
    p_stHeader->ulHeight    = hdr.ulHeight;
    p_stHeader->ulImageSize = hdr.ulWidth * hdr.ulHeight;
    p_stHeader->ucBpp       = hdr.ucBpp;
    p_stHeader->ucRLECode   = hdr.ucRLECode;
    p_stHeader->ucVersion   = 1;

    if (p_stHeader->ucBpp == 1) {
        p_stHeader->uwNbColorInPalette = 0x100;
        p_stHeader->ucBpcInPalette     = 4;
    }

    if (p_stHeader->ucVersion != 1) {
        char szError[60];

        sprintf(szError, "File is Version: %d, Expected version: %d", p_stHeader->ucVersion, 1);
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(6, g_ucFILModuleId, 0, 1,
                                (long)-1, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, NULL);
    }

    if (p_stHeader->lChromakeyIndex == -1) {
        p_stHeader->ucRed   = 0;
        p_stHeader->ucGreen = 0;
        p_stHeader->ucBlue  = 0;
    }

    pGF->p_ucBitMap = (unsigned char *)TMP_fnp_vMalloc(
        p_stHeader->ucBpp * p_stHeader->ulImageSize);

    if (p_stHeader->uwNbColorInPalette != 0 &&
        p_stHeader->ucBpcInPalette     != 0) {
        pGF->p_ucPalette = (unsigned char *)TMP_fnp_vMalloc(p_stHeader->uwNbColorInPalette * p_stHeader->ucBpcInPalette);
        FIL_fn_lReadFileInConcatFile(
            pGF->p_ucPalette,
            p_stHeader->ucBpcInPalette,
            p_stHeader->uwNbColorInPalette,
            hStream);
    }

    FIL_fn_vDecodeGFPlanes(pGF->p_ucBitMap, (unsigned long)pGF->stFileHeader.ucBpp,
                           (unsigned long)pGF->stFileHeader.ulImageSize,
                           pGF->stFileHeader.ucRLECode, hStream);
    (void)uPlane; (void)uPixel; (void)k;
    (void)ucByte; (void)ucRepeatVal; (void)ucRepeatCount;

    FIL_fn_vCloseFileInConcatFile(&hStream);
}

/* 0x00493c20 */
void __cdecl FIL_fn_vInitGlobalHandleToFileInConcatFile(void)
{
    if (FIL_g_hHandleToFileInConcatFile == NULL) {
        FIL_g_hHandleToFileInConcatFile =
            (FIL_tdstFileInConcatFile *)TMP_fnp_vMalloc(sizeof(FIL_tdstFileInConcatFile));
        FIL_g_hHandleToFileInConcatFile->bUseConcatFile = 1;
        FIL_g_hHandleToFileInConcatFile->ulCacheCheckSum = 0;
        FIL_g_hHandleToFileInConcatFile->p_ucCache =
            (unsigned char *)TMP_fnp_vMalloc(0x40000);
        FIL_g_hHandleToFileInConcatFile->ulCacheSize = 0x40000;
        FIL_g_hHandleToFileInConcatFile->ulCacheSeek =
            FIL_g_hHandleToFileInConcatFile->ulCacheSize;
    }
}

/* 0x00493c80 */
void __cdecl FIL_fn_vFreeGlobalHandleToFileInConcatFile(void)
{
    fn_vFreeBlocks();       /* the level's textures are loaded */
    if (FIL_g_hHandleToFileInConcatFile != NULL) {

        FIL_g_hHandleToFileInConcatFile->ulCacheCheckSum =
            FIL_g_hHandleToFileInConcatFile->ulFileCheckSum;

        FIL_g_hHandleToFileInConcatFile->ulCacheSize  = 0x40000;
        FIL_g_hHandleToFileInConcatFile->ulCacheSeek  =
            FIL_g_hHandleToFileInConcatFile->ulCacheSize;
        FIL_fn_vCloseFileInConcatFile(&FIL_g_hHandleToFileInConcatFile);
    }
}

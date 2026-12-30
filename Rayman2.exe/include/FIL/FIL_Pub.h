#ifndef RAYMAN2_FIL_FIL_PUB_H
#define RAYMAN2_FIL_FIL_PUB_H

#include <stdio.h>
#include "LST/LstDef2.h"

typedef struct FIL_tdstFileNameListElement_ *FIL_tdxHandleToFileNameListElement;
typedef struct FIL_tdstFileNameList_ *FIL_tdxHandleToFileNameList;
typedef struct FIL_tdstConcatFileElement_ *FIL_tdxHandleToConcatFileElement;
typedef struct FIL_tdstConcatFile_ *FIL_tdxHandleToConcatFile;
typedef struct FIL_tdstFileInConcatFile_ *FIL_tdxHandleToFileInConcatFile;

LST2_M_DynamicUseListOf(FIL_tdxHandleToFileNameListElement);

typedef struct FIL_tdstFileNameListElement_
{
 LST2_M_DynamicElementDeclaration(FIL_tdxHandleToFileNameListElement)
 char *szFileName;
} FIL_tdstFileNameListElement_;

typedef struct FIL_tdstFileNameList_
{
 LST2_M_DynamicAnchorDeclaration(FIL_tdxHandleToFileNameListElement) hFileNameListAnchor;
} FIL_tdstFileNameList;

typedef struct FIL_tdstConcatFileElement_
{
    char *p_szFileName;
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    int lPathNumber;
    int lOffset;
    unsigned int ulFileLength;
    unsigned int ulXorCode;
    unsigned int ulCheckSum;
} FIL_tdstConcatFileElement;

typedef struct FIL_tdstConcatFile_
{
    FILE *p_stFile;

    unsigned long ulNumberOfPath;
    unsigned long ulNumberOfFile;
    unsigned char bUseXorCode;
    unsigned char bUseCheckSum;

    unsigned char ucPathXorCode;
    unsigned char ucPathCheckSum;
    char **d_szPathList;

    FIL_tdstConcatFileElement *d_stConcatFileElement;
} FIL_tdstConcatFile;

typedef struct FIL_tdstFileInConcatFile_
{
    unsigned char bUseConcatFile;
    FILE *p_stFile;


    unsigned long ulFileActualSeek;
    unsigned long ulFileEndSeek;
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int ulFileXorCode;
    unsigned int ulFileCheckSum;

    unsigned long ulCacheSeek;
    unsigned long ulCacheSize;
    unsigned int ulCacheCheckSum;
    unsigned char *p_ucCache;
} FIL_tdstFileInConcatFile;

typedef struct FIL_tdstFileHeader_
{
    unsigned long	ulWidth;
    unsigned long	ulHeight;
    unsigned long	ulImageSize;
    long			lChromakeyIndex;
    unsigned short	uwNbColorInPalette;
    unsigned char	ucBpcInPalette;
    unsigned char	ucBpp;
    unsigned char	ucRLECode;
    unsigned char	ucRed;
    unsigned char	ucGreen;
    unsigned char	ucBlue;
    unsigned char	ucFormat;
    unsigned char	ucVersion;
} FIL_tdstFileHeader;

	#pragma pack(push,1)

typedef struct FIL_tdstRealGFFileHeader_
{
    /* the file's 4-byte values (long has 8 bytes on x86_64 Linux) */
    unsigned int  ulFormat;
    unsigned int  ulWidth;
    unsigned int  ulHeight;
    unsigned char ucBpp;
    unsigned char ucRLECode;
} FIL_tdstRealGFFileHeader;

typedef struct FIL_tdstGF_
{
 struct FIL_tdstFileHeader_		stFileHeader;
 unsigned char					*p_ucBitMap;
 unsigned char					*p_ucPalette;
} FIL_tdstGF;

	#pragma pack(pop)

/* 0x004928D0 */
void FIL_fn_vFirstInit(void);

/* 0x00492BF0 */
unsigned long FIL_fn_ulGetFileSize(char *_szFileName);
unsigned char FIL_fn_bDestroyFileOrDirectory(char *_szFileName);
/* 0x00492930 */
/* 0x004929C0 */
unsigned char FIL_fn_bIsFileExist(char *_szFileName);
unsigned char FIL_fn_bValidatePath(char *_p_szStartPath, char *_p_szFileName);

/* 0x00492DA0 */
FIL_tdxHandleToConcatFile FIL_fn_hCreateConcatFileHandle(unsigned long ulNumberOfPath,unsigned long ulNumberOfFiles);
void fn_vDestroyConcatFileHandle(FIL_tdxHandleToConcatFile hConcatFile);
unsigned char FIL_fn_bSetConcatPathElement(FIL_tdxHandleToConcatFile hConcatFile,unsigned long ulPathNumber,char *p_szPathName);
unsigned char FIL_fn_bSetConcatFileElement(FIL_tdxHandleToConcatFile hConcatFile,unsigned long ulFileNumber,char *p_szFileName);
void FIL_fn_vBuildConcatCompleteFileName(char *szCompleteFilename,FIL_tdxHandleToConcatFile hConcatFile,unsigned long ulIndex);
FIL_tdxHandleToConcatFile FIL_fn_vOpenConcatFile(char *p_szFilename);
void FIL_fn_vCloseConcatFile(FIL_tdxHandleToConcatFile *hConcatFile);
FIL_tdxHandleToFileInConcatFile FIL_fn_hOpenFileInConcatFile(FIL_tdxHandleToConcatFile hConcatFile,char *p_szPath,char *p_szFilename);
void FIL_fn_vCloseFileInConcatFile(FIL_tdxHandleToFileInConcatFile *hHandleToFile);
long FIL_fn_lReadFileInConcatFile(void *p_vBuffer,long lSize,long lNumber,FIL_tdxHandleToFileInConcatFile hHandleToFile);

/* 0x00492C30 */
void FIL_fn_vSaveBMPInFile(char *p_szFileName,unsigned char *p_ucSource,unsigned long ulWidth,unsigned long ulHeight,unsigned char ucNumberOfBytesInFile,unsigned char ucNumberOfBytesInSource);

/* 0x00492D80 */
void __cdecl FIL_fn_vFreeBMP(unsigned char **pp_ucMemory);

/* 0x00493a40 */
void FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture(FIL_tdxHandleToConcatFile hConcatFile, char *p_szPath, char *p_szFileName, FIL_tdstGF *_p_stGF);

/* 0x00493C20 */
void FIL_fn_vInitGlobalHandleToFileInConcatFile(void);
void FIL_fn_vFreeGlobalHandleToFileInConcatFile(void);

/* 0x004929F0 */
unsigned char FIL_fn_bIsValidPath(char *_szFileName);

#endif

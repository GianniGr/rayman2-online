#include "FIL/Specif/PC_File.h"
#include "ERM/CpaError.h"
#include "GLI/Memory.h"

#include "cpa_std.h"
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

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

unsigned char g_stInternalGeneral;
#define FIL_g_aucRiffHeaderScratch ((char *)&FIL_g_stRiffHeaderScratch)
#define FIL_g_aucRiffTypeScratch   ((char *)FIL_g_stRiffHeaderScratch.aucType)
#define FIL_g_aucRiffChunkScratch  ((char *)&FIL_g_stRiffChunkScratch)

#include "FIL/FIL_Pub.h"

/* 0x004a68ec */
unsigned char g_ucFILModuleId = 0xFF;

#include "FIL/Specif/PC_Directory.h"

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

char FIL_g_aaszPathRegistry[FIL_PATH_BUFFER_COUNT][FIL_PATH_BUFFER_SIZE];
#include "FIL/Specif/PC_Ini.h"

/* 0x00492650 */
void __cdecl fn_vSetEngineDLLPath(char *szDirectory)
{
    strcpy(FIL_PATH_BUFFER(1), szDirectory);
}

/* 0x00492680 */
char *__cdecl fn_szGetEngineDLLPath(void)
{
    return FIL_PATH_BUFFER(1);
}

/* 0x00492690 */
void __cdecl fn_vSetGameDataPath(char *szDirectory)
{
    strcpy(FIL_PATH_BUFFER(0), szDirectory);
}

/* 0x004926c0 */
char *__cdecl fn_szGetGameDataPath(void)
{
    return FIL_PATH_BUFFER(0);
}

/* 0x004926d0 */
void  __cdecl fn_vSetSaveGameDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(2), szDirectory); }
char *__cdecl FIL_PC_fn_szGetDirectoryOfSaveGame(void)          { return FIL_PATH_BUFFER(2); }

/* 0x00492710 */
void  __cdecl fn_vSetWorldDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(3), szDirectory); }

/* 0x00492740 */
void  __cdecl fn_vSetLevelsDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(4), szDirectory); }
char *__cdecl fn_szGetLevelsDataPath(void)          { return FIL_PATH_BUFFER(4); }

/* 0x00492780 */
void  __cdecl fn_vSetSoundDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(5), szDirectory); }

/* 0x004927b0 */
void  __cdecl fn_vSetGraphicsClassesDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(6), szDirectory); }

/* 0x004927e0 */
void  __cdecl fn_vSetVignettesDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(8), szDirectory); }

char *__cdecl fn_szGetVignettesDataPath(void)          { return FIL_PATH_BUFFER(8); }

/* 0x00492820 */
void  __cdecl fn_vSetOptionsDataPath(char *szDirectory) { strcpy(FIL_PATH_BUFFER(9), szDirectory); }
char *__cdecl FIL_PC_fn_szGetDirectoryOfOptions(void)          { return FIL_PATH_BUFFER(9); }

/* 0x00492860 */
void fn_vComputeTempDataPath(void)
{
    char  *szTemp = FIL_PATH_BUFFER(10);   /* 0x004fb508 */

    FIL_fn_ulGetTempPath(FIL_PATH_BUFFER_SIZE, szTemp);

    /* FIX(BUGS.md#5) */
    /* an empty path (GetTempPathA failed) indexed the byte before the buffer */
    if (szTemp[0] == '\0')
        return;
    if (szTemp[strlen(szTemp) - 1] == '\\' || szTemp[strlen(szTemp) - 1] == '/')
        szTemp[strlen(szTemp) - 1] = '\0';
}

/* 0x004928c0 */
char *__cdecl FIL_PC_fn_szGetTempPath(void)          { return FIL_PATH_BUFFER(10); }

/* 0x004928d0 */
void FIL_fn_vFirstInit(void)
{
    if (g_ucFILModuleId == C_ucModuleNotInitialized)
        g_ucFILModuleId = Erm_fn_ucInitErrMsg();
    g_stInternalGeneral = 0xff;
}

/* 0x004928f0 */
unsigned char __cdecl FIL_fn_bDestroyFileOrDirectory(char *_szFileName)
{
    return FIL_PC_fn_bDestroyFileOrDirectory(_szFileName);
}

/* 0x004929c0 */
unsigned char __cdecl FIL_fn_bIsFileExist(char *_szFileName)
{
    FILE *p_stFile;
    unsigned char bExists;

    bExists = 0;
    p_stFile = fopen(_szFileName, "rb");
    if (p_stFile != NULL) {
        fclose(p_stFile);
        bExists = 1;
    }
    return bExists;
}

/* 0x004929f0 */
unsigned char __cdecl FIL_fn_bIsValidPath(char *_szFileName)
{
    struct _stat local_stat;
    return (unsigned char)(_stat(_szFileName, &local_stat) == 0);
}

/* 0x00492a10 */
unsigned char __cdecl FIL_fn_bValidatePath(char *_p_szStartPath, char *_p_szFileName)
{
    char *pcPath;
    char *pcVar;
    char cSavedChar2;
    char cSavedChar3;
    unsigned char bResult = 1;
    char szFullPath[260];
    char szSavedCwd[260];

    while (strchr(_p_szStartPath, '/') != NULL) {
        *strchr(_p_szStartPath, '/') = '\\';
    }
    while (strchr(_p_szFileName, '/') != NULL) {
        *strchr(_p_szFileName, '/') = '\\';
    }

    if ((_p_szFileName[0] == '\\') || ((_p_szFileName[0] != '\0') && (_p_szFileName[1] == ':'))) {
        strcpy(szFullPath, _p_szFileName);
    } else
    if ((_p_szStartPath[strlen(_p_szStartPath) - 1] == '\\') || (_p_szStartPath[0] == '\0')) {
        sprintf(szFullPath, "%s%s", _p_szStartPath, _p_szFileName);
    } else {
        sprintf(szFullPath, "%s\\%s", _p_szStartPath, _p_szFileName);
    }

    pcPath = strrchr(szFullPath, '\\');
    *pcPath = '\0';

    if (_access(szFullPath, 0) == -1) {

    *pcPath = '\\';
    pcPath = szFullPath;
    _getcwd(szSavedCwd, sizeof(szSavedCwd));

    if ((pcPath[0] != '\0') && (pcPath[1] == ':')) {
        cSavedChar2 = pcPath[2];
        pcPath[2] = '\\';
        cSavedChar3 = pcPath[3];
        pcPath[3] = '\0';
        if (_chdir(pcPath) == -1)
            bResult = 0;
        pcPath[2] = cSavedChar2;
        pcPath[3] = cSavedChar3;
    }

    while (bResult && (pcVar = strchr(pcPath, '\\')) != NULL) {
        *pcVar = '\0';
        if (*pcPath != '\0') {
            if (_chdir(pcPath) == -1) {
                _mkdir(pcPath);
                if (_chdir(pcPath) == -1) {
                    bResult = 0;
                }
            }

            pcPath += strlen(pcPath) + 1;
            *pcVar = '\\';
        } else {

            _chdir("\\");

            *pcVar = '\\';
            pcPath = pcVar + 1;
        }
    }

    if (_chdir(szSavedCwd) == -1) {
        bResult = 0;
    }
    }

    return bResult;
}

unsigned long __cdecl FIL_fn_ulGetFileSize(char *szFileName)
{
    int iHandle;
    long lLength = 0;

    iHandle = _open(szFileName, _O_BINARY, _S_IREAD);
    if (iHandle != -1) {
        lLength = _filelength(iHandle);
        _close(iHandle);
    }

    return (unsigned long)lLength;
}

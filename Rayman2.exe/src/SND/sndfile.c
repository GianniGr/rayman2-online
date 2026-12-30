#include <stdio.h>
#include <string.h>

#include "SND/SND.h"
#include "SND/snderr.h"
#include "SND/sndfile.h"
#include "SND/Specif/PC_SndFile.h"

static char SND_PC_szSoftDirectory[0x100] = ".";   /* 0x004A2538 */

static char SND_PC_szDataDirectory[SND_PC_C_iMaxDataDirectory][SND_PC_C_iMaxPathLength];   /* 0x004B7500 */
static int  SND_PC_iDataDirectoryCount;            /* 0x004B8500 */

#include "acp_opfi.h"

void SND_CALL SND_fn_vSetSoftDirectory(char *czDir)
{
    strcpy(SND_PC_szSoftDirectory, czDir);
}

char * SND_CALL SND_fn_szGetSoftDirectory(void)
{
    return SND_PC_szSoftDirectory;
}

void SND_CALL SND_fn_vAddDataDirectory(const char *szDir)
{
    if (!SND_fn_bIsDataDirectory(szDir))
    {
        if (SND_PC_iDataDirectoryCount < SND_PC_C_iMaxDataDirectory)
        {
            strcpy(SND_PC_szDataDirectory[SND_PC_iDataDirectoryCount], szDir);
            SND_PC_iDataDirectoryCount = SND_PC_iDataDirectoryCount + 1;
            return;
        }
        SND_fn_vDisplayError(8, "Too many SoundData directories");
    }
    return;
}

int SND_CALL SND_fn_iGetIdDataDirectory(const char *szDir)
{
    int   iId;

    for (iId = 0; iId < SND_PC_iDataDirectoryCount; iId++)
    {
        if (_stricmp(SND_PC_szDataDirectory[iId], szDir) == 0)
            return iId;
    }
    return -1;
}

SndBool SND_CALL SND_fn_bIsDataDirectory(const char *szDir)
{
    int iId;

    iId = SND_fn_iGetIdDataDirectory(szDir);
    return iId != -1;
}

/* The search of SND_fn_vResolveFileName: the file it finds, open for reading; OPENFILESND_FAILED and no
   message if it is in no directory */
tdhSndFile SND_CALL SND_fn_hFindAndOpenFile(char *czRelativeName, char *czAbsoluteName)
{
    int    iDir;
    tdhSndFile hFile;
    char   szPath[SND_PC_C_iMaxPathLength];

    for (iDir = 0; iDir < SND_PC_iDataDirectoryCount; iDir = iDir + 1)
    {
        strcpy(szPath, SND_PC_szDataDirectory[iDir]);
        strcat(szPath, czRelativeName);
        hFile = SND_fn_hOpenFileReadSnd(szPath);
        if (hFile != OPENFILESND_FAILED)
        {
            strncpy(czAbsoluteName, szPath, SND_PC_C_iMaxPathLength);
            return hFile;
        }
    }
    for (iDir = 0; iDir < SND_PC_iDataDirectoryCount; iDir = iDir + 1)
    {
        sprintf(szPath, "%c\\\\", (int)g_cCDROM);
        strcat(szPath, SND_PC_szDataDirectory[iDir]);
        strcat(szPath, czRelativeName);
        hFile = SND_fn_hOpenFileReadSnd(szPath);
        if (hFile != OPENFILESND_FAILED)
        {
            strncpy(czAbsoluteName, szPath, SND_PC_C_iMaxPathLength);
            return hFile;
        }
    }
    return OPENFILESND_FAILED;
}

/* SND_fn_vResolveFileName and the open of the file it finds, in one: a second open is a second way to
   the disk (docs/DEVIATIONS.md 112) */
tdhSndFile SND_CALL SND_fn_hResolveAndOpenFile(char *czRelativeName, char *czAbsoluteName)
{
    char       szMsg[0x100];
    tdhSndFile hFile = SND_fn_hFindAndOpenFile(czRelativeName, czAbsoluteName);

    if (hFile != OPENFILESND_FAILED)
        return hFile;
    sprintf(szMsg, "File %s cannot be found in any DataDirectory", czRelativeName);
    SND_fn_vDisplayError(10, szMsg);
    strncpy(czAbsoluteName, czRelativeName, SND_PC_C_iMaxPathLength);
    return SND_fn_hOpenFileReadSnd(czAbsoluteName);
}

void SND_CALL SND_fn_vResolveFileName(char *czRelativeName, char *czAbsoluteName)
{
    tdhSndFile hFile = SND_fn_hResolveAndOpenFile(czRelativeName, czAbsoluteName);

    if (hFile != OPENFILESND_FAILED)
        SND_fn_vCloseFileSnd(hFile);
}

SndBool SND_CALL SND_fn_bLoadDataInMemAndSwap(void *adr, unsigned long ulNbBytes, char *czFileName,
                                               unsigned long ulOffset, SndBool bSwap)
{
    tdhSndFile hFile;
    unsigned long dwRead;
    int            iPairs;
    unsigned char *p;
    unsigned char  ucTmp;

    hFile = SND_fn_hOpenFileReadSnd(czFileName);
    if (hFile != OPENFILESND_FAILED)
    {
        SND_fn_dwSeekFileSnd(hFile, ulOffset, SEEKFILESND_BEGIN);
        dwRead = SND_fn_dwReadFileSnd(hFile, ulNbBytes, adr);
        SND_fn_vCloseFileSnd(hFile);
        if (bSwap != 0)
        {
            p = (unsigned char *)adr;
            for (iPairs = (int)(ulNbBytes >> 1); iPairs > 0; iPairs = iPairs - 1)
            {
                ucTmp = *p;
                *p = p[1];
                p[1] = ucTmp;
                p = p + 2;
            }
        }
        return dwRead == ulNbBytes;
    }
    return FALSE;
}

SndBool SND_CALL SND_fn_bLoadDataInMem(void *adr, unsigned long ulNbBytes, char *czFileName,
                                        unsigned long ulOffset)
{
    return SND_fn_bLoadDataInMemAndSwap(adr, ulNbBytes, czFileName, ulOffset, 0);
}

tdhSndFile SND_CALL SND_fn_hOpenFileReadSnd(char *czFileName)
{
    return SND_fn_hOpenFileSnd(czFileName, OPENFILESND_READ);
}

unsigned long SND_CALL SND_fn_dwReadFileSnd(tdhSndFile hSndFile, unsigned long dwNbBytes, void *ptr)
{
    unsigned long dwRead;

    dwRead = 0;
    SND_fn_bReadFileSnd(hSndFile, ptr, dwNbBytes, &dwRead);
    return dwRead;
}

unsigned long SND_CALL SND_fn_dwSeekFileSnd(tdhSndFile hSndFile, unsigned long dwOffset, unsigned long dwOrigin)
{
    return SND_fn_ulSeekFileSnd(hSndFile, dwOffset, dwOrigin);
}

void SND_CALL SND_fn_vCloseFileSnd(tdhSndFile hSndFile)
{
    SND_fn_bCloseFileSnd(hSndFile);
}

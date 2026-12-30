#include <stddef.h>
#include <string.h>

#include "SND/SND.h"
#include "SND/Specif/PC_Snddll.h"
#include "SND/Specif/PC_Drivers.h"
#include "SNX/errSnd.h"

#include "SND/snderr.h"
#include "FIL/Specif/PC_Ini.h"
#include "SND/sndfile.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"
#include "SND/sndspace.h"

#include <stdio.h>

static char SND_PC_szDllDir[0x100] = ".";   /* 0x004A3E18 */


static long SND_PC_lMpegOn = 0;                 /* 0x004B94A0 */
static long SND_PC_lCdOn = 0;                   /* 0x004B94A4 */
static long SND_PC_lWavOn = 0;                  /* 0x004B94A8 */
static long SND_PC_lAdpcmOn = 0;                /* 0x004B94AC */
static long SND_PC_lRecordOn = 0;               /* 0x004B94B0 */
static long SND_PC_lSupervisaterOn = 0;         /* 0x004B94B4 */
static char SND_PC_szCpaIniPath[0x100] = { 0 }; /* 0x004B94B8 */
static long SND_PC_lSoundOnOff = 1;             /* 0x004A3F18 */

void __cdecl SND_PC_fn_vLoadSxdDistances(RollOffParam *p_stRollOff)
{
    char szValue[0x100];
    float fBack;
    float fSatur;

    FIL_fn_ulGetProfileString("Options", "SXD_DIST_SATUR", "None", szValue, sizeof(szValue) - 1, SND_PC_szCpaIniPath);
    if (strcmp(szValue, "None") == 0)
    {
        p_stRollOff->rDistSatur = C_ROLLOFFPARAM_DEFAULT;
    }
    else
    {
        sscanf(szValue, "%f", &fSatur);
        p_stRollOff->rDistSatur = M_DoubleToRealSnd(fSatur);
    }
    FIL_fn_ulGetProfileString("Options", "SXD_DIST_BACK", "None", szValue, sizeof(szValue) - 1, SND_PC_szCpaIniPath);
    if (strcmp(szValue, "None") == 0)
    {
        p_stRollOff->rDistBackGround = C_ROLLOFFPARAM_DEFAULT;
    }
    else
    {
        sscanf(szValue, "%f", &fBack);
        p_stRollOff->rDistBackGround = M_DoubleToRealSnd(fBack);
    }
}

void __cdecl SND_PC_fn_vLoadDriversFromIni(long *plAppInfo)
{
    char szValue[0x100];
    RollOffParam stRollOff;

    strncpy(SND_PC_szDllDir, SND_fn_szGetSoftDirectory(), sizeof(SND_PC_szDllDir) - 1);
    strncpy(SND_PC_szCpaIniPath, SND_PC_szDllDir, sizeof(SND_PC_szCpaIniPath) - 1);
    strncat(SND_PC_szCpaIniPath, "\\", sizeof(SND_PC_szCpaIniPath) - 1 - strlen(SND_PC_szCpaIniPath));
    strncat(SND_PC_szCpaIniPath, "SND_CPA.INI", sizeof(SND_PC_szCpaIniPath) - 1 - strlen(SND_PC_szCpaIniPath));

    FIL_fn_ulGetProfileString(NULL, NULL, "None", szValue, sizeof(szValue) - 1, SND_PC_szCpaIniPath);
    if (szValue[0] == '\0' || strcmp(szValue, "None") == 0)
    {
        sprintf(szValue, "The INI file doesn't exist (%s)", SND_PC_szCpaIniPath);
        SND_fn_vDisplayError(E_uwSndINIFileNotFound, szValue);
    }

    FIL_fn_ulGetProfileString("Options", "Sound_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
    if (strcmp(szValue, "OFF") == 0)
    {
        SND_PC_lSoundOnOff = 0;
        SND_PC_lAdpcmOn = 0;
        SND_PC_lMpegOn = 0;
        SND_PC_lCdOn = 0;
        SND_PC_lWavOn = 0;
        SND_PC_lRecordOn = 0;
        SND_PC_lSupervisaterOn = 0;
    }
    else
    {
        FIL_fn_ulGetProfileString("Options", "MPEG_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
        if (strcmp(szValue, "ON") == 0)
        {
            SND_PC_lMpegOn = 1;
        }
        FIL_fn_ulGetProfileString("Options", "CD_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
        if (strcmp(szValue, "ON") == 0)
        {
            SND_PC_lCdOn = 1;
        }
        /* the two drivers in the exe are on unless switched off: a game folder without Snd_Cpa.ini has
           sound too (the original needs ON and the driver's file; docs/DEVIATIONS.md) */
        FIL_fn_ulGetProfileString("Options", "WAV_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
        if (strcmp(szValue, "OFF") != 0)
        {
            SND_PC_lWavOn = 1;
        }
        FIL_fn_ulGetProfileString("Options", "ADPCM_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
        if (strcmp(szValue, "OFF") != 0)
        {
            SND_PC_lAdpcmOn = 1;
        }
        FIL_fn_ulGetProfileString("Options", "RECORD_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
        if (strcmp(szValue, "ON") == 0)
        {
            SND_PC_lRecordOn = 1;
        }
    }


    SND_PC_fn_vLoadSxdDistances(&stRollOff);
    SND_fn_vSetDefaultRollOff(&stRollOff);

    FIL_fn_ulGetProfileString("Options", "SUPERVISATER_ON_OFF", "None", szValue, sizeof(szValue), SND_PC_szCpaIniPath);
    if (strcmp(szValue, "ON") == 0)
    {
        SND_PC_lSupervisaterOn = 1;
    }
}


SndBool __cdecl SND_PC_fn_bIsWavOn(void)
{
    return (SndBool)(SND_PC_lWavOn != 0);
}

SndBool __cdecl SND_PC_fn_bIsAdpcmOn(void)
{
    return (SndBool)(SND_PC_lAdpcmOn != 0);
}


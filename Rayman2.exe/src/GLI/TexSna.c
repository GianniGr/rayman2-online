#include "GLI.h"
#include "GLI/VisuSet.h"
#include "GLI/watrplan.h"
#include "GLI/Camera.h"
#include "GLI/Texture.h"
#include "FIL/FIL_Pub.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "MMG/Specif/PC_SNAReloc.h"
#include "TEX.H"
#include "GLI/Init_Gli.h"
#include "GAM/Specif/PC_GameITF.h"
#include "MTH/MTH3D.h"
#include "GAM.h"
#include "GLI/Specif/PC_Globals.h"
#include "acp_opfi.h"
#include "POS.h"
#include "GLI/Object.h"
#include "GLI/Proj.h"
#include "GLI/sprite.h"

#include "ISI/ISI_Ext.h"
#include "GLI/Cache.h"
#include "ERM/CpaError.h"

#include "GLI/GLI_BigGlobals.h"

/* 0x004A05C0 */
char GLI_PC_g_aszTexArchiveFileName[0x100] = "BINARY_TEX_GLOBALS.BIN";


#include "GLI/VisuS_st.h"

/* 0x00423610 */
void TEX_SetNameOfBinaryFile(unsigned char *p_ucBinaryFile)
{
    strcpy((char *)GLI_PC_g_szTexArchiveFileName, (char *)p_ucBinaryFile);
}

/* 0x00423640 */
void __cdecl TEX_vLoadGlobales(void)
{
    FILE *pFile;
    int iDialog;
    unsigned int ulTotal;
    unsigned int ulCount;
    size_t ulIdx;
    unsigned long *pulSlot;
    char szBase[256];

    pFile = fopen(GLI_PC_g_aszTexArchiveFileName, "rb");
    if (pFile == NULL)
    {
        strcpy(szBase, GLI_PC_g_aszTexArchiveFileName);
        sprintf(GLI_PC_g_aszTexArchiveFileName, "%c\\\\%s", (int)g_cCDROM, szBase);
        pFile = fopen(GLI_PC_g_aszTexArchiveFileName, "rb");
        while (pFile == NULL)
        {
            iDialog = Erm_fn_iMessageBox("Please insert the CD", "Please insert the CD", MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iDialog == 2)
            {
                GLI_FatalExitOrSleep();
            }
            pFile = fopen(GLI_PC_g_aszTexArchiveFileName, "rb");
        }
        strcpy(GLI_PC_g_aszTexArchiveFileName, szBase);
    }
    fread(&ulTotal, 4, 1, pFile);
    fread(&ulCount, 4, 1, pFile);
    fread(&GLI_gs_aDEFTableOfTextureAlreadyRead[ulTotal - ulCount], ulCount, 4, pFile);
    fread(&GLI_gs_lNumberOfTextureToCreate, 1, 4, pFile);
    fread(GLI_gs_aDEFTableOfTextureMemoryChannels, ulTotal, 4, pFile);
    fread(&GLI_gsCurrentMemoryChannel, 1, 4, pFile);
    fclose(pFile);
    SNA_fn_xReadOpenGlobalTextureFile();
    ulIdx = ulTotal - ulCount;
    if (ulIdx < ulTotal)
    {
        pulSlot = (unsigned long *)GLI_gs_aDEFTableOfTextureAlreadyRead + ulIdx;
        do
        {
            SNA_fn_vRelocateTexturePointer(pulSlot);
            ulIdx++;
            pulSlot++;
        } while (ulIdx < ulTotal);
    }
    SNA_fn_vCloseGlobalTextureFile();
}

/* 0x004237f0 */
void __cdecl TEX_vLoadGlobalesFix(void)
{
    FILE *pFile;
    int iDialog;
    unsigned int ulTotal;
    unsigned int ulCount;
    unsigned long ulIdx;
    unsigned long *pulSlot;
    char szBase[256];

    GLI_fn_vUnallocAllTextures();
    pFile = fopen(GLI_PC_g_aszTexArchiveFileName, "rb");
    if (pFile == NULL)
    {
        strcpy(szBase, GLI_PC_g_aszTexArchiveFileName);
        sprintf(GLI_PC_g_aszTexArchiveFileName, "%c\\\\%s", (int)g_cCDROM, szBase);
        pFile = fopen(GLI_PC_g_aszTexArchiveFileName, "rb");
        while (pFile == NULL)
        {
            iDialog = Erm_fn_iMessageBox("Please insert the CD", "Please insert the CD", MB_TOPMOST | MB_ICONEXCLAMATION | MB_RETRYCANCEL);
            if (iDialog == 2)
            {
                GLI_FatalExitOrSleep();
            }
            pFile = fopen(GLI_PC_g_aszTexArchiveFileName, "rb");
        }
        strcpy(GLI_PC_g_aszTexArchiveFileName, szBase);
    }
    fread(&ulTotal, 4, 1, pFile);
    fread(&ulCount, 4, 1, pFile);
    fread(GLI_gs_aDEFTableOfTextureAlreadyRead, ulCount, 4, pFile);
    fread(&GLI_gs_lNumberOfTextureToCreate, 1, 4, pFile);
    fread(GLI_gs_aDEFTableOfTextureMemoryChannels, ulCount, 4, pFile);
    fread(&GLI_gsCurrentMemoryChannel, 1, 4, pFile);
    fclose(pFile);
    SNA_fn_xReadOpenGlobalTextureFile();
    ulIdx = 0;
    if (ulIdx < ulTotal)
    {
        pulSlot = (unsigned long *)GLI_gs_aDEFTableOfTextureAlreadyRead;
        do
        {
            SNA_fn_vRelocateTexturePointer(pulSlot);
            ulIdx++;
            pulSlot++;
        } while (ulIdx < ulTotal);
    }
    SNA_fn_vCloseGlobalTextureFile();
}

#include "GEO/GeoSprit.h"
#include "GMT/GmtFunct.h"

#include "GLD/GLD_Pub.h"

#include "GLI/Vpt3D.h"

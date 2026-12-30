/*
 =======================================================================================
  Name        : WideTex.c
  Description : level data for targets with wide pointers: the texture archive's table
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data")
  The texture archive file (.ptx) holds the table of the textures already read
  (GLI_gs_aDEFTableOfTextureAlreadyRead) as 32-bit pointers into the level's images, the
  number of textures to create, the memory channels' table and one value; the engine reads it
  into its tables and relocates the pointers (GLI/misc_trivial.c TEX_vLoadGlobales,
  ..Full). Here the pointers are read with the file's relocation table and each slot takes the
  native texture built from the same source (the table is a root: the fix's textures are read
  here before any object of the fix's that uses them).
 =======================================================================================
 */

#include <stdio.h>
#include <stdlib.h>

#include "GLI/Specif/PC_Globals.h"
#include "GLI/Cache.h"
#include "GLI/Texture.h"
#include "GLI/Specif/PC_TexSna.h"
#include "GLI.h"
#include "GLI/Init_Gli.h"
#include "MMG/Specif/PC_SNAReloc.h"
#include "MMG/SNA_wide.h"
#include "GAM/Specif/WideLoad.h"

#define C_ulNbTextureSlots  1024    /* GLI_gs_aDEFTableOfTextureAlreadyRead */

/* a dword of the file the engine reads raw (fread, no relocation) */
static unsigned long fn_ulRawDword(void)
{
    unsigned char a_ucData[4];

    SNA_fn_vWideGptRaw(a_ucData, 4);
    return (unsigned long)a_ucData[0] | ((unsigned long)a_ucData[1] << 8)
         | ((unsigned long)a_ucData[2] << 16) | ((unsigned long)a_ucData[3] << 24);
}

/* In place of GLI_vEndofGeometricLoad (GLI/misc_trivial.c), at the same points of the fix's and the
   level's loads: the texture archive file named by TEX_SetNameOfBinaryFile, with the
   relocation table the engine's state names. */
void GLI_fn_vWideLoadTextureArchive(void)
{
    unsigned long ulTotal;
    unsigned long ulCount;
    unsigned long ulFirst;
    unsigned long ulNbChannels;
    unsigned long ulIndex;
    unsigned long ulValue;
    unsigned long ulUnresolved = 0;
    unsigned char bPointer;
    unsigned char bOk;
    const char *szReport;
    FILE *p_stFile;

    /* the full load (TEX_vLoadGlobalesFix) empties the tables first */
    if (g_bSaveLoadFix != 0)
        GLI_fn_vUnallocAllTextures();
    if (!SNA_fn_bWideOpenGpt(GLI_PC_g_aszTexArchiveFileName))
    {
        /* the file not on the disk: the engine's own load (it asks for the CD) */
        GLI_vEndofGeometricLoad();
        return;
    }
    ulTotal = fn_ulRawDword();
    ulCount = fn_ulRawDword();
    /* the tail load (TEX_vLoadGlobales) keeps the fix's slots before the level's */
    ulFirst = g_bSaveLoadFix == 0 ? ulTotal - ulCount : 0;
    ulNbChannels = g_bSaveLoadFix == 0 ? ulTotal : ulCount;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        ulValue = SNA_fn_ulWideGptLong(&bPointer);
        if (ulFirst + ulIndex >= C_ulNbTextureSlots)
            continue;
        GLI_gs_aDEFTableOfTextureAlreadyRead[ulFirst + ulIndex] = NULL;
        if (ulValue == 0)
            continue;
        if (bPointer)
            GLI_gs_aDEFTableOfTextureAlreadyRead[ulFirst + ulIndex] = fn_p_stLoadTexture((SNA_tdxWideAddress)ulValue);
        if (GLI_gs_aDEFTableOfTextureAlreadyRead[ulFirst + ulIndex] == NULL)
            ulUnresolved++;
    }
    GLI_gs_lNumberOfTextureToCreate = (long)fn_ulRawDword();
    for (ulIndex = 0; ulIndex < ulNbChannels; ulIndex++)
    {
        ulValue = fn_ulRawDword();
        if (ulIndex < C_ulNbTextureSlots)
            GLI_gs_aDEFTableOfTextureMemoryChannels[ulIndex] = ulValue;
    }
    GLI_gsCurrentMemoryChannel = fn_ulRawDword();
    bOk = SNA_fn_bWideCloseGpt();

    if (g_bSaveLoadFix == 0)
        GLI_vComputeTextures();
    if (SNA_g_PTCRelocationTable != NULL)
        SNA_fn_pFreeRelocationTable(SNA_g_PTCRelocationTable);
    SNA_g_PTCRelocationTable = NULL;

    szReport = getenv("R2_WIDE_REPORT");
    if (szReport != NULL && (p_stFile = fopen(szReport, "a")) != NULL)
    {
        fprintf(p_stFile, "ptx %s slots %lu unresolved %lu read %s\n", GLI_PC_g_aszTexArchiveFileName, ulCount,
                ulUnresolved, bOk ? "ok" : "bad");
        fclose(p_stFile);
    }
}

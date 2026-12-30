#include <stdio.h>

#include "SAI/SAI.h"
#include "SAI/Sai_Save.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"
#include "FIL/FIL_Pub.h"
#include "FIL/Specif/PC_File.h"
#include "FIL/Specif/PC_Ini.h"
#include "CMP/Specif/PC_Codec.h"

/* 0x004B72E4 */
static unsigned char SAI_g_ucBitstreamByte = 0;
static unsigned char SAI_g_ucBitstreamCount = 0;

#include "SAI/ErmSai.h"

static void fn_vResetBitstream(void);
static void __cdecl fn_vFlushBitstream(FILE *p_File);
static unsigned char __cdecl fn_ucSaveGameTableValue(SAI_tdxHandleToListEntry hListEntry, FILE *p_File);

/* 0x0044a650 */
unsigned char __cdecl SAI_fn_ucSaveAllGameTableValues(
    struct SAI_tdstInternalStructure_ *p_stInternalStructure, char *_p_cBuffer, SAI_tdeFlags _eFlags)
{
    SAI_tdxHandleToListEntry hListEntry = p_stInternalStructure->p_stFirstEntry;
    unsigned char            bReturn    = SAI_TRUE;
    FILE                    *p_File;
    char                     szTmpPath[260];

    sprintf(szTmpPath, "%s/TT.tmp", FIL_PC_fn_szGetTempPath());
    (void)FIL_PC_M_bDeleteFile(szTmpPath);
    FIL_fn_bValidatePath(".", _p_cBuffer);

    p_File = fopen(szTmpPath, "wb");
    if (p_File != NULL)
    {
        fn_vResetBitstream();

        while(hListEntry)
        {
            if( hListEntry->eFlags & _eFlags )
                fn_ucSaveGameTableValue(hListEntry, p_File);
            hListEntry=hListEntry->p_stNextEntry;
        }
        fn_vFlushBitstream(p_File);
        fclose(p_File);
        CMP_PC_fn_vEncodeFile(szTmpPath, _p_cBuffer, 2);
    }
    else
        bReturn = SAI_FALSE;
    (void)FIL_PC_M_bDeleteFile(szTmpPath);
    return bReturn;
}

static void __cdecl fn_vWriteBit(unsigned char ucValue, unsigned char ucBitPos, FILE *p_File);

/* 0x0044a730 */
static unsigned char __cdecl fn_ucSaveGameTableValue(SAI_tdxHandleToListEntry hListEntry, FILE *_d_cBuffer)
{
    unsigned char bReturn = SAI_TRUE;

    switch( hListEntry->eFlags & C_TypesFlags )
    {
     case SAI_eType8:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
            fwrite(&hListEntry->uData.ucCharData, 1, 1, _d_cBuffer);
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
            fwrite(hListEntry->p_vDataPointer, 1, 1, _d_cBuffer);
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     case SAI_eType16:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
            fwrite(&hListEntry->uData.uwShortData, 1, 2, _d_cBuffer);
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
            fwrite(hListEntry->p_vDataPointer, 1, 2, _d_cBuffer);
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     case SAI_eType32:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
            fwrite(&hListEntry->uData.ulLongData, 1, 4, _d_cBuffer);
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
            fwrite(hListEntry->p_vDataPointer, 1, 4, _d_cBuffer);
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     case SAI_eType64:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
            fwrite(&hListEntry->uData.i64Long64Data, 1, 8, _d_cBuffer);
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
            fwrite(hListEntry->p_vDataPointer, 1, 8, _d_cBuffer);
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     case SAI_eTypeXX:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
            fwrite(hListEntry->uData.stArrayData.p_ucPointer, hListEntry->uData.stArrayData.ulArraySize, 1, _d_cBuffer);
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
            fwrite(hListEntry->p_vDataPointer, hListEntry->uData.stArrayData.ulArraySize, 1, _d_cBuffer);
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     case SAI_eTypePointer:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
        {
            fwrite(&hListEntry->uData.stPointerData.uwBlocAndModuleID, 1, 2, _d_cBuffer);
            fwrite(&hListEntry->uData.stPointerData.p_vPointer,        1, 4, _d_cBuffer);
        }
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
        {

            unsigned short uwBlocId;
            void *p_vBeginBloc;
            void *p_vPointer = (void*)(*((void**)hListEntry->p_vDataPointer));
            if( p_vPointer != NULL )
            {
                Mmg_fn_vWhereIs( (void*)p_vPointer, &uwBlocId, &p_vBeginBloc );
                if( uwBlocId == 0xFFFF )
                    p_vPointer  = (void*)p_vPointer;
                else
                    p_vPointer  = (void*)( (intptr_t)p_vPointer - (intptr_t)p_vBeginBloc );
            }
            else
                uwBlocId = 0xffff;
            fwrite(&uwBlocId, 1, 2, _d_cBuffer);
            fwrite(&p_vPointer, 1, 4, _d_cBuffer);
        }
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     case SAI_eType1:
        if( (hListEntry->eFlags & SAI_ePlayerSaveTableValue) || (hListEntry->eFlags & SAI_eLevelSaveTableValue) )
            fn_vWriteBit(hListEntry->uData.stBooleanData.ucCharData,
                         hListEntry->uData.stBooleanData.ucBitPosition, _d_cBuffer);
        else if( (hListEntry->eFlags & SAI_ePlayerSaveCurrentValue) || (hListEntry->eFlags & SAI_eLevelSaveCurrentValue) )
            fn_vWriteBit(*(unsigned char *)hListEntry->p_vDataPointer,
                         hListEntry->uData.stBooleanData.ucBitPosition, _d_cBuffer);
        else
            M_SAIFatalError(E_uwSAI_InvalidSaveMode);
        break;
     default:
        bReturn = SAI_FALSE;
        break;
    }
    return bReturn;
}

static unsigned char __cdecl fn_uReadBit(FILE *p_File);

/* 0x0044aaf0 */
unsigned char __cdecl fn_ucLoadGameTableValue(SAI_tdxHandleToListEntry hListEntry, FILE *p_File)
{
    unsigned char bReturn = SAI_TRUE;

    if (!feof(p_File))
    switch( hListEntry->eFlags & C_TypesFlags )
    {
     case SAI_eType8:
        fread(&hListEntry->uData.ucCharData, 1, 1, p_File);
        break;
     case SAI_eType16:
        fread(&hListEntry->uData.uwShortData, 1, 2, p_File);
        break;
     case SAI_eType32:
        fread(&hListEntry->uData.ulLongData, 1, 4, p_File);
        break;
     case SAI_eType64:
        fread(&hListEntry->uData.i64Long64Data, 1, 8, p_File);
        break;
     case SAI_eTypeXX:
        fread(hListEntry->uData.stArrayData.p_ucPointer,
              hListEntry->uData.stArrayData.ulArraySize, 1, p_File);
        break;
     case SAI_eTypePointer:
        fread(&hListEntry->uData.stPointerData.uwBlocAndModuleID, 1, 2, p_File);
        fread(&hListEntry->uData.stPointerData.p_vPointer,        1, 4, p_File);
        break;
     case SAI_eType1:
        hListEntry->uData.stBooleanData.ucCharData =
            (unsigned char)(fn_uReadBit(p_File)
                            << hListEntry->uData.stBooleanData.ucBitPosition);
        break;
     default:
        bReturn = SAI_FALSE;
        break;
    }
    return bReturn;
}

/* 0x0044ac10 */
unsigned char __cdecl SAI_fn_ucLoadAllGameTableValues(
    struct SAI_tdstInternalStructure_ *p_stInternalStructure, char *_p_cBuffer, SAI_tdeFlags _eFlags)
{
    SAI_tdxHandleToListEntry hListEntry = p_stInternalStructure->p_stFirstEntry;
    unsigned char            bReturn    = SAI_FALSE;
    FILE                    *p_File;
    char                     szTmpPath[260];

    sprintf(szTmpPath, "%s/TT.tmp", FIL_PC_fn_szGetTempPath());
    (void)FIL_PC_M_bDeleteFile(szTmpPath);

    if (CMP_PC_fn_bDecodeFile(_p_cBuffer, szTmpPath, 2) &&
        (p_File = fopen(szTmpPath, "rb")) != NULL)
    {
        fn_vResetBitstream();

        while(hListEntry)
        {
            if( hListEntry->eFlags & _eFlags )
                fn_ucLoadGameTableValue(hListEntry, p_File);
            hListEntry=hListEntry->p_stNextEntry;
        }
        fclose(p_File);
        bReturn = SAI_TRUE;
    }
    (void)FIL_PC_M_bDeleteFile(szTmpPath);
    return bReturn;
}

/* 0x0044acd0 */
static void __cdecl fn_vWriteBit(unsigned char ucValue, unsigned char ucBitPos, FILE *p_File)
{
    SAI_g_ucBitstreamByte |= (unsigned char)(((ucValue >> ucBitPos) & 1) << SAI_g_ucBitstreamCount);
    SAI_g_ucBitstreamCount++;
    if (SAI_g_ucBitstreamCount > 7)
        fn_vFlushBitstream(p_File);
}

/* 0x0044ad20 */
static unsigned char __cdecl fn_uReadBit(FILE *p_File)
{
    unsigned long ulBit;

    if (SAI_g_ucBitstreamCount == 0 || SAI_g_ucBitstreamCount > 7)
    {
        if (fread(&SAI_g_ucBitstreamByte, 1, 1, p_File) == 0)
            return 0xff;
        SAI_g_ucBitstreamCount = 0;
    }
    ulBit = ((unsigned long)SAI_g_ucBitstreamByte >> SAI_g_ucBitstreamCount) & 1;
    SAI_g_ucBitstreamCount++;
    return (unsigned char)ulBit;
}

/* 0x0044ad70 */
static void fn_vResetBitstream(void)
{
    SAI_g_ucBitstreamByte  = 0;
    SAI_g_ucBitstreamCount = 0;
}

/* 0x0044ad80 */
static void __cdecl fn_vFlushBitstream(FILE *p_File)
{
    if (SAI_g_ucBitstreamCount != 0)
    {
        fwrite(&SAI_g_ucBitstreamByte, 1, 1, p_File);
        SAI_g_ucBitstreamByte  = 0;
        SAI_g_ucBitstreamCount = 0;
    }
}

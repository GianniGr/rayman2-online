/*
 =======================================================================================
  Name        : WideBnk.c
  Description : Sound banks read at the retail layout (RAYMAN2_WIDE_LEVELS)

  A bank file (.bnm) holds the 32-bit memory image of its primary part: the head
  (tdstSndBankHead), the events (SND_tdstBlockEvent), the resources (tduBlockResource, in
  their disk form) and the arrays the sequences, switches, splits, themes and randoms point
  to by offset (the elements' references are identifiers until the bank is linked). The
  sample data follow. SND/sndldbin.c reads the image as it is and relocates the two list
  anchors; where pointers or longs are wider the structures are larger, so the image is read
  here member by member (the tables below: the member's retail offset, its native offset,
  its kind) into the same structures at the native layout, the arrays placed one after the
  other behind the resources, their offsets and sizes those of the native image.

  On the retail layout (x86) the native image is the file's image again: the report (file
  named by R2_WIDE_REPORT) counts the table offsets that are not the compiler's (layout) and
  the image bytes that differ from the file's (differ); both 0 when the tables are right.
 =======================================================================================
 */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "SND/snddef.h"
#include "SND/sndres.h"
#include "SND/sndevent.h"
#include "SND/sndhard.h"
#include "SND/sndmem.h"
#include "SND/sndfile.h"
#include "SND/Specif/WideBnk.h"

/* the layout the files were written at: 4-byte pointers and longs */
#define SND_M_bWideRetailLayout()   (sizeof(void *) == 4 && sizeof(long) == 4)

/* sizes and places at the retail layout */
#define C_ulRetailHeadSize          44
#define C_ulRetailEventSize         32
#define C_ulRetailEventParams       8
#define C_ulRetailResourceSize      92
#define C_ulRetailResourceUnion     24

/* a member: its retail offset, its native one, its count and its kind */
typedef struct tdstBankMember_
{
    unsigned short uwRetail;
    unsigned short uwNative;
    unsigned short uwCount;     /* bytes (C_ucBankBytes) or elements */
    unsigned char ucKind;
} tdstBankMember;

#define C_ucBankBytes       0   /* bytes as read (ints, enums, booleans, names) */
#define C_ucBankULong       1   /* unsigned longs, 4 bytes each in the file */
#define C_ucBankLong        2   /* longs */
#define C_ucBankReference   3   /* an identifier or an offset in a pointer's place (tduRefRes,
                                   SND_tduRefEvt, the arrays' first element) */

#define M_stBankMember(_Type, _Member, _uwRetail, _ucKind, _uwCount) \
{ (_uwRetail), (unsigned short)offsetof(_Type, _Member), (_uwCount), (_ucKind) }

/* an array the resources point to: its elements' retail size and members */
typedef struct tdstBankArray_
{
    unsigned long ulRetailSize;
    unsigned long ulNativeSize;
    const tdstBankMember *a_stMember;
    unsigned long ulNbMembers;
} tdstBankArray;

#define M_ulBankNbMembers(_a_stTable)   (sizeof(_a_stTable) / sizeof((_a_stTable)[0]))

/* ---- events ---- */
static const tdstBankMember gs_a_stEventMember[] =
{
    M_stBankMember(SND_tdstBlockEvent, Id, 0, C_ucBankULong, 1),
    M_stBankMember(SND_tdstBlockEvent, eType, 4, C_ucBankBytes, 4),
    M_stBankMember(SND_tdstBlockEvent, bStopable, 24, C_ucBankBytes, 4),
    M_stBankMember(SND_tdstBlockEvent, bDynamic, 28, C_ucBankBytes, 4),
};
static const tdstBankMember gs_a_stEvtPlayMember[] =
{
    M_stBankMember(tdstEvtPlay, uResource, 0, C_ucBankReference, 1),
    M_stBankMember(tdstEvtPlay, stDeTune.rDelta, 4, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stEvtStopMember[] =
{
    M_stBankMember(tdstEvtStop, uEvt, 0, C_ucBankReference, 1),
};
static const tdstBankMember gs_a_stEvtStopNGoMember[] =
{
    M_stBankMember(tdstEvtStopNGoFade, uEvtStop, 0, C_ucBankReference, 1),
    M_stBankMember(tdstEvtStopNGoFade, uEvtGo, 4, C_ucBankReference, 1),
    M_stBankMember(tdstEvtStopNGoFade, iTime, 8, C_ucBankBytes, 4),
};
static const tdstBankMember gs_a_stEvtExtraParamMember[] =
{
    M_stBankMember(tdstEvtExtraParam, uResource, 0, C_ucBankReference, 1),
    M_stBankMember(tdstEvtExtraParam, CoefA, 4, C_ucBankLong, 1),
    M_stBankMember(tdstEvtExtraParam, CoefB, 8, C_ucBankLong, 1),
    M_stBankMember(tdstEvtExtraParam, stDeTune.rDelta, 12, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stEvtExtraAllMember[] =
{
    M_stBankMember(tdstEvtExtraAll, uResource, 0, C_ucBankReference, 1),
    M_stBankMember(tdstEvtExtraAll, rtCoefPitch, 4, C_ucBankLong, 1),
    M_stBankMember(tdstEvtExtraAll, rtCoefVol, 8, C_ucBankLong, 1),
    M_stBankMember(tdstEvtExtraAll, rtCoefPan, 12, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stEvtEffectMember[] =
{
    M_stBankMember(tdstEvtEffect, iIdEffect, 0, C_ucBankBytes, 4),
};
static const tdstBankMember gs_a_stEvtChangeVolumeMember[] =
{
    M_stBankMember(tdstEvtchangeVolume, bConcernWithObjectType, 0, C_ucBankBytes, 4),
    M_stBankMember(tdstEvtchangeVolume, lNewVolume, 4, C_ucBankLong, 1),
};

/* ---- resources (disk form) ---- */
static const tdstBankMember gs_a_stResourceMember[] =
{
    M_stBankMember(tdstBlockResourceDisk, Id, 0, C_ucBankULong, 1),
    M_stBankMember(tdstBlockResourceDisk, eType, 4, C_ucBankBytes, 4),
    M_stBankMember(tdstBlockResourceDisk, eStorage, 8, C_ucBankBytes, 4),
    M_stBankMember(tdstBlockResourceDisk, ulDataSize, 12, C_ucBankULong, 1),
    M_stBankMember(tdstBlockResourceDisk, ulDataOffset, 16, C_ucBankULong, 1),
    M_stBankMember(tdstBlockResourceDisk, ucVolume, 20, C_ucBankBytes, 1),
};
static const tdstBankMember gs_a_stSampleMember[] =
{
    M_stBankMember(tdstTypeSampleDisk, bPitchable, 0, C_ucBankBytes, 28),
    M_stBankMember(tdstTypeSampleDisk, ulStartLoop, 28, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSampleDisk, pc_ulLoopLength, 32, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSampleDisk, ulFreq, 36, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSampleDisk, uwResolution, 40, C_ucBankBytes, 4),
    M_stBankMember(tdstTypeSampleDisk, eZip, 44, C_ucBankBytes, 4),
    M_stBankMember(tdstTypeSampleDisk, szFileName, 48, C_ucBankBytes, 13),
};
static const tdstBankMember gs_a_stSequenceMember[] =
{
    M_stBankMember(tdstTypeSequenceDisk, bLoop, 0, C_ucBankBytes, 4),
    M_stBankMember(tdstTypeSequenceDisk, ulStartLoop, 4, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSequenceDisk, ulEndLoop, 8, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSequenceDisk, ulNbLoops, 12, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSequenceDisk, ulNbElements, 16, C_ucBankULong, 1),
};
static const tdstBankMember gs_a_stSwitchMember[] =
{
    M_stBankMember(tdstTypeSwitchDisk, hFirstElementOpt, 0, C_ucBankReference, 1),
    M_stBankMember(tdstTypeSwitchDisk, lNumberOfElementsOpt, 4, C_ucBankLong, 1),
    M_stBankMember(tdstTypeSwitchDisk, ulNbElements, 8, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSwitchDisk, lTypeSwitch, 12, C_ucBankLong, 1),
    M_stBankMember(tdstTypeSwitchDisk, hDefault, 16, C_ucBankLong, 1),
    M_stBankMember(tdstTypeSwitchDisk, bDynamic, 20, C_ucBankBytes, 4),
    M_stBankMember(tdstTypeSwitchDisk, bMaintainIfSwitched, 24, C_ucBankBytes, 4),
};
static const tdstBankMember gs_a_stSwitchOldMember[] =
{
    M_stBankMember(tdstTypeSwitchOld, hFirstElementOpt, 0, C_ucBankReference, 1),
    M_stBankMember(tdstTypeSwitchOld, lNumberOfElementsOpt, 4, C_ucBankLong, 1),
    M_stBankMember(tdstTypeSwitchOld, ulNbElements, 8, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSwitchOld, lTypeSwitch, 12, C_ucBankLong, 1),
    M_stBankMember(tdstTypeSwitchOld, hDefault, 16, C_ucBankLong, 1),
    M_stBankMember(tdstTypeSwitchOld, bDynamic, 20, C_ucBankBytes, 4),
};
static const tdstBankMember gs_a_stSplitMember[] =
{
    M_stBankMember(tdstTypeSplitDisk, ulNbRanges, 0, C_ucBankULong, 1),
    M_stBankMember(tdstTypeSplitDisk, bStayActive, 4, C_ucBankBytes, 4),
};
static const tdstBankMember gs_a_stThemeMember[] =
{
    M_stBankMember(tdstTypeThemeDisk, ulStartLoop, 0, C_ucBankULong, 1),
    M_stBankMember(tdstTypeThemeDisk, ulEndLoop, 4, C_ucBankULong, 1),
    M_stBankMember(tdstTypeThemeDisk, ulNbLoops, 8, C_ucBankULong, 1),
    M_stBankMember(tdstTypeThemeDisk, ulNbParts, 12, C_ucBankULong, 1),
    M_stBankMember(tdstTypeThemeDisk, lOffsetPartOutro, 16, C_ucBankLong, 1),
    M_stBankMember(tdstTypeThemeDisk, rFadeDuration, 20, C_ucBankLong, 1),
    M_stBankMember(tdstTypeThemeDisk, hFirstElementOpt, 24, C_ucBankReference, 1),
    M_stBankMember(tdstTypeThemeDisk, lNumberOfElementsOpt, 28, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stRandomMember[] =
{
    M_stBankMember(tdstTypeRandomDisk, ulNbElements, 0, C_ucBankULong, 1),
    M_stBankMember(tdstTypeRandomDisk, rProbNothing, 4, C_ucBankLong, 1),
    M_stBankMember(tdstTypeRandomDisk, bNothingCanBeChosenTwice, 8, C_ucBankBytes, 4),
    M_stBankMember(tdstTypeRandomDisk, lLastResChoosen, 12, C_ucBankLong, 1),
    M_stBankMember(tdstTypeRandomDisk, hFirstElementOpt, 16, C_ucBankReference, 1),
    M_stBankMember(tdstTypeRandomDisk, lNumberOfElementsOpt, 20, C_ucBankLong, 1),
};

/* ---- the arrays' elements ---- */
static const tdstBankMember gs_a_stInfoTrackMember[] =
{
    M_stBankMember(tdstInfoTrackMem, ulFadeIn, 0, C_ucBankULong, 1),
    M_stBankMember(tdstInfoTrackMem, ulFadeOut, 4, C_ucBankULong, 1),
    M_stBankMember(tdstInfoTrackMem, ulCrossFade, 8, C_ucBankULong, 1),
    M_stBankMember(tdstInfoTrackMem, uRes, 12, C_ucBankReference, 1),
};
static const tdstBankMember gs_a_stSwitchElementMember[] =
{
    M_stBankMember(tdstSwitchElement, uRes, 0, C_ucBankReference, 1),
    M_stBankMember(tdstSwitchElement, hIndice, 4, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stRangeSplitMember[] =
{
    M_stBankMember(tdstRangeSplitMem, uRes, 0, C_ucBankReference, 1),
    M_stBankMember(tdstRangeSplitMem, rPitchA, 4, C_ucBankLong, 1),
    M_stBankMember(tdstRangeSplitMem, rPitchB, 8, C_ucBankLong, 1),
    M_stBankMember(tdstRangeSplitMem, rPitchC, 12, C_ucBankLong, 1),
    M_stBankMember(tdstRangeSplitMem, rPitchD, 16, C_ucBankLong, 1),
    M_stBankMember(tdstRangeSplitMem, rCoefPitch, 20, C_ucBankLong, 1),
    M_stBankMember(tdstRangeSplitMem, ucVolume, 24, C_ucBankBytes, 1),
    M_stBankMember(tdstRangeSplitMem, rCoefMagAB, 28, C_ucBankLong, 1),
    M_stBankMember(tdstRangeSplitMem, rCoefMagCD, 32, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stThemePartMember[] =
{
    M_stBankMember(tdstThemePart, uRes, 0, C_ucBankReference, 1),
    M_stBankMember(tdstThemePart, bLoopStart, 4, C_ucBankBytes, 4),
    M_stBankMember(tdstThemePart, bLoopEnd, 8, C_ucBankBytes, 4),
    M_stBankMember(tdstThemePart, lNbLoops, 12, C_ucBankLong, 1),
    M_stBankMember(tdstThemePart, eTransition, 16, C_ucBankBytes, 4),
    M_stBankMember(tdstThemePart, rFadeDuration, 20, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stThemePartOutroMember[] =
{
    M_stBankMember(tdstThemePartOutro, uRes, 0, C_ucBankReference, 1),
    M_stBankMember(tdstThemePartOutro, eTransition, 4, C_ucBankBytes, 4),
    M_stBankMember(tdstThemePartOutro, rFadeDuration, 8, C_ucBankLong, 1),
};
static const tdstBankMember gs_a_stRandomElementMember[] =
{
    M_stBankMember(tdstRandomElement, uRes, 0, C_ucBankReference, 1),
    M_stBankMember(tdstRandomElement, rProb, 4, C_ucBankLong, 1),
    M_stBankMember(tdstRandomElement, bCanBeChosenTwice, 8, C_ucBankBytes, 4),
};

static const tdstBankArray gs_stInfoTrackArray =
{ 16, sizeof(tdstInfoTrackMem), gs_a_stInfoTrackMember, M_ulBankNbMembers(gs_a_stInfoTrackMember) };
static const tdstBankArray gs_stSwitchElementArray =
{ 8, sizeof(tdstSwitchElement), gs_a_stSwitchElementMember, M_ulBankNbMembers(gs_a_stSwitchElementMember) };
static const tdstBankArray gs_stRangeSplitArray =
{ 36, sizeof(tdstRangeSplitMem), gs_a_stRangeSplitMember, M_ulBankNbMembers(gs_a_stRangeSplitMember) };
static const tdstBankArray gs_stThemePartArray =
{ 24, sizeof(tdstThemePart), gs_a_stThemePartMember, M_ulBankNbMembers(gs_a_stThemePartMember) };
static const tdstBankArray gs_stThemePartOutroArray =
{ 12, sizeof(tdstThemePartOutro), gs_a_stThemePartOutroMember, M_ulBankNbMembers(gs_a_stThemePartOutroMember) };
static const tdstBankArray gs_stRandomElementArray =
{ 12, sizeof(tdstRandomElement), gs_a_stRandomElementMember, M_ulBankNbMembers(gs_a_stRandomElementMember) };

/* the report's counts, per bank */
static char gs_szBankName[16];
static unsigned long gs_ulLayout;
static unsigned long gs_ulUnknown;
static unsigned long gs_ulArrays;

/* a little-endian dword of the image */
static unsigned long fn_ulGet32(const unsigned char *_p_ucData)
{
    return (unsigned long)_p_ucData[0] | ((unsigned long)_p_ucData[1] << 8) | ((unsigned long)_p_ucData[2] << 16)
           | ((unsigned long)_p_ucData[3] << 24);
}

/* the members of one structure: from its place in the image to its native place */
static void fn_vFillMembers(const unsigned char *_p_ucRetail, unsigned char *_p_ucNative, unsigned long _ulRetailBase,
                            unsigned long _ulNativeBase, const tdstBankMember *_a_stMember, unsigned long _ulNbMembers)
{
    const tdstBankMember *p_stMember;
    const unsigned char *p_ucFrom;
    unsigned char *p_ucTo;
    unsigned long ulMember;
    unsigned long ulULong;
    long lLong;

    for (ulMember = 0; ulMember < _ulNbMembers; ulMember++)
    {
        p_stMember = &_a_stMember[ulMember];
        /* at the retail layout the table's offsets are the compiler's */
        if (SND_M_bWideRetailLayout() && _ulRetailBase + p_stMember->uwRetail != _ulNativeBase + p_stMember->uwNative)
            gs_ulLayout++;
        p_ucFrom = _p_ucRetail + _ulRetailBase + p_stMember->uwRetail;
        p_ucTo = _p_ucNative + _ulNativeBase + p_stMember->uwNative;
        switch (p_stMember->ucKind)
        {
        case C_ucBankBytes:
            memcpy(p_ucTo, p_ucFrom, p_stMember->uwCount);
            break;
        case C_ucBankULong:
            ulULong = fn_ulGet32(p_ucFrom);
            memcpy(p_ucTo, &ulULong, sizeof(unsigned long));
            break;
        case C_ucBankLong:
            lLong = (long)(int)fn_ulGet32(p_ucFrom);
            memcpy(p_ucTo, &lLong, sizeof(long));
            break;
        default:
            /* the identifier (or offset) in the union's identifier, the rest of the pointer's
               place 0: the engine reads it back through the identifier */
            memset(p_ucTo, 0, sizeof(void *));
            ulULong = fn_ulGet32(p_ucFrom);
            memcpy(p_ucTo, &ulULong, sizeof(unsigned long));
            break;
        }
    }
}

/* the events' parameters by type */
static void fn_vEventParams(unsigned long _ulType, const tdstBankMember **_p_a_stMember, unsigned long *_p_ulNbMembers)
{
    switch (_ulType)
    {
    case EVT_SON_PLAY:
        *_p_a_stMember = gs_a_stEvtPlayMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtPlayMember);
        break;
    case EVT_SON_STOP:
        *_p_a_stMember = gs_a_stEvtStopMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtStopMember);
        break;
    case EVT_SON_STOP_N_GO:
    case EVT_SON_STOP_N_GO_CROSSFADE:
        *_p_a_stMember = gs_a_stEvtStopNGoMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtStopNGoMember);
        break;
    case EVT_SON_PITCH:
    case EVT_SON_VOLUME:
    case EVT_SON_PAN:
        *_p_a_stMember = gs_a_stEvtExtraParamMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtExtraParamMember);
        break;
    case EVT_SON_EXTRA:
        *_p_a_stMember = gs_a_stEvtExtraAllMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtExtraAllMember);
        break;
    case EVT_SON_EFFET:
        *_p_a_stMember = gs_a_stEvtEffectMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtEffectMember);
        break;
    case EVT_SON_CHANGE_VOLUME:
        *_p_a_stMember = gs_a_stEvtChangeVolumeMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stEvtChangeVolumeMember);
        break;
    default:
        /* EVT_SON_STOP_ALL: no parameters */
        *_p_a_stMember = NULL;
        *_p_ulNbMembers = 0;
        break;
    }
}

/* a resource's union members by type, its array and that array's element count; FALSE for a
   type without a disk form */
static SndBool fn_bResourceType(const unsigned char *_p_ucUnion, unsigned long _ulType, const tdstBankMember **_p_a_stMember,
                                unsigned long *_p_ulNbMembers, const tdstBankArray **_p_p_stArray, unsigned long *_p_ulNbElements)
{
    *_p_p_stArray = NULL;
    *_p_ulNbElements = 0;
    switch (_ulType)
    {
    case TYPE_SAMPLE:
        *_p_a_stMember = gs_a_stSampleMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stSampleMember);
        return TRUE;
    case TYPE_SEQUENCE:
        *_p_a_stMember = gs_a_stSequenceMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stSequenceMember);
        *_p_p_stArray = &gs_stInfoTrackArray;
        *_p_ulNbElements = fn_ulGet32(_p_ucUnion + 16);
        return TRUE;
    case TYPE_SWITCH:
        *_p_a_stMember = gs_a_stSwitchMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stSwitchMember);
        *_p_p_stArray = &gs_stSwitchElementArray;
        *_p_ulNbElements = fn_ulGet32(_p_ucUnion + 8);
        return TRUE;
    case TYPE_SWITCH_OLD:
        *_p_a_stMember = gs_a_stSwitchOldMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stSwitchOldMember);
        *_p_p_stArray = &gs_stSwitchElementArray;
        *_p_ulNbElements = fn_ulGet32(_p_ucUnion + 8);
        return TRUE;
    case TYPE_SPLIT:
        *_p_a_stMember = gs_a_stSplitMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stSplitMember);
        *_p_p_stArray = &gs_stRangeSplitArray;
        *_p_ulNbElements = fn_ulGet32(_p_ucUnion);
        return TRUE;
    case TYPE_THEME:
        *_p_a_stMember = gs_a_stThemeMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stThemeMember);
        *_p_p_stArray = &gs_stThemePartArray;
        *_p_ulNbElements = fn_ulGet32(_p_ucUnion + 12);
        return TRUE;
    case TYPE_RANDOM:
        *_p_a_stMember = gs_a_stRandomMember;
        *_p_ulNbMembers = M_ulBankNbMembers(gs_a_stRandomMember);
        *_p_p_stArray = &gs_stRandomElementArray;
        *_p_ulNbElements = fn_ulGet32(_p_ucUnion);
        return TRUE;
    default:
        *_p_a_stMember = NULL;
        *_p_ulNbMembers = 0;
        return FALSE;
    }
}

/* a theme's outro (lOffsetPartOutro from its parts, -1: none): the files place it right
   behind the parts */
static long fn_lThemeOutro(const unsigned char *_p_ucUnion)
{
    return (long)(int)fn_ulGet32(_p_ucUnion + 16);
}

/* the native size of a resource's array (and outro); 0xFFFFFFFF: not at a place the reader
   knows */
static unsigned long fn_ulNativeArraySize(const unsigned char *_p_ucResource, unsigned long _ulPrimarySize)
{
    const tdstBankMember *a_stMember;
    const tdstBankArray *p_stArray;
    unsigned long ulNbMembers;
    unsigned long ulNbElements;
    unsigned long ulRetailSize;
    unsigned long ulOffset;
    unsigned long ulType;
    unsigned long ulNative;
    long lOutro;

    ulType = fn_ulGet32(_p_ucResource + 4);
    if (!fn_bResourceType(_p_ucResource + C_ulRetailResourceUnion, ulType, &a_stMember, &ulNbMembers, &p_stArray,
                          &ulNbElements) || p_stArray == NULL)
        return 0;
    ulOffset = fn_ulGet32(_p_ucResource + 16);
    ulRetailSize = ulNbElements * p_stArray->ulRetailSize;
    ulNative = ulNbElements * p_stArray->ulNativeSize;
    if (ulType == TYPE_THEME && (lOutro = fn_lThemeOutro(_p_ucResource + C_ulRetailResourceUnion)) != -1)
    {
        if ((unsigned long)lOutro != ulRetailSize)
            return 0xFFFFFFFFUL;
        ulRetailSize += gs_stThemePartOutroArray.ulRetailSize;
        ulNative += gs_stThemePartOutroArray.ulNativeSize;
    }
    if (ulOffset > _ulPrimarySize || ulRetailSize > _ulPrimarySize - ulOffset)
        return 0xFFFFFFFFUL;
    return ulNative;
}

unsigned char *SND_fn_p_ucWideBankRead(tdhSndFile _hFile, tdstSndBankHead *_p_stHead, char *_szFileName)
{
    unsigned char a_ucHead[C_ulRetailHeadSize];
    unsigned char *p_ucRetail;
    unsigned long ulEvents;
    unsigned long ulNbEvents;
    unsigned long ulResources;
    unsigned long ulNbResources;
    unsigned long ulPrimary;
    unsigned long ulRetailEnd;
    unsigned long ulNative;
    unsigned long ulArray;
    unsigned long ulResource;
    unsigned long ulShift;

    strncpy(gs_szBankName, _szFileName != NULL ? _szFileName : "?", sizeof(gs_szBankName) - 1);
    if (SND_fn_dwReadFileSnd(_hFile, C_ulRetailHeadSize, a_ucHead) != C_ulRetailHeadSize)
        return NULL;
    ulEvents = fn_ulGet32(a_ucHead + 4);
    ulNbEvents = fn_ulGet32(a_ucHead + 8);
    ulResources = fn_ulGet32(a_ucHead + 12);
    ulNbResources = fn_ulGet32(a_ucHead + 16);
    ulRetailEnd = fn_ulGet32(a_ucHead + 20);   /* ulOffsetMPEG: the end of the primary part */
    /* the files' order: head, events, resources, arrays */
    if (ulEvents != C_ulRetailHeadSize || ulResources != ulEvents + ulNbEvents * C_ulRetailEventSize
        || ulResources + ulNbResources * C_ulRetailResourceSize > ulRetailEnd)
        return NULL;
    p_ucRetail = (unsigned char *)SND_fn_pvMallocSnd(ulRetailEnd);
    if (p_ucRetail == NULL)
        return NULL;
    memcpy(p_ucRetail, a_ucHead, C_ulRetailHeadSize);
    if (SND_fn_dwReadFileSnd(_hFile, ulRetailEnd - C_ulRetailHeadSize, p_ucRetail + C_ulRetailHeadSize)
        != ulRetailEnd - C_ulRetailHeadSize)
    {
        SND_fn_vFreeSnd(p_ucRetail);
        return NULL;
    }

    /* the native primary part's size */
    ulPrimary = ulRetailEnd - (ulResources + ulNbResources * C_ulRetailResourceSize);
    ulNative = sizeof(tdstSndBankHead) + ulNbEvents * sizeof(SND_tdstBlockEvent) + ulNbResources * sizeof(tduBlockResource);
    for (ulResource = 0; ulResource < ulNbResources; ulResource++)
    {
        ulArray = fn_ulNativeArraySize(p_ucRetail + ulResources + ulResource * C_ulRetailResourceSize, ulPrimary);
        if (ulArray == 0xFFFFFFFFUL)
        {
            SND_fn_vFreeSnd(p_ucRetail);
            return NULL;
        }
        ulNative += ulArray;
    }

    /* the head: anchors as the file's offsets (sndldbin.c reads the version from the event
       anchor), the data offsets those of the native image */
    memset(_p_stHead, 0, sizeof(tdstSndBankHead));
    _p_stHead->stHeader.lVersion = (long)(int)fn_ulGet32(a_ucHead);
    _p_stHead->stEventList.hFirstElementOpt = (SND_tdstBlockEvent *)(size_t)ulEvents;
    _p_stHead->stEventList.lNumberOfElementsOpt = (long)ulNbEvents;
    _p_stHead->stResList.hFirstElementOpt = (tduBlockResource *)(size_t)ulResources;
    _p_stHead->stResList.lNumberOfElementsOpt = (long)ulNbResources;
    ulShift = ulNative - ulRetailEnd;
    _p_stHead->ulOffsetMPEG = fn_ulGet32(a_ucHead + 20) + ulShift;
    _p_stHead->ulOffsetMidi = fn_ulGet32(a_ucHead + 24) + ulShift;
    _p_stHead->ulOffsetSample = fn_ulGet32(a_ucHead + 28) + ulShift;
    _p_stHead->ulOffsetADPCM = fn_ulGet32(a_ucHead + 32) + ulShift;
    _p_stHead->ulOffsetStreaming = fn_ulGet32(a_ucHead + 36) + ulShift;
    _p_stHead->ulTotalSize = fn_ulGet32(a_ucHead + 40) + ulShift;
    return p_ucRetail;
}

SndBool SND_fn_bWideBankConvert(unsigned char *_p_ucRetail, tdstSndBankHead *_p_stData)
{
    unsigned char *p_ucNative;
    const unsigned char *p_ucResource;
    const tdstBankMember *a_stMember;
    const tdstBankArray *p_stArray;
    unsigned long ulNbMembers;
    unsigned long ulNbElements;
    unsigned long ulNbEvents;
    unsigned long ulNbResources;
    unsigned long ulRetailEvents;
    unsigned long ulRetailResources;
    unsigned long ulRetailArrays;
    unsigned long ulNativeEvents;
    unsigned long ulNativeResources;
    unsigned long ulNativeArrays;
    unsigned long ulNativeAt;
    unsigned long ulRetailOffset;
    unsigned long ulElement;
    unsigned long ulIndex;
    unsigned long ulType;
    unsigned long ulDiffer;
    unsigned long ulSize;
    long lOutro;
    char *szReport;
    FILE *p_stFile;

    gs_ulLayout = 0;
    gs_ulUnknown = 0;
    gs_ulArrays = 0;
    p_ucNative = (unsigned char *)_p_stData;
    ulNbEvents = (unsigned long)_p_stData->stEventList.lNumberOfElementsOpt;
    ulNbResources = (unsigned long)_p_stData->stResList.lNumberOfElementsOpt;
    ulRetailEvents = (unsigned long)(size_t)_p_stData->stEventList.hFirstElementOpt;
    ulRetailResources = (unsigned long)(size_t)_p_stData->stResList.hFirstElementOpt;
    ulRetailArrays = ulRetailResources + ulNbResources * C_ulRetailResourceSize;
    ulNativeEvents = sizeof(tdstSndBankHead);
    ulNativeResources = ulNativeEvents + ulNbEvents * sizeof(SND_tdstBlockEvent);
    ulNativeArrays = ulNativeResources + ulNbResources * sizeof(tduBlockResource);
    memset(p_ucNative + sizeof(tdstSndBankHead), 0, _p_stData->ulOffsetMPEG - sizeof(tdstSndBankHead));

    if (SND_M_bWideRetailLayout()
        && (offsetof(tdstSndBankHead, stEventList) != 4 || offsetof(tdstSndBankHead, ulOffsetMPEG) != 20
            || sizeof(tdstSndBankHead) != C_ulRetailHeadSize || sizeof(SND_tdstBlockEvent) != C_ulRetailEventSize
            || sizeof(tduBlockResource) != C_ulRetailResourceSize
            || offsetof(SND_tdstBlockEvent, uParams) != C_ulRetailEventParams
            || offsetof(tdstBlockResourceDisk, uRes) != C_ulRetailResourceUnion))
        gs_ulLayout++;

    /* the events */
    for (ulIndex = 0; ulIndex < ulNbEvents; ulIndex++)
    {
        ulRetailOffset = ulRetailEvents + ulIndex * C_ulRetailEventSize;
        ulNativeAt = ulNativeEvents + ulIndex * sizeof(SND_tdstBlockEvent);
        fn_vFillMembers(_p_ucRetail, p_ucNative, ulRetailOffset, ulNativeAt, gs_a_stEventMember,
                        M_ulBankNbMembers(gs_a_stEventMember));
        fn_vEventParams(fn_ulGet32(_p_ucRetail + ulRetailOffset + 4), &a_stMember, &ulNbMembers);
        fn_vFillMembers(_p_ucRetail, p_ucNative, ulRetailOffset + C_ulRetailEventParams,
                        ulNativeAt + offsetof(SND_tdstBlockEvent, uParams), a_stMember, ulNbMembers);
    }

    /* the resources, each array behind the previous one */
    ulNativeAt = 0;
    for (ulIndex = 0; ulIndex < ulNbResources; ulIndex++)
    {
        unsigned long ulResource;

        ulRetailOffset = ulRetailResources + ulIndex * C_ulRetailResourceSize;
        ulResource = ulNativeResources + ulIndex * sizeof(tduBlockResource);
        p_ucResource = _p_ucRetail + ulRetailOffset;
        fn_vFillMembers(_p_ucRetail, p_ucNative, ulRetailOffset, ulResource, gs_a_stResourceMember,
                        M_ulBankNbMembers(gs_a_stResourceMember));
        ulType = fn_ulGet32(p_ucResource + 4);
        if (!fn_bResourceType(p_ucResource + C_ulRetailResourceUnion, ulType, &a_stMember, &ulNbMembers, &p_stArray,
                              &ulNbElements))
        {
            gs_ulUnknown++;
            continue;
        }
        fn_vFillMembers(_p_ucRetail, p_ucNative, ulRetailOffset + C_ulRetailResourceUnion,
                        ulResource + offsetof(tdstBlockResourceDisk, uRes), a_stMember, ulNbMembers);
        if (p_stArray == NULL)
            continue;

        /* its array: offset and size those of the native image */
        if (SND_M_bWideRetailLayout() && p_stArray->ulRetailSize != p_stArray->ulNativeSize)
            gs_ulLayout++;
        gs_ulArrays++;
        ulSize = fn_ulNativeArraySize(p_ucResource, 0xFFFFFFFFUL);   /* places checked by the read */
        ((tdstBlockResourceDisk *)(p_ucNative + ulResource))->ulDataOffset = ulNativeAt;
        ((tdstBlockResourceDisk *)(p_ucNative + ulResource))->ulDataSize = ulSize;
        ulRetailOffset = ulRetailArrays + fn_ulGet32(p_ucResource + 16);
        for (ulElement = 0; ulElement < ulNbElements; ulElement++)
            fn_vFillMembers(_p_ucRetail, p_ucNative, ulRetailOffset + ulElement * p_stArray->ulRetailSize,
                            ulNativeArrays + ulNativeAt + ulElement * p_stArray->ulNativeSize, p_stArray->a_stMember,
                            p_stArray->ulNbMembers);
        if (ulType == TYPE_THEME && (lOutro = fn_lThemeOutro(p_ucResource + C_ulRetailResourceUnion)) != -1)
        {
            fn_vFillMembers(_p_ucRetail, p_ucNative, ulRetailOffset + (unsigned long)lOutro,
                            ulNativeArrays + ulNativeAt + ulNbElements * p_stArray->ulNativeSize,
                            gs_stThemePartOutroArray.a_stMember, gs_stThemePartOutroArray.ulNbMembers);
            ((tdstBlockResourceDisk *)(p_ucNative + ulResource))->uRes.stTheme.lOffsetPartOutro =
                (long)(ulNbElements * p_stArray->ulNativeSize);
        }
        ulNativeAt += ulSize;
    }

    /* the retail layout: the image again (the head as the file's, anchors still offsets) */
    ulDiffer = 0;
    if (SND_M_bWideRetailLayout())
    {
        for (ulIndex = 0; ulIndex < _p_stData->ulOffsetMPEG; ulIndex++)
            if (p_ucNative[ulIndex] != _p_ucRetail[ulIndex])
                ulDiffer++;
    }

    /* the anchors as addresses (sndldbin.c: the relocated load adds the image's address) */
    _p_stData->stEventList.hFirstElementOpt = (SND_tdstBlockEvent *)(p_ucNative + ulNativeEvents);
    _p_stData->stResList.hFirstElementOpt = (tduBlockResource *)(p_ucNative + ulNativeResources);
    SND_fn_vFreeSnd(_p_ucRetail);

    szReport = getenv("R2_WIDE_REPORT");
    if (szReport != NULL && (p_stFile = fopen(szReport, "a")) != NULL)
    {
        fprintf(p_stFile, "bank %s events %lu resources %lu arrays %lu unknown %lu layout %lu differ %lu\n", gs_szBankName,
                ulNbEvents, ulNbResources, gs_ulArrays, gs_ulUnknown, gs_ulLayout, ulDiffer);
        fclose(p_stFile);
    }
    return TRUE;
}

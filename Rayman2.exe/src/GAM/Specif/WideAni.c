/*
 =======================================================================================
  Name        : WideAni.c
  Description : level data for targets with wide pointers: the animations and their events,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit
                data"; the original engine's console loader: GAM/Specif/LoadAni.c,
                fn_p_stLoadAnim)

  The animation's data lies in the engine's animation stacks (GAM/A3d.h), read raw: their
  elements hold indices, no pointer, so the engine's stacks serve every target as read. The
  event stack is the exception: an event points at an objects table's event, so it is built
  here at the native layout. The stacks lie in the fix's image (the fix's .gpt names their
  addresses); the fix's part of each comes with that image, the level's part (from the
  stack's reset position) from the level's .gpt.
 =======================================================================================
 */

#include <stdlib.h>
#include <string.h>

#include "GAM/PlayAnim/Interpol/a3x_mem.h"
#include "GAM/STRUCTUR/Anim_s.h"
#include "GAM/STRUCTUR/State.h"
#include "GAM/Specif/WideLoad.h"

/* tdstAnim3d, retail layout (0x1C bytes) */
#define C_ulAnimNumberOfFrames          0x00
#define C_ulAnimFrameRate               0x02
#define C_ulAnimMaxNumberOfElements     0x03
#define C_ulAnimAnimEvent               0x04
#define C_ulAnimOffsetMatrix            0x08
#define C_ulAnimMorphDataArray          0x14
#define C_ulAnimNumOfA3dGENERAL         0x18
#define C_ulAnimNumberOfEvents          0x1A
#define C_ulAnimUnused                  0x1B

/* tdstEvent, retail layout (0x0C bytes, the stride of the event stack) */
#define C_ulEventEventInTBL             0x00
#define C_ulEventEventNumberInTBL       0x04
#define C_ulEventFrameNumber            0x06
#define C_ulEventChannelNumber          0x08
#define C_ulSizeofEvent                 0x0C

/* tdstMorphData (0x08 bytes, no pointer) */
#define C_ulSizeofMorphData             0x08

/* the stacks' source addresses and sizes (the fix's .gpt) */
static SNA_tdxWideAddress gs_xAnimEvents;
static unsigned long gs_ulMaxEvents;
static SNA_tdxWideAddress gs_xMorphData;
static unsigned long gs_ulMaxMorphData;

/* the native event stack: the fix's part, then the level's */
static tdstEvent *gs_d_stAnimEvent;
/* the level's part as its .gpt holds it: three dwords per event, a pointer as its source
   address */
static unsigned long *gs_d_ulLevelEvents;
static unsigned long gs_ulLevelReset;
static unsigned long gs_ulLevelCount;

static unsigned long gs_ulEventsWritten;
static unsigned long gs_ulOutside;

unsigned char GAM_fn_bWideInitAnimStacks(SNA_tdxWideAddress _xAnimEvents, unsigned long _ulMaxEvents,
                                         SNA_tdxWideAddress _xMorphData, unsigned long _ulMaxMorphData)
{
    free(gs_d_stAnimEvent);
    gs_d_stAnimEvent = NULL;
    gs_xAnimEvents = _xAnimEvents;
    gs_ulMaxEvents = _ulMaxEvents;
    gs_xMorphData = _xMorphData;
    gs_ulMaxMorphData = _ulMaxMorphData;
    if (_ulMaxEvents == 0)
        return 1;
    gs_d_stAnimEvent = (tdstEvent *)calloc(_ulMaxEvents, sizeof(tdstEvent));
    return (unsigned char)(gs_d_stAnimEvent != NULL);
}

/*----------------------------------------------------------------------------------------*/
/* the engine's stacks without the relocated image (R2_WIDE_NATIVE=3, the 64-bit targets)   */
/*----------------------------------------------------------------------------------------*/

/* each stack's element in the images (the PC's), then where the engine holds the stack */
static const unsigned long gs_a_ulStackElement[eStackNbMax] =
{
    0x38, 0x0C, 0x08, 0x04, 0x06, 0x0A, 0x10, 0x02, 0x04, 0x24, C_ulSizeofEvent, C_ulSizeofMorphData
};

static void **const gs_a_p_vStack[eStackNbMax] =
{
    (void **)&p_stA3dGENERAL, (void **)&p_a3_xVectors, (void **)&p_a4_xQuaternions, (void **)&p_stHierarchies,
    (void **)&p_stNTTO, (void **)&p_stOnlyFrames, (void **)&p_stChannels, (void **)&p_stFrames, (void **)&p_stFramesKF,
    (void **)&p_stKeyFrames, (void **)&p_stEvents, (void **)&p_stMorphData
};

/* the elements that hold neither pointer nor long have the images' layout on every target:
   copied raw; the channel (an unsigned long) and the event (a pointer) do not */
#define M_vWideAssertStackElement(_Type, _ulSize) \
    typedef char GAM_ct_assert_stack_##_Type[(sizeof(_Type) == (_ulSize)) ? 1 : -1]
M_vWideAssertStackElement(tdstA3dGENERAL, 0x38);
M_vWideAssertStackElement(MTH3D_tdstVector, 0x0C);
M_vWideAssertStackElement(tdstCouple, 0x04);
M_vWideAssertStackElement(tdstNTTO, 0x06);
M_vWideAssertStackElement(tdstOnlyFrame, 0x0A);
M_vWideAssertStackElement(tdstFrame, 0x02);
M_vWideAssertStackElement(tdstFrameKF, 0x04);
M_vWideAssertStackElement(tdstKeyFrame, 0x24);
M_vWideAssertStackElement(tdstMorphData, 0x08);

/* tdstChannel, retail layout (0x10 bytes) */
#define C_ulChannelNumberOfKeys         0x00
#define C_ulChannelChannelNumber        0x02
#define C_ulChannelNumOfLocalPivotPos   0x04
#define C_ulChannelNumOfFirstFrame      0x06
#define C_ulChannelNumOfFirstFrameKF    0x08
#define C_ulChannelNumOfFirstKeyFrame   0x0C

static unsigned short fn_uwGet16(const unsigned char *p_ucData)
{
    return (unsigned short)(p_ucData[0] | (p_ucData[1] << 8));
}

static unsigned long fn_ulGet32(const unsigned char *p_ucData)
{
    return (unsigned long)p_ucData[0] | ((unsigned long)p_ucData[1] << 8)
         | ((unsigned long)p_ucData[2] << 16) | ((unsigned long)p_ucData[3] << 24);
}

/* elements of a stack (not the events) from the images' bytes into the engine's stack */
void GAM_fn_vWideCopyStackPart(long _lStack, unsigned long _ulFirst, const unsigned char *_p_ucSource, unsigned long _ulCount)
{
    tdstChannel *p_stChannel;
    unsigned long ulElement;

    if (_lStack < 0 || _lStack >= eStackNbMax || _lStack == eStackEvents || *gs_a_p_vStack[_lStack] == NULL || _p_ucSource == NULL)
        return;
    if (_lStack != eStackChannels)
    {
        memcpy((char *)*gs_a_p_vStack[_lStack] + _ulFirst * gs_a_ulStackElement[_lStack], _p_ucSource,
               _ulCount * gs_a_ulStackElement[_lStack]);
        return;
    }
    for (ulElement = 0; ulElement < _ulCount; ulElement++, _p_ucSource += gs_a_ulStackElement[eStackChannels])
    {
        p_stChannel = &p_stChannels[_ulFirst + ulElement];
        p_stChannel->uwNumberOfKeys = fn_uwGet16(_p_ucSource + C_ulChannelNumberOfKeys);
        p_stChannel->uwChannelNumber = fn_uwGet16(_p_ucSource + C_ulChannelChannelNumber);
        p_stChannel->uwNumOfLocalPivotPos = fn_uwGet16(_p_ucSource + C_ulChannelNumOfLocalPivotPos);
        p_stChannel->uwNumOfFirstFrame = fn_uwGet16(_p_ucSource + C_ulChannelNumOfFirstFrame);
        p_stChannel->ulNumOfFirstFrameKF = fn_ulGet32(_p_ucSource + C_ulChannelNumOfFirstFrameKF);
        p_stChannel->uwNumOfFirstKeyFrame = fn_uwGet16(_p_ucSource + C_ulChannelNumOfFirstKeyFrame);
    }
}

/* After the fix's roots, with tdstStacks as the fix's .gpt holds it: each stack allocated at its
   maximum (as GAM/PlayAnim/a3x_mem.c), the fix's part read from the fix's image at the address
   the .gpt names (_a_xStack, in eStack order); the events are the native event stack. */
unsigned char GAM_fn_bWideLoadAnimStacks(const SNA_tdxWideAddress *_a_xStack)
{
    unsigned char *d_ucBytes;
    unsigned long ulBytes;
    unsigned long ulByte;
    long lStack;

    for (lStack = 0; lStack < eStackNbMax; lStack++)
    {
        if (lStack == eStackEvents)
        {
            p_stEvents = gs_d_stAnimEvent;
            continue;
        }
        *gs_a_p_vStack[lStack] = NULL;
        if (tdstStacks[lStack].ulMaxPos == 0)
            continue;
        /* the native element is at least the images' (the channel is wider on LP64) */
        *gs_a_p_vStack[lStack] = calloc(tdstStacks[lStack].ulMaxPos,
                                        lStack == eStackChannels ? sizeof(tdstChannel) : gs_a_ulStackElement[lStack]);
        if (*gs_a_p_vStack[lStack] == NULL)
            return 0;
        ulBytes = tdstStacks[lStack].ulStackPos * gs_a_ulStackElement[lStack];
        if (ulBytes == 0 || _a_xStack[lStack] == 0)
            continue;
        d_ucBytes = (unsigned char *)malloc(ulBytes);
        if (d_ucBytes == NULL)
            return 0;
        for (ulByte = 0; ulByte < ulBytes; ulByte++)
            d_ucBytes[ulByte] = SNA_fn_ucWideReadByte(_a_xStack[lStack] + ulByte);
        GAM_fn_vWideCopyStackPart(lStack, 0, d_ucBytes, tdstStacks[lStack].ulStackPos);
        free(d_ucBytes);
    }
    return 1;
}

unsigned long *GAM_fn_d_ulWideLevelAnimEvents(unsigned long _ulReset, unsigned long _ulCount)
{
    free(gs_d_ulLevelEvents);
    gs_d_ulLevelEvents = NULL;
    gs_ulLevelReset = _ulReset;
    gs_ulLevelCount = 0;
    if (_ulCount == 0)
        return NULL;
    gs_d_ulLevelEvents = (unsigned long *)malloc(_ulCount * (C_ulSizeofEvent / 4) * sizeof(unsigned long));
    if (gs_d_ulLevelEvents != NULL)
        gs_ulLevelCount = _ulCount;
    return gs_d_ulLevelEvents;
}

/* an animation's events, from the first one's source address: written into the native stack
   at the same index (several animations may share them) */
static tdstEvent *fn_d_stLoadAnimEvents(SNA_tdxWideAddress _xFirst, unsigned long _ulCount)
{
    SNA_tdxWideAddress xEvent;
    unsigned long ulFirst;
    unsigned long ulEvent;
    unsigned long *p_ulDword;
    tdstEvent *p_stEvent;

    if (_xFirst == 0)
        return NULL;
    ulFirst = (_xFirst - gs_xAnimEvents) / C_ulSizeofEvent;
    if (gs_d_stAnimEvent == NULL || (_xFirst - gs_xAnimEvents) % C_ulSizeofEvent != 0
        || ulFirst + _ulCount > gs_ulMaxEvents)
    {
        gs_ulOutside++;
        return NULL;
    }
    for (ulEvent = ulFirst; ulEvent < ulFirst + _ulCount; ulEvent++)
    {
        p_stEvent = &gs_d_stAnimEvent[ulEvent];
        if (ulEvent < gs_ulLevelReset)
        {
            /* the fix's part: in the fix's image */
            xEvent = gs_xAnimEvents + ulEvent * C_ulSizeofEvent;
            p_stEvent->p_stfEventInTBL = fn_p_stLoadEventInTable(SNA_fn_xWideReadPointer(xEvent + C_ulEventEventInTBL));
            p_stEvent->usEventNumberInTBL = SNA_fn_uwWideReadWord(xEvent + C_ulEventEventNumberInTBL);
            p_stEvent->uwFrameNumber = SNA_fn_uwWideReadWord(xEvent + C_ulEventFrameNumber);
            p_stEvent->uwChannelNumber = SNA_fn_uwWideReadWord(xEvent + C_ulEventChannelNumber);
        }
        else if (ulEvent - gs_ulLevelReset < gs_ulLevelCount)
        {
            /* the level's part: from its .gpt */
            p_ulDword = gs_d_ulLevelEvents + (ulEvent - gs_ulLevelReset) * (C_ulSizeofEvent / 4);
            p_stEvent->p_stfEventInTBL = fn_p_stLoadEventInTable((SNA_tdxWideAddress)p_ulDword[C_ulEventEventInTBL / 4]);
            p_stEvent->usEventNumberInTBL = (unsigned short)(p_ulDword[C_ulEventEventNumberInTBL / 4] & 0xFFFF);
            p_stEvent->uwFrameNumber = (unsigned short)(p_ulDword[C_ulEventFrameNumber / 4] >> 16);
            p_stEvent->uwChannelNumber = (unsigned short)(p_ulDword[C_ulEventChannelNumber / 4] & 0xFFFF);
        }
        else
        {
            gs_ulOutside++;
            return NULL;
        }
        gs_ulEventsWritten++;
    }
    return &gs_d_stAnimEvent[ulFirst];
}

/* the morph data: the engine's stack, at the same index */
static void *fn_d_vMorphData(SNA_tdxWideAddress _xMorphData)
{
    unsigned long ulIndex;

    if (_xMorphData == 0)
        return NULL;
    ulIndex = (_xMorphData - gs_xMorphData) / C_ulSizeofMorphData;
    if ((_xMorphData - gs_xMorphData) % C_ulSizeofMorphData != 0 || ulIndex >= gs_ulMaxMorphData)
    {
        gs_ulOutside++;
        return NULL;
    }
    return (char *)p_stMorphData + ulIndex * C_ulSizeofMorphData;
}

tdstAnim3d *fn_p_stLoadAnim(SNA_tdxWideAddress _xAnim)
{
    tdstAnim3d *p_stAnim;

    if (_xAnim == 0)
        return NULL;
    p_stAnim = (tdstAnim3d *)SNA_fn_p_vWideFind(_xAnim, eWideKindAnim);
    if (p_stAnim != NULL)
        return p_stAnim;
    p_stAnim = (tdstAnim3d *)SNA_fn_p_vWideAlloc(_xAnim, sizeof(tdstAnim3d));
    if (p_stAnim == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xAnim, eWideKindAnim, p_stAnim);
    p_stAnim->uwNumberOfFrames = SNA_fn_uwWideReadWord(_xAnim + C_ulAnimNumberOfFrames);
    p_stAnim->ucFrameRate = SNA_fn_ucWideReadByte(_xAnim + C_ulAnimFrameRate);
    p_stAnim->ucMaxNumberOfElements = SNA_fn_ucWideReadByte(_xAnim + C_ulAnimMaxNumberOfElements);
    p_stAnim->stOffsetMatrix.xX = SNA_fn_fWideReadFloat(_xAnim + C_ulAnimOffsetMatrix);
    p_stAnim->stOffsetMatrix.xY = SNA_fn_fWideReadFloat(_xAnim + C_ulAnimOffsetMatrix + 4);
    p_stAnim->stOffsetMatrix.xZ = SNA_fn_fWideReadFloat(_xAnim + C_ulAnimOffsetMatrix + 8);
    p_stAnim->uwNumOfA3dGENERAL = SNA_fn_uwWideReadWord(_xAnim + C_ulAnimNumOfA3dGENERAL);
    p_stAnim->ucNumberOfEvents = SNA_fn_ucWideReadByte(_xAnim + C_ulAnimNumberOfEvents);
    p_stAnim->ucUnused = SNA_fn_ucWideReadByte(_xAnim + C_ulAnimUnused);
    p_stAnim->d_stAnimEvent = fn_d_stLoadAnimEvents(SNA_fn_xWideReadPointer(_xAnim + C_ulAnimAnimEvent),
                                                    p_stAnim->ucNumberOfEvents);
    p_stAnim->d_stMorphDataArray = fn_d_vMorphData(SNA_fn_xWideReadPointer(_xAnim + C_ulAnimMorphDataArray));
    return p_stAnim;
}

void GAM_fn_vWideAnimCounts(unsigned long *_p_ulEventsWritten, unsigned long *_p_ulOutside)
{
    *_p_ulEventsWritten = gs_ulEventsWritten;
    *_p_ulOutside = gs_ulOutside;
    gs_ulEventsWritten = 0;
    gs_ulOutside = 0;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckAnim(void *_p_vNative, void *_p_vEngine)
{
    tdstAnim3d *p_stN = (tdstAnim3d *)_p_vNative;
    tdstAnim3d *p_stE = (tdstAnim3d *)_p_vEngine;
    tdstEvent *p_stEventN;
    tdstEvent *p_stEventE;
    unsigned char ucEvent;

    GAM_M_vWideCheckValue(p_stN, p_stE, uwNumberOfFrames);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucFrameRate);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucMaxNumberOfElements);
    GAM_M_vWideCheckValue(p_stN, p_stE, stOffsetMatrix);
    /* the morph data: the engine's stack */
    GAM_M_vWideCheckValue(p_stN, p_stE, d_stMorphDataArray);
    GAM_M_vWideCheckValue(p_stN, p_stE, uwNumOfA3dGENERAL);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucNumberOfEvents);
    GAM_M_vWideCheckValue(p_stN, p_stE, ucUnused);
    /* the events: the same index in the native stack as in the engine's, then each event */
    GAM_fn_vWideCheckField((unsigned char)(p_stE->d_stAnimEvent == NULL ? p_stN->d_stAnimEvent == NULL
        : p_stN->d_stAnimEvent != NULL
          && p_stN->d_stAnimEvent - gs_d_stAnimEvent == p_stE->d_stAnimEvent - (tdstEvent *)p_stEvents),
        "d_stAnimEvent");
    if (p_stN->d_stAnimEvent == NULL || p_stE->d_stAnimEvent == NULL)
        return;
    for (ucEvent = 0; ucEvent < p_stE->ucNumberOfEvents; ucEvent++)
    {
        p_stEventN = &p_stN->d_stAnimEvent[ucEvent];
        p_stEventE = &p_stE->d_stAnimEvent[ucEvent];
        GAM_M_vWideCheckPointer(p_stEventN, p_stEventE, p_stfEventInTBL, eWideKindEventInTable);
        GAM_M_vWideCheckValue(p_stEventN, p_stEventE, usEventNumberInTBL);
        GAM_M_vWideCheckValue(p_stEventN, p_stEventE, uwFrameNumber);
        GAM_M_vWideCheckValue(p_stEventN, p_stEventE, uwChannelNumber);
    }
}

/*
 =======================================================================================
  Name        : DCWalk.c
  Description : Dreamcast levels: the walk over the fix and level structures that finds
                every pointer slot (RAYMAN2_DREAMCAST_LEVELS, docs/PLAN.md "Advanced
                settings and Dreamcast levels", Dreamcast loading, Walk)

  The images hold no pointer table, and treating every dword whose value falls in an image
  as a pointer is not safe (packed colours fall in that range). So every structure is read
  from the fix and level headers with its Dreamcast layout, and each of its pointer fields
  is a slot. The layouts are the original engine's structures with the Dreamcast deltas of
  the PLAN's difference table: single lists and arrays for the PC's double lists, 12-byte
  script nodes, 16-byte behaviours, 0x68-byte matrices, 16-byte object table elements, the
  visual set with one level of detail inline, an extra array in the triangle elements, and
  the light, material and sprite forms. Measured on the Menu and Morb_00 levels: every
  dword whose value is in an image is reached, and no pointer field holds a value outside
  the images (docs/PLAN.md, "Walk, third pass").
  The order of the visits is part of the result: a structure is visited once per kind, and
  an always slot's perso met first as a placeholder keeps its mind unvisited.
 =======================================================================================
 */

#include <stdlib.h>
#include <string.h>

#include "GAM/Specif/DCLoad.h"
#include "GAM/Specif/DCWalk.h"

/* script node types whose parameter is a pointer (the original engine's DefType.h order) */
#define C_ucNodeFamily          22
#define C_ucNodePerso           23
#define C_ucNodeState           24
#define C_ucNodeSuperObject     25
#define C_ucNodeBehaviour       28
#define C_ucNodeObjectTable     31
#define C_ucNodeGameMaterial    32
#define C_ucNodeModel           35
#define C_ucNodeGraph           38
#define C_ucNodeMacro           39
/* design variable types held as pointers: waypoint, perso, behaviour, action, game material,
   graph, super-object; the typed arrays (perso, waypoint, text) */
#define C_ulDsgGraph            17

#define C_lChainMax             5000    /* elements followed through a list's previous pointers */
#define C_lSuperObjectDepthMax  40

static GAM_tdstDCVisit *gs_d_stVisit;     /* open addressing while walking, sorted after */
static unsigned long gs_ulVisitSize;    /* a power of 2 */
static unsigned long gs_ulVisitCount;
static unsigned char gs_bNoMemory;
static GAM_tdstDCWalkResult gs_stResult;

static void fn_vSuperObject(unsigned long ulSo, long lDepth);
static void fn_vPerso(unsigned long ulPerso, unsigned char bPlaceholder);
static void fn_vFamily(unsigned long ulFamily);
static void fn_vState(unsigned long ulState);
static void fn_vObjectList(unsigned long ulList);
static void fn_vPhysical(unsigned long ulPhysical);
static void fn_vGeometric(unsigned long ulGeo);
static void fn_vCollideGeo(unsigned long ulGeo);
static void fn_vGameMaterial(unsigned long ulMaterial);
static void fn_vVisualMaterial(unsigned long ulMaterial);
static void fn_vMind(unsigned long ulMind);
static void fn_vAIModel(unsigned long ulModel);
static void fn_vBehaviour(unsigned long ulBehaviour);
static void fn_vScript(unsigned long ulScript);
static void fn_vGraph(unsigned long ulGraph);

/*----------------------------------------------------------------------------------------*/
/* the walk's primitives                                                                   */
/*----------------------------------------------------------------------------------------*/

static unsigned char fn_bInImage(unsigned long ulAddress)
{
    return (unsigned char)(fn_p_ucDCAddress(ulAddress) != NULL);
}

/* A pointer field: marked as a slot when its value is in an image, which it returns; else 0 */
static unsigned long fn_ulPointer(unsigned long ulSlot)
{
    unsigned long ulValue = fn_ulDCRead32(ulSlot);

    if (ulValue != 0 && fn_bInImage(ulValue))
    {
        if (fn_bDCIsSlot(ulSlot))
            return ulValue;
        if (fn_bDCMarkSlot(ulSlot))
            gs_stResult.ulSlots++;
        else
            gs_stResult.ulUnaligned++;
        return ulValue;
    }
    if (ulValue != 0 && ulValue != 0xFFFFFFFFUL)
        gs_stResult.ulAnomalies++;
    return 0;
}

static unsigned long fn_ulHash(unsigned long ulAddress, unsigned long ulKind)
{
    unsigned long ulHash = (ulAddress ^ (ulKind << 24) ^ (ulAddress >> 13)) * 2654435761UL;

    return (ulHash ^ (ulHash >> 16)) & (gs_ulVisitSize - 1);
}

static unsigned char fn_bGrowVisits(void)
{
    GAM_tdstDCVisit *d_stOld = gs_d_stVisit;
    unsigned long ulOldSize = gs_ulVisitSize;
    unsigned long ulIndex;
    unsigned long ulSlot;

    gs_ulVisitSize = ulOldSize ? 2 * ulOldSize : 0x4000;
    gs_d_stVisit = (GAM_tdstDCVisit *)calloc(gs_ulVisitSize, sizeof(GAM_tdstDCVisit));
    if (gs_d_stVisit == NULL)
    {
        gs_d_stVisit = d_stOld;
        gs_ulVisitSize = ulOldSize;
        gs_bNoMemory = 1;
        return 0;
    }
    for (ulIndex = 0; ulIndex < ulOldSize; ulIndex++)
    {
        if (d_stOld[ulIndex].ulKind == eVisitNone)
            continue;
        ulSlot = fn_ulHash(d_stOld[ulIndex].ulAddress, d_stOld[ulIndex].ulKind);
        while (gs_d_stVisit[ulSlot].ulKind != eVisitNone)
            ulSlot = (ulSlot + 1) & (gs_ulVisitSize - 1);
        gs_d_stVisit[ulSlot] = d_stOld[ulIndex];
    }
    free(d_stOld);
    return 1;
}

/* 1 the first time a structure of this kind is met at this address */
static unsigned char fn_bOnce(GAM_tdeDCVisit eKind, unsigned long ulAddress)
{
    unsigned long ulSlot;

    if (ulAddress == 0 || gs_bNoMemory)
        return 0;
    if (2 * (gs_ulVisitCount + 1) > gs_ulVisitSize && !fn_bGrowVisits())
        return 0;
    ulSlot = fn_ulHash(ulAddress, (unsigned long)eKind);
    while (gs_d_stVisit[ulSlot].ulKind != eVisitNone)
    {
        if (gs_d_stVisit[ulSlot].ulAddress == ulAddress && gs_d_stVisit[ulSlot].ulKind == (unsigned long)eKind)
            return 0;
        ulSlot = (ulSlot + 1) & (gs_ulVisitSize - 1);
    }
    gs_d_stVisit[ulSlot].ulAddress = ulAddress;
    gs_d_stVisit[ulSlot].ulKind = (unsigned long)eKind;
    gs_ulVisitCount++;
    return 1;
}

/* the element count of an array visited at this address (the conversions' input) */
static void fn_vCount(GAM_tdeDCVisit eKind, unsigned long ulAddress, unsigned long ulCount)
{
    unsigned long ulSlot;

    if (gs_d_stVisit == NULL)
        return;
    ulSlot = fn_ulHash(ulAddress, (unsigned long)eKind);
    while (gs_d_stVisit[ulSlot].ulKind != eVisitNone)
    {
        if (gs_d_stVisit[ulSlot].ulAddress == ulAddress && gs_d_stVisit[ulSlot].ulKind == (unsigned long)eKind)
        {
            gs_d_stVisit[ulSlot].ulCount = ulCount;
            return;
        }
        ulSlot = (ulSlot + 1) & (gs_ulVisitSize - 1);
    }
}

/* the family whose object tables an animation's events name */
static void fn_vOwner(GAM_tdeDCVisit eKind, unsigned long ulAddress, unsigned long ulOwner)
{
    unsigned long ulSlot;

    if (gs_d_stVisit == NULL)
        return;
    ulSlot = fn_ulHash(ulAddress, (unsigned long)eKind);
    while (gs_d_stVisit[ulSlot].ulKind != eVisitNone)
    {
        if (gs_d_stVisit[ulSlot].ulAddress == ulAddress && gs_d_stVisit[ulSlot].ulKind == (unsigned long)eKind)
        {
            gs_d_stVisit[ulSlot].ulOwner = ulOwner;
            return;
        }
        ulSlot = (ulSlot + 1) & (gs_ulVisitSize - 1);
    }
}

/* The elements of a Dreamcast double list from its tail through the previous pointers, in
   list order. Returns the count; *pp_ulElement is to be freed by the caller. */
static long fn_lPrevChain(unsigned long ulTail, unsigned long **pp_ulElement)
{
    unsigned long *d_ulElement = NULL;
    unsigned long *d_ulGrown;
    unsigned long ulElement = ulTail;
    unsigned long ulSwap;
    long lCount = 0;
    long lMax = 0;
    long lIndex;

    while (ulElement != 0 && lCount < C_lChainMax && fn_bInImage(ulElement))
    {
        if (lCount == lMax)
        {
            lMax = lMax ? 2 * lMax : 64;
            d_ulGrown = (unsigned long *)realloc(d_ulElement, lMax * sizeof(unsigned long));
            if (d_ulGrown == NULL)
            {
                gs_bNoMemory = 1;
                break;
            }
            d_ulElement = d_ulGrown;
        }
        d_ulElement[lCount++] = ulElement;
        ulElement = fn_ulPointer(ulElement + 4);
    }
    for (lIndex = 0; lIndex < lCount / 2; lIndex++)
    {
        ulSwap = d_ulElement[lIndex];
        d_ulElement[lIndex] = d_ulElement[lCount - 1 - lIndex];
        d_ulElement[lCount - 1 - lIndex] = ulSwap;
    }
    *pp_ulElement = d_ulElement;
    return lCount;
}

static unsigned long fn_ulMin(unsigned long ulA, unsigned long ulB)
{
    return ulA < ulB ? ulA : ulB;
}

/* DNM_C_ComplexSize, DNM_C_AdvancedSize in the end flags */
static GAM_tdeDCVisit fn_eDynamicsKind(unsigned long ulDynamics)
{
    unsigned long ulEndFlags = fn_ulDCRead32(ulDynamics + 0xC);

    if (ulEndFlags & 0x4)
        return eVisitDynamicsComplex;
    if (ulEndFlags & 0x2)
        return eVisitDynamicsAdvanced;
    return eVisitDynamics;
}

/* the events of a state's animation (6 bytes each, count at +0x1A), with the family whose
   object tables their numbers index (the conversions' input) */
static void fn_vAnimEvents(unsigned long ulFamily, unsigned long ulAnim)
{
    unsigned long ulEvents = ulAnim ? fn_ulDCRead32(ulAnim + 4) : 0;
    unsigned long ulCount = ulEvents ? fn_ucDCRead8(ulAnim + 0x1A) : 0;

    if (ulCount && fn_bInImage(ulEvents) && fn_bOnce(eVisitAnimEvents, ulEvents))
    {
        fn_vCount(eVisitAnimEvents, ulEvents, ulCount);
        fn_vOwner(eVisitAnimEvents, ulEvents, ulFamily);
    }
}

/* a light (0xF8 bytes, no pointer fields): the conversions' input */
static void fn_vLight(unsigned long ulLight)
{
    if (ulLight && fn_bInImage(ulLight))
        fn_bOnce(eVisitLight, ulLight);
}

/* a texture's information (28 bytes, no pointer fields): the conversions' input */
static void fn_vTextureInfo(unsigned long ulTexture)
{
    if (ulTexture && fn_bInImage(ulTexture))
        fn_bOnce(eVisitTextureInfo, ulTexture);
}

/* a 0x68-byte matrix a pointer names (the conversions' input; no pointer fields): free, or
   the one inline in a 3D data */
static void fn_vMatrix(unsigned long ulMatrix)
{
    if (ulMatrix && fn_bInImage(ulMatrix))
        fn_bOnce(eVisitMatrix, ulMatrix);
}

/*----------------------------------------------------------------------------------------*/
/* hierarchy                                                                               */
/*----------------------------------------------------------------------------------------*/

static void fn_vRadiosity(unsigned long ulRadiosity)
{
    unsigned long ulLods;
    unsigned long ulIndex;
    unsigned long ulCount;

    if (ulRadiosity == 0 || !fn_bOnce(eVisitRadiosity, ulRadiosity))
        return;
    /* LOD count, LOD array of (colour count, colours) */
    ulLods = fn_ulPointer(ulRadiosity + 4);
    ulCount = ulLods ? fn_ulMin(fn_ulDCRead32(ulRadiosity), 16) : 0;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_ulPointer(ulLods + 8 * ulIndex + 4);
}

static void fn_vSector(unsigned long ulSector)
{
    /* the original SECT_tdstSector's minimised lists (arrays): graphic (lod, mode, sector),
       collision, activity, sound interaction (sector, volume), sound events (sector, event) */
    static const unsigned char a_ucArray[5][4] =
    {
        { 0x20, 0x24, 8, 4 }, { 0x28, 0x2C, 4, 0 }, { 0x30, 0x34, 4, 0 },
        { 0x38, 0x3C, 8, 0 }, { 0x40, 0x44, 8, 0 }
    };
    static const GAM_tdeDCVisit a_eArray[5] =
    {
        eVisitGraphicInteraction, eVisitCollisionInteraction, eVisitActivityInteraction,
        eVisitSoundInteraction, eVisitSoundEvent
    };
    static const unsigned char a_ucHead[] = { 0x0, 0x4, 0xC, 0x14, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40 };
    unsigned long *d_ulElement;
    unsigned long ulArray;
    unsigned long ulCount;
    unsigned long ulIndex;
    long lCount;
    long lIndex;

    for (lIndex = 0; lIndex < (long)sizeof(a_ucHead); lIndex++)
        fn_ulPointer(ulSector + a_ucHead[lIndex]);
    /* the actors, from the tail */
    lCount = fn_lPrevChain(fn_ulDCRead32(ulSector + 4), &d_ulElement);
    for (lIndex = 0; lIndex < lCount; lIndex++)
    {
        fn_ulPointer(d_ulElement[lIndex] + 8);
        fn_ulPointer(d_ulElement[lIndex] + 0xC);
    }
    free(d_ulElement);
    /* static lights */
    ulArray = fn_ulDCRead32(ulSector + 0xC);
    ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulSector + 0x10), 256) : 0;
    if (ulCount && fn_bOnce(eVisitStaticLights, ulArray))
        fn_vCount(eVisitStaticLights, ulArray, ulCount);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_vLight(fn_ulPointer(ulArray + 4 * ulIndex));
    for (lIndex = 0; lIndex < 5; lIndex++)
    {
        ulArray = fn_ulDCRead32(ulSector + a_ucArray[lIndex][0]);
        ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulSector + a_ucArray[lIndex][1]), 1024) : 0;
        if (ulCount && fn_bOnce(a_eArray[lIndex], ulArray))
            fn_vCount(a_eArray[lIndex], ulArray, ulCount);
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
            fn_ulPointer(ulArray + a_ucArray[lIndex][2] * ulIndex + a_ucArray[lIndex][3]);
    }
    /* from 0x48: the bounding box */
}

static void fn_vGraph(unsigned long ulGraph)
{
    unsigned long *d_ulNode;
    unsigned long ulNode;
    unsigned long ulWaypoint;
    unsigned long ulArcs;
    unsigned long ulArc;
    long lCount;
    long lIndex;

    if (!fn_bOnce(eVisitGraph, ulGraph))
        return;
    fn_ulPointer(ulGraph);
    lCount = fn_lPrevChain(fn_ulPointer(ulGraph + 4), &d_ulNode);
    for (lIndex = 0; lIndex < lCount; lIndex++)
    {
        ulNode = d_ulNode[lIndex];
        if (!fn_bOnce(eVisitGraphNode, ulNode))
            continue;
        /* node (0x1C bytes): next, prev, graph, waypoint, 2 dwords, arc list */
        fn_ulPointer(ulNode);
        fn_ulPointer(ulNode + 8);
        ulWaypoint = fn_ulPointer(ulNode + 0xC);
        if (ulWaypoint && fn_bOnce(eVisitWaypoint, ulWaypoint))
            fn_ulPointer(ulWaypoint + 0x10);      /* vertex, radius, super-object */
        ulArcs = fn_ulPointer(ulNode + 0x18);
        if (ulArcs && fn_bOnce(eVisitArcList, ulArcs))
        {
            fn_ulPointer(ulArcs + 4);
            ulArc = fn_ulPointer(ulArcs);
            /* arc (0x20 bytes): next, prev, list, target node, capabilities, weights */
            while (ulArc && fn_bOnce(eVisitArc, ulArc))
            {
                fn_ulPointer(ulArc + 4);
                fn_ulPointer(ulArc + 8);
                fn_ulPointer(ulArc + 0xC);
                ulArc = fn_ulPointer(ulArc);
            }
        }
    }
    free(d_ulNode);
}

static void fn_vAnim3d(unsigned long ulAnim)
{
    if (!fn_bOnce(eVisitAnim3d, ulAnim))
        return;
    fn_ulPointer(ulAnim + 4);       /* events */
    fn_ulPointer(ulAnim + 0x14);    /* morph data */
}

static void fn_vSuperObject(unsigned long ulSo, long lDepth)
{
    static const unsigned char a_ucField[] = { 0x08, 0x0C, 0x14, 0x18, 0x1C, 0x20, 0x24, 0x34 };
    unsigned long ulType;
    unsigned long ulData;
    unsigned long ulPhysical;
    unsigned long ulChild;
    long lIndex;

    if (lDepth > C_lSuperObjectDepthMax || !fn_bOnce(eVisitSuperObject, ulSo))
        return;
    for (lIndex = 0; lIndex < (long)sizeof(a_ucField); lIndex++)
        fn_ulPointer(ulSo + a_ucField[lIndex]);
    /* local and global matrix */
    fn_vMatrix(fn_ulDCRead32(ulSo + 0x20));
    fn_vMatrix(fn_ulDCRead32(ulSo + 0x24));
    ulType = fn_ulDCRead32(ulSo);
    ulData = fn_ulPointer(ulSo + 4);
    if (ulType == 2 && ulData)
        fn_vPerso(ulData, 0);
    else if ((ulType == 0x20 || ulType == 0x40) && ulData && fn_bOnce(eVisitIpo, ulData))
    {
        /* instantiated physical object: physical object, radiosity */
        ulPhysical = fn_ulPointer(ulData);
        fn_vRadiosity(fn_ulPointer(ulData + 4));
        if (ulPhysical)
            fn_vPhysical(ulPhysical);
    }
    else if (ulType == 4 && ulData && fn_bOnce(eVisitSector, ulData))
        fn_vSector(ulData);
    ulChild = fn_ulDCRead32(ulSo + 8);
    for (lIndex = 0; ulChild && lIndex < 10000; lIndex++)
    {
        fn_vSuperObject(ulChild, lDepth + 1);
        ulChild = fn_ulDCRead32(ulChild + 0x14);
    }
}

/*----------------------------------------------------------------------------------------*/
/* actors                                                                                  */
/*----------------------------------------------------------------------------------------*/

static void fn_v3dData(unsigned long ul3dData);

static void fn_vCollSet(unsigned long ulCollSet)
{
    unsigned long ulList;
    unsigned long ulArray;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulGeo;
    unsigned long ulZone;
    unsigned long ulIndices;
    unsigned long ulNbIndices;
    long lIndex;

    /* ZDx lists, activation lists, current ones (zone lists) */
    for (lIndex = 0; lIndex < 12; lIndex++)
        fn_ulPointer(ulCollSet + 4 * lIndex);
    /* a ZDx list: array (head, count) of collide objects, the count again (16 bits) */
    for (lIndex = 0; lIndex < 4; lIndex++)
    {
        ulList = fn_ulDCRead32(ulCollSet + 4 * lIndex);
        if (!(ulList && fn_bInImage(ulList) && fn_bOnce(eVisitZdxList, ulList)))
            continue;
        ulArray = fn_ulPointer(ulList);
        ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulList + 4), 256) : 0;
        if (ulCount && fn_bOnce(eVisitZdxArray, ulArray))
            fn_vCount(eVisitZdxArray, ulArray, ulCount);
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        {
            ulGeo = fn_ulPointer(ulArray + 4 * ulIndex);
            if (ulGeo)
                fn_vCollideGeo(ulGeo);
        }
    }
    /* an activation list: array (head, count) of {zone list, 16-bit index}; a zone list:
       (16-bit indices, count) */
    for (lIndex = 4; lIndex < 8; lIndex++)
    {
        ulList = fn_ulDCRead32(ulCollSet + 4 * lIndex);
        if (!(ulList && fn_bInImage(ulList) && fn_bOnce(eVisitActivation, ulList)))
            continue;
        ulArray = fn_ulPointer(ulList);
        ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulList + 4), 65536) : 0;
        if (ulCount && fn_bOnce(eVisitActivationArray, ulArray))
            fn_vCount(eVisitActivationArray, ulArray, ulCount);
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        {
            ulZone = fn_ulPointer(ulArray + 8 * ulIndex);
            if (!(ulZone && fn_bOnce(eVisitZoneList, ulZone)))
                continue;
            ulIndices = fn_ulPointer(ulZone);
            ulNbIndices = ulIndices ? fn_ulMin(fn_ulDCRead32(ulZone + 4), 256) : 0;
            if (ulNbIndices && fn_bOnce(eVisitZoneIndexArray, ulIndices))
                fn_vCount(eVisitZoneIndexArray, ulIndices, ulNbIndices);
        }
    }
}

static void fn_vPerso(unsigned long ulPerso, unsigned char bPlaceholder)
{
    unsigned long a_ulField[11];
    unsigned long ulInternal;
    unsigned long ulSo;
    unsigned long ulDynamics;
    unsigned long ulGraph;
    unsigned long ulNode;
    unsigned long ulMind;
    long lIndex;
    long lOffset;

    if (!fn_bOnce(eVisitPerso, ulPerso))
        return;
    /* the original tdstEngineObject with the console's defines: 3D data, standard game, dynam,
       brain, cine info, collide set, way, light, sector info, micro, sound (two roll-off
       distances, no pointers) */
    for (lIndex = 0; lIndex < 11; lIndex++)
        a_ulField[lIndex] = fn_ulPointer(ulPerso + 4 * lIndex);
    /* cine info: init, current, visibility, work (0x7C bytes each), targeted super-objects at
       +0x68 and +0x6C */
    if (a_ulField[4] && fn_bOnce(eVisitCineInfo, a_ulField[4]))
    {
        for (lIndex = 0; lIndex < 4; lIndex++)
        {
            ulInternal = fn_ulPointer(a_ulField[4] + 4 * lIndex);
            if (!(ulInternal && fn_bOnce(eVisitCineInfoInternal, ulInternal)))
                continue;
            for (lOffset = 0x68; lOffset <= 0x6C; lOffset += 4)
            {
                ulSo = fn_ulPointer(ulInternal + lOffset);
                if (ulSo)
                    fn_vSuperObject(ulSo, 0);
            }
        }
    }
    /* micro: matrix, active flag */
    if (a_ulField[9] && fn_bOnce(eVisitMicro, a_ulField[9]))
        fn_vMatrix(fn_ulPointer(a_ulField[9]));
    if (a_ulField[0])
        fn_v3dData(a_ulField[0]);
    /* the original tdstDynam: dynamics, parsing data; DNM_tdstDynamics with the 0x68-byte
       matrices: identity card +4, collision report +0x170; its size (base, advanced or
       complex) from the end flags at +0xC, as the engine allocates it */
    if (a_ulField[2] && fn_bOnce(eVisitDynam, a_ulField[2]))
    {
        ulDynamics = fn_ulPointer(a_ulField[2]);
        fn_ulPointer(a_ulField[2] + 4);
        if (ulDynamics && fn_bOnce(fn_eDynamicsKind(ulDynamics), ulDynamics))
        {
            fn_ulPointer(ulDynamics + 4);
            fn_ulPointer(ulDynamics + 0x170);
        }
    }
    if (a_ulField[5] && fn_bOnce(eVisitCollSet, a_ulField[5]))
        fn_vCollSet(a_ulField[5]);
    if (a_ulField[6] && fn_bOnce(eVisitMsWay, a_ulField[6]))
    {
        ulGraph = fn_ulPointer(a_ulField[6]);
        if (ulGraph)
            fn_vGraph(ulGraph);
    }
    /* light: light, visual light, node in sector */
    if (a_ulField[7] && fn_bOnce(eVisitMsLight, a_ulField[7]))
    {
        fn_vLight(fn_ulPointer(a_ulField[7] + 0x2C));
        fn_ulPointer(a_ulField[7] + 0x30);
        fn_ulPointer(a_ulField[7] + 0x34);
    }
    /* sector info: current sector, the actor's node for the sector's actor list */
    if (a_ulField[8] && fn_bOnce(eVisitSectInfo, a_ulField[8]))
    {
        fn_ulPointer(a_ulField[8]);
        ulNode = fn_ulPointer(a_ulField[8] + 4);
        if (ulNode && fn_bOnce(eVisitSectorNode, ulNode))
            fn_ulPointer(ulNode);
    }
    if (a_ulField[1] && fn_bOnce(eVisitStdGame, a_ulField[1]))
        fn_ulPointer(a_ulField[1] + 0xC);
    if (a_ulField[3] && fn_bOnce(eVisitBrain, a_ulField[3]))
    {
        ulMind = fn_ulPointer(a_ulField[3]);
        /* an always slot's mind is filled with the slot number until the spawn */
        if (ulMind && !bPlaceholder)
            fn_vMind(ulMind);
    }
}

/*----------------------------------------------------------------------------------------*/
/* 3D data, families, states, object tables                                                */
/*----------------------------------------------------------------------------------------*/

static void fn_v3dData(unsigned long ul3dData)
{
    /* the original tdst3dData with the 0x68-byte matrix inline at 0x18: absolute matrix,
       event activation, hierarchy couples, state in last frame, wanted state, channels,
       first active channel; tdstFrame3d at 0xAC (elements, angular speed matrix, linear
       speed vector, hierarchy, anim at 0xC0); morph channel list 0xC8, shadow game material
       0xDC, shadow texture 0xE0 */
    static const unsigned char a_ucField[] =
    {
        0x80, 0x88, 0x8C, 0x94, 0x98, 0xA0, 0xA8, 0xAC, 0xB0, 0xB4, 0xBC, 0xC8, 0xE0
    };
    unsigned long a_ulField[6];
    unsigned long ulAnim;
    unsigned long ulMaterial;
    long lIndex;

    if (!fn_bOnce(eVisit3dData, ul3dData))
        return;
    /* states x3, object tables x2, family */
    for (lIndex = 0; lIndex < 6; lIndex++)
        a_ulField[lIndex] = fn_ulPointer(ul3dData + 4 * lIndex);
    for (lIndex = 0; lIndex < (long)sizeof(a_ucField); lIndex++)
        fn_ulPointer(ul3dData + a_ucField[lIndex]);
    fn_vMatrix(fn_ulDCRead32(ul3dData + 0x80));
    ulAnim = fn_ulPointer(ul3dData + 0xC0);
    if (ulAnim)
        fn_vAnim3d(ulAnim);
    ulMaterial = fn_ulPointer(ul3dData + 0xDC);
    if (ulMaterial)
        fn_vGameMaterial(ulMaterial);
    if (a_ulField[3])
        fn_vObjectList(a_ulField[3]);
    if (a_ulField[4])
        fn_vObjectList(a_ulField[4]);
    if (a_ulField[5])
        fn_vFamily(a_ulField[5]);
}

static void fn_vFamily(unsigned long ulFamily)
{
    unsigned long ulStates;
    unsigned long ulDefault;
    unsigned long ulLists;
    unsigned long ulCount;
    unsigned long ulIndex;

    if (!fn_bOnce(eVisitFamily, ulFamily))
        return;
    fn_ulPointer(ulFamily);
    fn_ulPointer(ulFamily + 4);
    fn_ulPointer(ulFamily + 8);
    ulStates = fn_ulPointer(ulFamily + 0x10);
    ulDefault = fn_ulPointer(ulFamily + 0x18);
    ulLists = fn_ulPointer(ulFamily + 0x1C);
    fn_ulPointer(ulFamily + 0x24);
    /* states: arrays of 0x20 bytes; object tables: 0xC bytes */
    ulCount = ulStates ? fn_ulMin(fn_ulDCRead32(ulFamily + 0x14), 2000) : 0;
    if (ulCount && fn_bOnce(eVisitStateArray, ulStates))
        fn_vCount(eVisitStateArray, ulStates, ulCount);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        fn_vState(ulStates + 0x20 * ulIndex);
        fn_vAnimEvents(ulFamily, fn_ulDCRead32(ulStates + 0x20 * ulIndex));
    }
    if (ulDefault)
        fn_vObjectList(ulDefault);
    ulCount = ulLists ? fn_ulMin(fn_ulDCRead32(ulFamily + 0x20), 500) : 0;
    if (ulCount && fn_bOnce(eVisitObjectListArray, ulLists))
        fn_vCount(eVisitObjectListArray, ulLists, ulCount);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_vObjectList(ulLists + 0xC * ulIndex);
}

static void fn_vState(unsigned long ulState)
{
    unsigned long ulAnim;
    unsigned long ulTransitions;
    unsigned long ulProhibited;
    unsigned long ulCount;
    unsigned long ulIndex;

    if (!fn_bOnce(eVisitState, ulState))
        return;
    ulAnim = fn_ulPointer(ulState);                 /* animation reference */
    if (ulAnim)
        fn_vAnim3d(ulAnim);
    ulTransitions = fn_ulPointer(ulState + 0x4);
    ulProhibited = fn_ulPointer(ulState + 0xC);
    fn_ulPointer(ulState + 0x14);                   /* next state */
    fn_ulPointer(ulState + 0x18);                   /* mechanics card */
    /* transitions (12 bytes), prohibited states */
    ulCount = ulTransitions ? fn_ulMin(fn_ulDCRead32(ulState + 0x8), 500) : 0;
    if (ulCount && fn_bOnce(eVisitTransitionArray, ulTransitions))
        fn_vCount(eVisitTransitionArray, ulTransitions, ulCount);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        fn_ulPointer(ulTransitions + 12 * ulIndex);
        fn_ulPointer(ulTransitions + 12 * ulIndex + 4);
    }
    ulCount = ulProhibited ? fn_ulMin(fn_ulDCRead32(ulState + 0x10), 500) : 0;
    if (ulCount && fn_bOnce(eVisitProhibitArray, ulProhibited))
        fn_vCount(eVisitProhibitArray, ulProhibited, ulCount);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_ulPointer(ulProhibited + 4 * ulIndex);
}

static void fn_vObjectList(unsigned long ulList)
{
    unsigned long ulStart;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulElement;
    unsigned long ulTarget;
    unsigned short uwType;

    if (!fn_bOnce(eVisitObjectList, ulList))
        return;
    ulStart = fn_ulPointer(ulList);
    fn_ulPointer(ulList + 4);
    ulCount = ulStart ? fn_ulMin(fn_ulDCRead32(ulList + 8) & 0xFFFF, 2000) : 0;
    if (ulCount && fn_bOnce(eVisitObjectTable, ulStart))
        fn_vCount(eVisitObjectTable, ulStart, ulCount);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        /* the original tdstObjectsTableElement (16 bytes here): custom zoom, target, channel
           number, the target's kind at +0xC (0 physical object, 5 event, 0xFFFF none) */
        ulElement = ulStart + 16 * ulIndex;
        uwType = fn_uwDCRead16(ulElement + 0xC);
        fn_ulPointer(ulElement);
        ulTarget = fn_ulPointer(ulElement + 4);
        if (ulTarget && uwType == 0)
            fn_vPhysical(ulTarget);
    }
}

static void fn_vPhysical(unsigned long ulPhysical)
{
    unsigned long ulVisual;
    unsigned long ulCollide;
    unsigned long ulZdr;
    unsigned long ulGeo;
    unsigned long ulRli;
    unsigned long ulCount;
    unsigned long ulIndex;

    if (!fn_bOnce(eVisitPhysical, ulPhysical))
        return;
    ulVisual = fn_ulPointer(ulPhysical);
    /* collide set: zdm, zdd, zde, zdr */
    ulCollide = fn_ulPointer(ulPhysical + 4);
    if (ulCollide && fn_bOnce(eVisitCollideSet, ulCollide))
    {
        ulZdr = fn_ulPointer(ulCollide + 0xC);
        if (ulZdr)
            fn_vCollideGeo(ulZdr);
    }
    fn_ulPointer(ulPhysical + 8);                   /* bounding volume */
    /* the original GEO_tdstVisualSet with one level of detail inline: last distance,
       geometric object, RLI table, number of RLI */
    if (ulVisual && fn_bOnce(eVisitVisualSet, ulVisual))
    {
        fn_ulPointer(ulVisual);
        ulGeo = fn_ulPointer(ulVisual + 4);
        ulRli = fn_ulPointer(ulVisual + 8);
        ulCount = ulRli ? fn_ulMin(fn_ulDCRead32(ulVisual + 0xC), 64) : 0;
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
            fn_vRadiosity(fn_ulPointer(ulRli + 4 * ulIndex));
        if (ulGeo)
            fn_vGeometric(ulGeo);
    }
}

/*----------------------------------------------------------------------------------------*/
/* geometry and materials                                                                  */
/*----------------------------------------------------------------------------------------*/

/* the octree (+0x18) and the edge materials (+0x20, count at +0x30) */
static void fn_vGeoExtra(unsigned long ulGeo)
{
    unsigned long *d_ulStack = NULL;
    unsigned long *d_ulGrown;
    unsigned long ulOctree;
    unsigned long ulNode;
    unsigned long ulChildren;
    unsigned long ulChild;
    unsigned long ulEdges;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulMaterial;
    long lDepth = 0;
    long lMax = 0;

    ulOctree = fn_ulDCRead32(ulGeo + 0x18);
    if (ulOctree && fn_bInImage(ulOctree) && fn_bOnce(eVisitOctree, ulOctree))
    {
        fn_ulPointer(ulOctree + 8);                 /* element bases table */
        ulNode = fn_ulPointer(ulOctree);            /* root */
        if (ulNode)
        {
            lMax = 64;
            d_ulStack = (unsigned long *)malloc(lMax * sizeof(unsigned long));
            if (d_ulStack == NULL)
                gs_bNoMemory = 1;
            else
                d_ulStack[lDepth++] = ulNode;
        }
        while (lDepth > 0)
        {
            ulNode = d_ulStack[--lDepth];
            if (!fn_bOnce(eVisitOctreeNode, ulNode))
                continue;
            ulChildren = fn_ulPointer(ulNode + 0x18);  /* 8 child pointers */
            fn_ulPointer(ulNode + 0x1C);               /* face index list */
            for (ulIndex = 0; ulChildren && ulIndex < 8; ulIndex++)
            {
                ulChild = fn_ulPointer(ulChildren + 4 * ulIndex);
                if (!ulChild)
                    continue;
                if (lDepth == lMax)
                {
                    lMax *= 2;
                    d_ulGrown = (unsigned long *)realloc(d_ulStack, lMax * sizeof(unsigned long));
                    if (d_ulGrown == NULL)
                    {
                        gs_bNoMemory = 1;
                        lDepth = 0;
                        break;
                    }
                    d_ulStack = d_ulGrown;
                }
                d_ulStack[lDepth++] = ulChild;
            }
        }
        free(d_ulStack);
    }
    ulEdges = fn_ulDCRead32(ulGeo + 0x20);
    if (ulEdges && fn_bInImage(ulEdges) && fn_bOnce(eVisitEdgeMaterials, ulEdges))
    {
        ulCount = fn_uwDCRead16(ulGeo + 0x30);
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        {
            ulMaterial = fn_ulPointer(ulEdges + 4 * ulIndex);
            if (ulMaterial)
                fn_vGameMaterial(ulMaterial);
        }
    }
}

/* the third field: one game material per vertex (count at +0x2C) */
static void fn_vPointMaterials(unsigned long ulGeo, GAM_tdeDCVisit eKind)
{
    unsigned long ulArray = fn_ulDCRead32(ulGeo + 8);
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulMaterial;

    if (!ulArray || !fn_bInImage(ulArray) || !fn_bOnce(eKind, ulArray))
        return;
    ulCount = fn_uwDCRead16(ulGeo + 0x2C);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        ulMaterial = fn_ulPointer(ulArray + 4 * ulIndex);
        if (ulMaterial)
            fn_vGameMaterial(ulMaterial);
    }
}

static void fn_vGeometric(unsigned long ulGeo)
{
    /* the original engine's geometric object: points, normals, point materials, received
       light, element types, elements, octree, edges, edge materials, parallel boxes; the
       four counts at 0x2C-0x32 */
    static const unsigned char a_ucField[] = { 0x0, 0x4, 0x8, 0xC, 0x10, 0x18, 0x1C, 0x20, 0x24 };
    static const unsigned char a_ucTriangles[] = { 0x8, 0xC, 0x10, 0x14, 0x18 };
    unsigned long ulTypes;
    unsigned long ulElements;
    unsigned long ulElement;
    unsigned long ulMaterial;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned short uwType;
    long lIndex;

    if (!fn_bOnce(eVisitGeometric, ulGeo))
        return;
    for (lIndex = 0; lIndex < (long)sizeof(a_ucField); lIndex++)
        fn_ulPointer(ulGeo + a_ucField[lIndex]);
    fn_vGeoExtra(ulGeo);
    ulTypes = fn_ulDCRead32(ulGeo + 0x10);
    ulElements = fn_ulDCRead32(ulGeo + 0x14);
    fn_ulPointer(ulGeo + 0x14);
    fn_vPointMaterials(ulGeo, eVisitGeometricMaterials);
    ulCount = fn_uwDCRead16(ulGeo + 0x2E);
    if (!(ulTypes && ulElements) || ulCount > 4096)
        return;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        uwType = fn_uwDCRead16(ulTypes + 2 * ulIndex);
        ulElement = fn_ulPointer(ulElements + 4 * ulIndex);
        if (ulElement && uwType == 1 && fn_bOnce(eVisitTriangles, ulElement))
        {
            /* triangles: game material, counts, the PC's four arrays and one more at 0x18 */
            ulMaterial = fn_ulPointer(ulElement);
            for (lIndex = 0; lIndex < (long)sizeof(a_ucTriangles); lIndex++)
                fn_ulPointer(ulElement + a_ucTriangles[lIndex]);
            if (ulMaterial)
                fn_vGameMaterial(ulMaterial);
        }
        else if (ulElement && uwType == 3 && fn_bOnce(eVisitSprites, ulElement))
        {
            /* sprites: one sprite inline, its visual material first */
            ulMaterial = fn_ulPointer(ulElement);
            if (ulMaterial)
                fn_vVisualMaterial(ulMaterial);
        }
    }
}

static void fn_vCollideGeo(unsigned long ulGeo)
{
    static const unsigned char a_ucTriangles[] = { 0x8, 0xC, 0x10, 0x14, 0x18 };
    unsigned long ulTypes;
    unsigned long ulElements;
    unsigned long ulElement;
    unsigned long ulMaterial;
    unsigned long ulArray;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulItems;
    unsigned long ulItem;
    unsigned long ulSize;
    unsigned short uwType;
    long lIndex;

    if (!fn_bOnce(eVisitCollideGeo, ulGeo))
        return;
    for (lIndex = 0; lIndex <= 0x24; lIndex += 4)
        fn_ulPointer(ulGeo + lIndex);
    fn_vGeoExtra(ulGeo);
    ulTypes = fn_ulDCRead32(ulGeo + 0x10);
    ulElements = fn_ulDCRead32(ulGeo + 0x14);
    fn_vPointMaterials(ulGeo, eVisitCollideMaterials);
    ulCount = fn_uwDCRead16(ulGeo + 0x2E);
    if (!(ulTypes && ulElements) || ulCount > 4096)
        return;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        uwType = fn_uwDCRead16(ulTypes + 2 * ulIndex);
        ulElement = fn_ulPointer(ulElements + 4 * ulIndex);
        if (!ulElement || !fn_bOnce(eVisitCollideElement, ulElement))
            continue;
        if (uwType == 1)
        {
            /* triangles: material, counts, the four arrays and one more at 0x18 */
            ulMaterial = fn_ulPointer(ulElement);
            for (lIndex = 0; lIndex < (long)sizeof(a_ucTriangles); lIndex++)
                fn_ulPointer(ulElement + a_ucTriangles[lIndex]);
            if (ulMaterial)
                fn_vGameMaterial(ulMaterial);
        }
        else if (uwType == 7 || uwType == 8)
        {
            /* spheres (12 bytes) / aligned boxes (8 bytes), game material at +4 */
            ulArray = fn_ulPointer(ulElement);
            ulSize = uwType == 7 ? 12 : 8;
            ulItems = ulArray ? fn_ulMin(fn_uwDCRead16(ulElement + 4), 4096) : 0;
            for (ulItem = 0; ulItem < ulItems; ulItem++)
            {
                ulMaterial = fn_ulPointer(ulArray + ulSize * ulItem + 4);
                if (ulMaterial)
                    fn_vGameMaterial(ulMaterial);
            }
        }
    }
}

static void fn_vGameMaterial(unsigned long ulMaterial)
{
    unsigned long ulVisual;

    if (!fn_bOnce(eVisitGameMaterial, ulMaterial))
        return;
    /* visual, mechanics, -, collide */
    ulVisual = fn_ulPointer(ulMaterial);
    fn_ulPointer(ulMaterial + 4);
    fn_ulPointer(ulMaterial + 0xC);
    if (ulVisual)
        fn_vVisualMaterial(ulVisual);
}

static void fn_vVisualMaterial(unsigned long ulMaterial)
{
    unsigned long ulNode;
    unsigned long ulCount;
    unsigned long ulIndex;

    if (!fn_bOnce(eVisitVisualMaterial, ulMaterial))
        return;
    /* the texture at 0x4C; after the 0xD0-byte gap the animated textures: first node 0x138,
       current 0x13C, count 0x140; a node: texture, time, next */
    fn_vTextureInfo(fn_ulPointer(ulMaterial + 0x4C));
    fn_ulPointer(ulMaterial + 0x13C);
    ulNode = fn_ulPointer(ulMaterial + 0x138);
    ulCount = fn_ulMin(fn_uwDCRead16(ulMaterial + 0x140), 256);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        if (!ulNode || !fn_bOnce(eVisitAnimTexture, ulNode))
            break;
        fn_vTextureInfo(fn_ulPointer(ulNode));
        ulNode = fn_ulPointer(ulNode + 8);
    }
}

/*----------------------------------------------------------------------------------------*/
/* AI                                                                                      */
/*----------------------------------------------------------------------------------------*/

static unsigned char fn_bIsPointerDsgType(unsigned long ulType)
{
    /* waypoint, perso, behaviour, action, game material, graph, super-object */
    return (unsigned char)(ulType == 8 || ulType == 9 || ulType == 12 || ulType == 13
                           || ulType == 15 || ulType == 17 || ulType == 24);
}

static void fn_vDsgBuffer(unsigned long ulDsgVar, unsigned long ulBuffer)
{
    unsigned long ulInfo;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulOffset;
    unsigned long ulType;
    unsigned long ulValue;
    unsigned long ulElements;
    unsigned long ulElement;

    if (!ulBuffer)
        return;
    /* the variables' info: 16 bytes each, offset in the buffer then type */
    ulInfo = fn_ulDCRead32(ulDsgVar + 4);
    ulCount = fn_ucDCRead8(ulDsgVar + 12);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        ulOffset = fn_ulDCRead32(ulInfo + 16 * ulIndex);
        ulType = fn_ulDCRead32(ulInfo + 16 * ulIndex + 4);
        if (fn_bIsPointerDsgType(ulType))
        {
            ulValue = fn_ulPointer(ulBuffer + ulOffset);
            if (ulValue && ulType == C_ulDsgGraph)
                fn_vGraph(ulValue);
        }
        else if (ulType == 18 || ulType == 22 || ulType == 23)
        {
            /* perso, waypoint, text arrays: the original tdstArray (element type, max size
               byte, 4-byte elements) */
            if (!fn_bIsPointerDsgType(fn_ulDCRead32(ulBuffer + ulOffset)))
                continue;
            ulElements = fn_ucDCRead8(ulBuffer + ulOffset + 4);
            for (ulElement = 0; ulElement < ulElements; ulElement++)
                fn_ulPointer(ulBuffer + ulOffset + 8 + 4 * ulElement);
        }
    }
}

static void fn_vNodeTarget(unsigned char ucType, unsigned long ulTarget)
{
    unsigned long ulScript;

    switch (ucType)
    {
    case C_ucNodeFamily:        fn_vFamily(ulTarget); break;
    case C_ucNodePerso:         fn_vPerso(ulTarget, 0); break;
    case C_ucNodeState:         fn_vState(ulTarget); break;
    case C_ucNodeSuperObject:   fn_vSuperObject(ulTarget, 0); break;
    case C_ucNodeBehaviour:     fn_vBehaviour(ulTarget); break;
    case C_ucNodeObjectTable:   fn_vObjectList(ulTarget); break;
    case C_ucNodeGameMaterial:  fn_vGameMaterial(ulTarget); break;
    case C_ucNodeModel:         fn_vAIModel(ulTarget); break;
    case C_ucNodeGraph:         fn_vGraph(ulTarget); break;
    case C_ucNodeMacro:
        /* a macro: initial and current script */
        if (fn_bOnce(eVisitMacro, ulTarget))
        {
            ulScript = fn_ulPointer(ulTarget);
            if (ulScript)
                fn_vScript(ulScript);
            ulScript = fn_ulPointer(ulTarget + 4);
            if (ulScript)
                fn_vScript(ulScript);
        }
        break;
    default:
        break;
    }
}

static unsigned char fn_bIsPointerNodeType(unsigned char ucType)
{
    /* the other pointer parameters (14, 20, 21, 26, 29, 33, 36) are not followed */
    return (unsigned char)(ucType == 14 || (ucType >= 20 && ucType <= 26) || ucType == 28
                           || ucType == 29 || (ucType >= 31 && ucType <= 33) || ucType == 35
                           || ucType == 36 || ucType == 38 || ucType == 39);
}

/* a script: { node array }; a node: 12 bytes, parameter, a Dreamcast dword, then the PC's
   4 bytes (depth at +10, type at +11) */
static void fn_vScript(unsigned long ulScript)
{
    unsigned long ulFirst;
    unsigned long ulNode;
    unsigned long ulTarget;
    unsigned char ucType;
    long lIndex;

    ulFirst = ulNode = fn_ulPointer(ulScript);
    if (!ulNode || !fn_bOnce(eVisitNodes, ulNode))
        return;
    for (lIndex = 0; lIndex < 100000; lIndex++, ulNode += 12)
    {
        ucType = fn_ucDCRead8(ulNode + 11);
        if (fn_bIsPointerNodeType(ucType))
        {
            ulTarget = fn_ulPointer(ulNode);
            if (ulTarget)
                fn_vNodeTarget(ucType, ulTarget);
        }
        if (fn_ucDCRead8(ulNode + 10) == 0)    /* the end of the tree has depth 0 */
            break;
    }
    fn_vCount(eVisitNodes, ulFirst, (unsigned long)lIndex + 1);
}

static void fn_vBehaviour(unsigned long ulBehaviour)
{
    unsigned long ulScripts;
    unsigned long ulSchedule;
    unsigned long ulCount;
    unsigned long ulIndex;

    if (!fn_bOnce(eVisitBehaviour, ulBehaviour))
        return;
    /* scripts (inline Script structures), schedule script, a Dreamcast dword, count */
    ulScripts = fn_ulPointer(ulBehaviour);
    ulSchedule = fn_ulPointer(ulBehaviour + 4);
    ulCount = ulScripts ? fn_ucDCRead8(ulBehaviour + 12) : 0;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_vScript(ulScripts + 4 * ulIndex);
    if (ulSchedule)
        fn_vScript(ulSchedule);
}

static void fn_vAIModel(unsigned long ulModel)
{
    unsigned long a_ulList[2];
    unsigned long ulDsgVar;
    unsigned long ulMacros;
    unsigned long ulEntries;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulScript;
    long lList;

    if (!fn_bOnce(eVisitAIModel, ulModel))
        return;
    a_ulList[0] = fn_ulPointer(ulModel);            /* normal behaviours */
    a_ulList[1] = fn_ulPointer(ulModel + 4);        /* reflexes */
    ulDsgVar = fn_ulPointer(ulModel + 8);
    ulMacros = fn_ulPointer(ulModel + 12);
    for (lList = 0; lList < 2; lList++)
    {
        if (!(a_ulList[lList] && fn_bOnce(eVisitBehaviours, a_ulList[lList])))
            continue;
        /* entries (16 bytes each), count, a third pointer */
        ulEntries = fn_ulPointer(a_ulList[lList]);
        fn_ulPointer(a_ulList[lList] + 8);
        ulCount = fn_ulMin(fn_ulDCRead32(a_ulList[lList] + 4), 1000);
        if (ulEntries && ulCount && fn_bOnce(eVisitBehaviourArray, ulEntries))
            fn_vCount(eVisitBehaviourArray, ulEntries, ulCount);
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
            fn_vBehaviour(ulEntries + 16 * ulIndex);
    }
    if (ulDsgVar && fn_bOnce(eVisitDsgVar, ulDsgVar))
    {
        ulEntries = fn_ulPointer(ulDsgVar);         /* the initial buffer */
        fn_ulPointer(ulDsgVar + 4);
        fn_vDsgBuffer(ulDsgVar, ulEntries);
    }
    if (ulMacros && fn_bOnce(eVisitMacros, ulMacros))
    {
        /* entries of (initial, current script), count byte */
        ulEntries = fn_ulPointer(ulMacros);
        ulCount = fn_ucDCRead8(ulMacros + 4);
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        {
            ulScript = fn_ulPointer(ulEntries + 8 * ulIndex);
            if (ulScript)
                fn_vScript(ulScript);
            ulScript = fn_ulPointer(ulEntries + 8 * ulIndex + 4);
            if (ulScript)
                fn_vScript(ulScript);
        }
    }
}

static void fn_vMind(unsigned long ulMind)
{
    unsigned long a_ulIntelligence[2];
    unsigned long ulModel;
    unsigned long ulDsgMem;
    unsigned long ulPointer;
    unsigned long ulInitial;
    unsigned long ulDsgVar;
    long lIndex;
    long lField;

    if (!fn_bOnce(eVisitMind, ulMind))
        return;
    /* AI model, intelligence, reflex, design variable memory */
    ulModel = fn_ulPointer(ulMind);
    a_ulIntelligence[0] = fn_ulPointer(ulMind + 4);
    a_ulIntelligence[1] = fn_ulPointer(ulMind + 8);
    ulDsgMem = fn_ulPointer(ulMind + 12);
    for (lIndex = 0; lIndex < 2; lIndex++)
    {
        if (!(a_ulIntelligence[lIndex] && fn_bOnce(eVisitIntelligence, a_ulIntelligence[lIndex])))
            continue;
        for (lField = 0; lField < 6; lField++)
            fn_ulPointer(a_ulIntelligence[lIndex] + 4 * lField);
        /* a pointer to the script AI pointer; the action table, entries first */
        ulPointer = fn_ulDCRead32(a_ulIntelligence[lIndex]);
        if (ulPointer && fn_bInImage(ulPointer))
            fn_ulPointer(ulPointer);
        ulPointer = fn_ulDCRead32(a_ulIntelligence[lIndex] + 0x10);
        if (ulPointer && fn_bInImage(ulPointer) && fn_bOnce(eVisitActionTable, ulPointer))
            fn_ulPointer(ulPointer);
    }
    if (ulModel)
        fn_vAIModel(ulModel);
    if (ulDsgMem && fn_bOnce(eVisitDsgMem, ulDsgMem))
    {
        /* pointer to the model's variables, initial buffer, current buffer */
        ulPointer = fn_ulPointer(ulDsgMem);
        ulInitial = fn_ulPointer(ulDsgMem + 4);
        fn_ulPointer(ulDsgMem + 8);
        ulDsgVar = ulPointer ? fn_ulPointer(ulPointer) : 0;
        if (ulDsgVar && ulInitial)
            fn_vDsgBuffer(ulDsgVar, ulInitial);
    }
}

/*----------------------------------------------------------------------------------------*/
/* the level header after the worlds                                                       */
/*----------------------------------------------------------------------------------------*/

static void fn_vAlways(unsigned long ulAlways)
{
    unsigned long *d_ulElement;
    unsigned long ulSuperObjects;
    unsigned long ulPersos;
    unsigned long ulGenerators;
    unsigned long ulTail;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulPerso;
    long lCount;
    long lIndex;

    /* the original tdstAlways: max count, model list (head, tail), super-object array
       (0x48 bytes each), engine object init array (0x2C bytes each), generator array */
    fn_ulPointer(ulAlways + 4);
    ulTail = fn_ulPointer(ulAlways + 8);
    ulCount = fn_ulMin(fn_ulDCRead32(ulAlways), 1024);
    ulSuperObjects = fn_ulPointer(ulAlways + 0x10);
    ulPersos = fn_ulPointer(ulAlways + 0x14);
    ulGenerators = fn_ulPointer(ulAlways + 0x18);
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
    {
        if (ulSuperObjects)
            fn_vSuperObject(ulSuperObjects + 0x48 * ulIndex, 0);
        if (ulPersos)
            fn_vPerso(ulPersos + 0x2C * ulIndex, 1);
        if (ulGenerators)
            fn_ulPointer(ulGenerators + 4 * ulIndex);
    }
    /* the model list: next, prev, father, type, perso */
    lCount = fn_lPrevChain(ulTail, &d_ulElement);
    for (lIndex = 0; lIndex < lCount; lIndex++)
    {
        fn_ulPointer(d_ulElement[lIndex]);
        fn_ulPointer(d_ulElement[lIndex] + 8);
        ulPerso = fn_ulPointer(d_ulElement[lIndex] + 0x10);
        if (ulPerso)
            fn_vPerso(ulPerso, 0);
    }
    free(d_ulElement);
}

/* the personal type of a perso (its standard game's +8) */
static unsigned long fn_ulPersoType(unsigned long ulPerso)
{
    return fn_ulDCRead32(fn_ulDCRead32(ulPerso + 4) + 8);
}

/* The fix characters the level uses (count dword 23, table dword 25). An entry is only the
   perso (4 bytes) when the perso is an always model (personal type >= 0x10000, or one of the
   always model list's types), else 0x84 bytes: perso, super-object, 4 bytes, 0x68-byte
   matrix, the super-object's flags, next, previous, father. */
static void fn_vFixCharacters(unsigned long ulHeader, unsigned long ulAlways)
{
    unsigned long *d_ulType = NULL;
    unsigned long *d_ulGrown;
    unsigned long ulElement;
    unsigned long ulPerso;
    unsigned long ulType;
    unsigned long ulEntry;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulSo;
    long lTypes = 0;
    long lMax = 0;
    long lType;
    unsigned char bAlways;

    if (ulAlways)
    {
        ulElement = fn_ulDCRead32(ulAlways + 4);
        while (ulElement && fn_bInImage(ulElement) && lTypes < 4096)
        {
            ulPerso = fn_ulDCRead32(ulElement + 0x10);
            if (ulPerso && fn_bInImage(ulPerso))
            {
                ulType = fn_ulPersoType(ulPerso);
                for (lType = 0; lType < lTypes && d_ulType[lType] != ulType; lType++)
                    ;
                if (lType == lTypes)
                {
                    if (lTypes == lMax)
                    {
                        lMax = lMax ? 2 * lMax : 64;
                        d_ulGrown = (unsigned long *)realloc(d_ulType, lMax * sizeof(unsigned long));
                        if (d_ulGrown == NULL)
                        {
                            gs_bNoMemory = 1;
                            break;
                        }
                        d_ulType = d_ulGrown;
                    }
                    d_ulType[lTypes++] = ulType;
                }
            }
            ulElement = fn_ulDCRead32(ulElement);
        }
    }
    ulCount = fn_ulMin(fn_ulDCRead32(ulHeader + 4 * 23), 64);
    ulEntry = fn_ulDCRead32(ulHeader + 4 * 25);
    for (ulIndex = 0; ulEntry && ulIndex < ulCount; ulIndex++)
    {
        ulPerso = fn_ulPointer(ulEntry);
        ulType = ulPerso ? fn_ulPersoType(ulPerso) : 0;
        bAlways = (unsigned char)(ulType >= 0x10000);
        for (lType = 0; !bAlways && lType < lTypes; lType++)
            bAlways = (unsigned char)(d_ulType[lType] == ulType);
        /* the loader reads the entries in table order (GAM/Specif/DCLoad.c) */
        if (fn_bOnce(eVisitFixCharacter, ulEntry))
            fn_vCount(eVisitFixCharacter, ulEntry, bAlways ? 4 : 0x84);
        if (bAlways)
        {
            ulEntry += 4;
            continue;
        }
        ulSo = fn_ulPointer(ulEntry + 4);
        fn_ulPointer(ulEntry + 0x78);
        fn_ulPointer(ulEntry + 0x7C);
        fn_ulPointer(ulEntry + 0x80);
        if (ulSo)
            fn_vSuperObject(ulSo, 0);
        ulEntry += 0x84;
    }
    free(d_ulType);
}

/* a double list of super-objects (head, tail, count); elements data, next, prev, father */
static void fn_vSuperObjectList(unsigned long ulList)
{
    unsigned long ulElement;

    if (!(ulList && fn_bInImage(ulList) && fn_bOnce(eVisitSuperObjectList, ulList)))
        return;
    fn_ulPointer(ulList + 4);
    ulElement = fn_ulPointer(ulList);
    while (ulElement && fn_bOnce(eVisitSuperObjectListElement, ulElement))
    {
        fn_ulPointer(ulElement);
        fn_ulPointer(ulElement + 8);
        fn_ulPointer(ulElement + 0xC);
        ulElement = fn_ulPointer(ulElement + 4);
    }
}

static void fn_vLevelHeaderRest(unsigned long ulHeader)
{
    unsigned long *d_ulElement;
    unsigned long ulAlways;
    unsigned long ulTypes;
    unsigned long ulElement;
    unsigned long ulPointer;
    unsigned long ulArray;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulSo;
    long lIndex;
    long lCount;

    ulAlways = fn_ulPointer(ulHeader + 4 * 18);
    for (lIndex = 19; lIndex < 37; lIndex++)
    {
        /* 23 and 24 counts, 31, 33-35 no pointers */
        if (lIndex != 23 && lIndex != 24 && lIndex != 31 && lIndex != 33 && lIndex != 34 && lIndex != 35)
            fn_ulPointer(ulHeader + 4 * lIndex);
    }
    if (ulAlways && fn_bOnce(eVisitAlways, ulAlways))
        fn_vAlways(ulAlways);
    fn_vFixCharacters(ulHeader, ulAlways);
    /* dword 20: the object-type name lists (families, models, actors): three double lists
       (head, tail, count); elements next, prev, father, name, index */
    ulTypes = fn_ulDCRead32(ulHeader + 4 * 20);
    if (ulTypes && fn_bInImage(ulTypes) && fn_bOnce(eVisitObjectTypes, ulTypes))
    {
        for (lIndex = 0; lIndex < 3; lIndex++)
        {
            fn_ulPointer(ulTypes + 12 * lIndex + 4);
            ulElement = fn_ulPointer(ulTypes + 12 * lIndex);
            while (ulElement && fn_bOnce(eVisitObjectType, ulElement))
            {
                fn_ulPointer(ulElement + 4);
                fn_ulPointer(ulElement + 8);
                fn_ulPointer(ulElement + 0xC);
                ulElement = fn_ulPointer(ulElement);
            }
        }
    }
    /* dword 26: a pointer the console's reader keeps (a super-object at +0) */
    ulPointer = fn_ulPointer(ulHeader + 4 * 26);
    if (ulPointer && fn_bOnce(eVisitHeader26, ulPointer))
    {
        ulSo = fn_ulPointer(ulPointer);
        if (ulSo)
            fn_vSuperObject(ulSo, 0);
    }
    /* dwords 27 and 29: double lists of super-objects */
    fn_vSuperObjectList(fn_ulDCRead32(ulHeader + 4 * 27));
    fn_vSuperObjectList(fn_ulDCRead32(ulHeader + 4 * 29));
    /* dword 28: the families (head, tail), from the tail */
    ulPointer = fn_ulDCRead32(ulHeader + 4 * 28);
    if (ulPointer && fn_bOnce(eVisitFamilies, ulPointer))
    {
        fn_ulPointer(ulPointer);
        lCount = fn_lPrevChain(fn_ulPointer(ulPointer + 4), &d_ulElement);
        for (lIndex = 0; lIndex < lCount; lIndex++)
            fn_vFamily(d_ulElement[lIndex]);
        free(d_ulElement);
    }
    /* dwords 35 and 36: the texture list */
    ulArray = fn_ulDCRead32(ulHeader + 4 * 36);
    ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulHeader + 4 * 35), 4096) : 0;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_vTextureInfo(fn_ulPointer(ulArray + 4 * ulIndex));
    /* the header itself, a dword, then the demo lists (array, count): game materials, and
       super-objects (0x2C-byte entries, super-object at +0) read by the demo playback */
    fn_ulPointer(ulHeader + 4 * 37);
    ulPointer = fn_ulPointer(ulHeader + 4 * 39);
    if (ulPointer && fn_bOnce(eVisitDemoGameMaterials, ulPointer))
    {
        ulArray = fn_ulPointer(ulPointer);
        ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulPointer + 4), 4096) : 0;
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
            fn_ulPointer(ulArray + 4 * ulIndex);
    }
    ulPointer = fn_ulPointer(ulHeader + 4 * 40);
    if (ulPointer && fn_bOnce(eVisitDemoSuperObjects, ulPointer))
    {
        ulArray = fn_ulPointer(ulPointer);
        ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulPointer + 4), 4096) : 0;
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        {
            ulSo = fn_ulPointer(ulArray + 0x2C * ulIndex);
            if (ulSo)
                fn_vSuperObject(ulSo, 0);
        }
    }
}

/*----------------------------------------------------------------------------------------*/
/* the fix header                                                                          */
/*----------------------------------------------------------------------------------------*/

/* a text table: (texts, ..., count word at +6) */
static void fn_vTexts(unsigned long ulTable)
{
    unsigned long ulTexts = fn_ulPointer(ulTable);
    unsigned long ulCount = ulTexts ? fn_ulMin(fn_uwDCRead16(ulTable + 6), 4096) : 0;
    unsigned long ulIndex;

    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_ulPointer(ulTexts + 4 * ulIndex);
}

static void fn_vFixHeader(unsigned long ulHeader)
{
    unsigned long ulLocalisation;
    unsigned long ulInput;
    unsigned long ulLanguages;
    unsigned long ulMisc;
    unsigned long ulEntries;
    unsigned long ulArray;
    unsigned long ulCount;
    unsigned long ulIndex;
    unsigned long ulGeo;
    long lIndex;

    /* 5 localisation, 6 input structure, then pointers */
    ulLocalisation = fn_ulPointer(ulHeader + 4 * 5);
    ulInput = fn_ulPointer(ulHeader + 4 * 6);
    for (lIndex = 7; lIndex < 19; lIndex++)
        fn_ulPointer(ulHeader + 4 * lIndex);
    fn_ulPointer(ulHeader + 4 * 29);
    fn_ulPointer(ulHeader + 4 * 30);
    fn_ulPointer(ulHeader + 4 * 31);
    fn_ulPointer(ulHeader + 4 * 35);
    fn_ulPointer(ulHeader + 4 * 38);
    /* localisation: language count byte at +4, languages (8 bytes each: a text table),
       the misc table; the texts are in the text image */
    if (ulLocalisation && fn_bOnce(eVisitLocalisation, ulLocalisation))
    {
        ulLanguages = fn_ulPointer(ulLocalisation + 8);
        ulMisc = fn_ulPointer(ulLocalisation + 12);
        ulCount = ulLanguages ? fn_ulMin(fn_ucDCRead8(ulLocalisation + 4), 8) : 0;
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
            fn_vTexts(ulLanguages + 8 * ulIndex);
        if (ulMisc)
            fn_vTexts(ulMisc);
    }
    /* the Dreamcast input structure: entry action count at 0x278, entry actions (0x1C bytes:
       keyword count, keywords, name, second name, data) */
    if (ulInput && fn_bOnce(eVisitInput, ulInput))
    {
        ulEntries = fn_ulPointer(ulInput + 0x27C);
        fn_ulPointer(ulInput + 0x284);
        ulCount = ulEntries ? fn_ulMin(fn_ulDCRead32(ulInput + 0x278), 256) : 0;
        for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        {
            fn_ulPointer(ulEntries + 0x1C * ulIndex + 4);
            fn_ulPointer(ulEntries + 0x1C * ulIndex + 8);
            fn_ulPointer(ulEntries + 0x1C * ulIndex + 0xC);
        }
    }
    /* 0 the text image: the language's text table at its start, dword 2 its count (the
       console builds the language from both, the localisation's array is 0 in the data) */
    ulArray = fn_ulPointer(ulHeader);
    ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulHeader + 4 * 2), 4096) : 0;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_ulPointer(ulArray + 4 * ulIndex);
    /* 4 the header itself, 43 a perso, 49 a table of 16-bit pairs, 7 a table of 42 entry
       actions, 47 a geometric object; 41 and 48 point below the fix image (a run-time buffer
       of the console, not in the data) and are no slots */
    fn_ulPointer(ulHeader + 4 * 4);
    fn_ulPointer(ulHeader + 4 * 43);
    fn_ulPointer(ulHeader + 4 * 49);
    ulArray = fn_ulPointer(ulHeader + 4 * 7);
    for (ulIndex = 0; ulArray && ulIndex < 42; ulIndex++)
        fn_ulPointer(ulArray + 4 * ulIndex);
    ulGeo = fn_ulPointer(ulHeader + 4 * 47);
    if (ulGeo)
        fn_vGeometric(ulGeo);
    /* 37 and 38: the texture list */
    ulArray = fn_ulDCRead32(ulHeader + 4 * 38);
    ulCount = ulArray ? fn_ulMin(fn_ulDCRead32(ulHeader + 4 * 37), 4096) : 0;
    for (ulIndex = 0; ulIndex < ulCount; ulIndex++)
        fn_vTextureInfo(fn_ulPointer(ulArray + 4 * ulIndex));
}

/*----------------------------------------------------------------------------------------*/

static int fn_iCompareVisits(const void *p_vA, const void *p_vB)
{
    const GAM_tdstDCVisit *p_stA = (const GAM_tdstDCVisit *)p_vA;
    const GAM_tdstDCVisit *p_stB = (const GAM_tdstDCVisit *)p_vB;

    if (p_stA->ulKind != p_stB->ulKind)
        return p_stA->ulKind < p_stB->ulKind ? -1 : 1;
    if (p_stA->ulAddress != p_stB->ulAddress)
        return p_stA->ulAddress < p_stB->ulAddress ? -1 : 1;
    return 0;
}

unsigned char fn_bDCWalk(GAM_tdstDCWalkResult *p_stResult)
{
    unsigned long ulFix = GAM_g_a_stDCImage[GAM_C_lDCFix].ulBase;
    unsigned long ulLevel = GAM_g_a_stDCImage[GAM_C_lDCLevel].ulBase;
    unsigned long ulSo;
    long lIndex;

    fn_vDCWalkFree();
    memset(&gs_stResult, 0, sizeof(gs_stResult));
    gs_bNoMemory = 0;

    fn_vFixHeader(ulFix);
    /* level header: 0-9 the animation bank (index data, no pointers inside), 10 the level's
       animation events, 12-16 and 18 pointers, 13-16 the worlds (actual, dynamic, inactive
       dynamic, father sector) */
    for (lIndex = 0; lIndex < 11; lIndex++)
        fn_ulPointer(ulLevel + 4 * lIndex);
    for (lIndex = 12; lIndex <= 18; lIndex++)
    {
        if (lIndex != 17)
            fn_ulPointer(ulLevel + 4 * lIndex);
    }
    for (lIndex = 13; lIndex <= 16; lIndex++)
    {
        ulSo = fn_ulDCRead32(ulLevel + 4 * lIndex);
        if (ulSo)
            fn_vSuperObject(ulSo, 0);
    }
    fn_vLevelHeaderRest(ulLevel);

    /* keep the visits for the conversions, sorted by kind and address */
    if (gs_d_stVisit != NULL)
    {
        unsigned long ulFrom;
        unsigned long ulTo = 0;

        for (ulFrom = 0; ulFrom < gs_ulVisitSize; ulFrom++)
        {
            if (gs_d_stVisit[ulFrom].ulKind != eVisitNone)
                gs_d_stVisit[ulTo++] = gs_d_stVisit[ulFrom];
        }
        qsort(gs_d_stVisit, ulTo, sizeof(GAM_tdstDCVisit), fn_iCompareVisits);
    }
    *p_stResult = gs_stResult;
    return (unsigned char)!gs_bNoMemory;
}

unsigned long fn_ulDCWalkVisits(GAM_tdeDCVisit eKind, GAM_tdstDCVisit **pp_stFirst)
{
    unsigned long ulLow = 0;
    unsigned long ulHigh = gs_ulVisitCount;
    unsigned long ulMiddle;
    unsigned long ulEnd;

    while (ulLow < ulHigh)
    {
        ulMiddle = (ulLow + ulHigh) / 2;
        if (gs_d_stVisit[ulMiddle].ulKind < (unsigned long)eKind)
            ulLow = ulMiddle + 1;
        else
            ulHigh = ulMiddle;
    }
    for (ulEnd = ulLow; ulEnd < gs_ulVisitCount && gs_d_stVisit[ulEnd].ulKind == (unsigned long)eKind; ulEnd++)
        ;
    *pp_stFirst = gs_d_stVisit + ulLow;
    return ulEnd - ulLow;
}

void fn_vDCWalkFree(void)
{
    free(gs_d_stVisit);
    gs_d_stVisit = NULL;
    gs_ulVisitSize = 0;
    gs_ulVisitCount = 0;
}

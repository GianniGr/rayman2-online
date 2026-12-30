/*
 =======================================================================================
  Name        : DCWalk.h
  Description : Dreamcast levels: the walk over the fix and level structures that finds
                every pointer slot (RAYMAN2_DREAMCAST_LEVELS, GAM/Specif/DCWalk.c)
 =======================================================================================
 */
#ifndef __DCWALK_H__
#define __DCWALK_H__

/* structure kinds, each visited once per address (the walk's record, read by the conversions) */
typedef enum GAM_tdeDCVisit_
{
    eVisitNone = 0,
    eVisitSuperObject, eVisitIpo, eVisitSector, eVisitRadiosity, eVisitGraph, eVisitGraphNode,
    eVisitWaypoint, eVisitArcList, eVisitArc, eVisitAnim3d, eVisitPerso, eVisitCineInfo,
    eVisitCineInfoInternal, eVisitMicro, eVisitDynam, eVisitDynamics, eVisitCollSet,
    eVisitZdxList, eVisitActivation, eVisitZoneList, eVisitMsWay, eVisitMsLight, eVisitSectInfo,
    eVisitSectorNode, eVisitStdGame, eVisitBrain, eVisit3dData, eVisitFamily, eVisitState,
    eVisitObjectList, eVisitPhysical, eVisitCollideSet, eVisitVisualSet, eVisitGeometric,
    eVisitTriangles, eVisitSprites, eVisitCollideGeo, eVisitCollideElement, eVisitOctree,
    eVisitOctreeNode, eVisitEdgeMaterials, eVisitGeometricMaterials, eVisitCollideMaterials,
    eVisitGameMaterial, eVisitVisualMaterial, eVisitAnimTexture, eVisitMind, eVisitIntelligence,
    eVisitActionTable, eVisitDsgMem, eVisitAIModel, eVisitBehaviours, eVisitDsgVar, eVisitMacros,
    eVisitBehaviour, eVisitNodes, eVisitMacro, eVisitAlways, eVisitObjectTypes, eVisitObjectType,
    eVisitHeader26, eVisitSuperObjectList, eVisitSuperObjectListElement, eVisitFamilies,
    eVisitDemoGameMaterials, eVisitDemoSuperObjects, eVisitLocalisation, eVisitInput,
    eVisitBehaviourArray, eVisitStateArray, eVisitTransitionArray, eVisitProhibitArray,
    eVisitObjectListArray, eVisitObjectTable, eVisitMatrix, eVisitDynamicsAdvanced,
    eVisitDynamicsComplex, eVisitLight, eVisitAnimEvents,
    eVisitFixCharacter,     /* an entry of the level's fix character table; count: its size */
    eVisitZdxArray, eVisitActivationArray, eVisitZoneIndexArray,
    /* a sector's static lists (arrays): static lights, sectors in graphic, collision,
       activity and sound interaction, sound events */
    eVisitStaticLights, eVisitGraphicInteraction, eVisitCollisionInteraction,
    eVisitActivityInteraction, eVisitSoundInteraction, eVisitSoundEvent,
    eVisitTextureInfo,      /* a texture's information (28 bytes, no pointer fields) */
    eVisitNbKinds
} GAM_tdeDCVisit;

typedef struct GAM_tdstDCVisit_
{
    unsigned long ulAddress;    /* console address of the structure */
    unsigned long ulKind;       /* GAM_tdeDCVisit */
    unsigned long ulCount;      /* elements of an array kind (script nodes, behaviours, the
                                   family's static lists, animation events), else 0 */
    unsigned long ulOwner;      /* the family of an animation's events, else 0 */
} GAM_tdstDCVisit;

typedef struct GAM_tdstDCWalkResult_
{
    unsigned long ulSlots;      /* pointer slots marked */
    unsigned long ulAnomalies;  /* pointer fields whose value is in no image (0 for known data) */
    unsigned long ulUnaligned;  /* pointer fields not on a dword of an image (0 for known data) */
} GAM_tdstDCWalkResult;

/* Walks the fix and the level header of the images loaded by fn_bDCLoadImages and marks
   every pointer slot reached (fn_bDCMarkSlot). Returns 0 when memory ran out. */
extern unsigned char fn_bDCWalk(GAM_tdstDCWalkResult *p_stResult);

/* After fn_bDCWalk: the structures of one kind it visited, sorted by address; returns their
   count. Valid until fn_vDCWalkFree or the next walk. */
extern unsigned long fn_ulDCWalkVisits(GAM_tdeDCVisit eKind, GAM_tdstDCVisit **pp_stFirst);
extern void fn_vDCWalkFree(void);

#endif /* __DCWALK_H__ */

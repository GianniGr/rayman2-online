/*
 =======================================================================================
  Name        : WideLoad.h
  Description : level loading for targets with wide pointers: the roots of the fix and level
                structures, read from the .gpt streams (RAYMAN2_WIDE_LEVELS, GAM/Specif/WideLoad.c)
 =======================================================================================
 */
#ifndef __WIDELOAD_H__
#define __WIDELOAD_H__

#include "MMG/SNA_wide.h"

/* What a .gpt pointer is, in the engine's order of reading (GAM/Initeng.c) */
typedef enum GAM_tdeWideRoot_
{
    eWideRootNone = 0,
    /* Fix.gpt */
    eWideRootIdentityMatrix,
    eWideRootMatrixStack,           /* index: element */
    eWideRootMatrixCount,
    eWideRootCollisionGeoObj,
    eWideRootStaticCollisionGeoObj,
    eWideRootFixBlock,              /* the 0xAC-byte block (engine monitored entry first); index: dword */
    eWideRootKeyAndPadDefine,
    eWideRootInputStructure,        /* index: dword */
    eWideRootEntryElementArray,
    eWideRootFontGeneral,           /* index: dword */
    eWideRootAnimStack,             /* index: the order of the reads (p_stA3dGENERAL first) */
    /* the level's .gpt */
    eWideRootFixObject,             /* index: element of the fix object table */
    eWideRootFixObjectSuperObject,  /* index: element */
    eWideRootFixObjectMatrix,       /* the matrix in its 3D data; index: element * 0x100 + dword */
    eWideRootFixObjectLink,         /* the super-object's fields 0xC, 0x38, 5, 6, 7; index: element * 0x100 + field */
    eWideRootActualWorld,
    eWideRootDynamicWorld,
    eWideRootInactiveDynamicWorld,
    eWideRootFatherSector,
    eWideRootMapLinkPosList,
    eWideRootAlways,                /* index: dword */
    eWideRootAlwaysModelFirst,
    eWideRootAlwaysModelLast,
    eWideRootFixLink,               /* the four fix links after the always models; index: order */
    eWideRootObjectTypes,           /* index: dword */
    eWideRootEngineStructure,       /* index: dword */
    eWideRootLight,
    eWideRootMainCharacter,
    eWideRootCharacterLaunchingSoundEvents,
    eWideRootShadowVisualMaterial,
    eWideRootShadowGameMaterialInit,
    eWideRootShadowGameMaterial,
    eWideRootShadowTexture,
    eWideRootTaggedFacesTable,
    eWideRootShadowGeoObject,         /* index: element * 2 (+1: the geometric object) */
    eWideRootUnused,
    eWideRootAnimEvent,             /* the level's animation events; index: dword */
    eWideRootAlphabet,
    eWideRootMagicMirrorObject,     /* the geometric object GLI_fn_vDisplayMenuBackground draws */
    eWideRootMapMusic,
    eWideRootNbKinds
} GAM_tdeWideRoot;

typedef struct GAM_tdstWideRoot_
{
    unsigned long      ulKind;      /* GAM_tdeWideRoot */
    unsigned long      ulIndex;
    SNA_tdxWideAddress xAddress;
} GAM_tdstWideRoot;

/* After the engine's own reads (GAM/Initeng.c): the fix's or the level's .sna images kept
   (SNA_fn_bWideLoadFile), and the .gpt stream read again in the engine's order; each pointer
   becomes a root. The load key must be the one of the engine's read. */
extern unsigned char GAM_fn_bWideLoadFixRoots(char *_szGptFile);
extern unsigned char GAM_fn_bWideLoadLevelRoots(char *_szGptFile);
/* the roots of the fix and of the current level; valid until the next level's */
extern unsigned long GAM_fn_ulWideRoots(GAM_tdstWideRoot **_pp_stFirst);
/* the long a .gpt stream held at a root kind and index, pointer or not (0: not read) */
extern unsigned char GAM_fn_bWideValue(GAM_tdeWideRoot _eKind, unsigned long _ulIndex, unsigned long *_p_ulValue);
/* the fix's animation stack infos (tdstStacks), as its .gpt holds them */
extern const unsigned char *GAM_fn_p_ucWideFixStacks(void);
/* the level's: its stack infos, the level's part of each stack but the events (raw, from the
   stack's reset position), the count of fix objects */
extern const unsigned char *GAM_fn_p_ucWideLevelStacks(void);
extern const unsigned char *GAM_fn_p_ucWideLevelStackData(unsigned long _ulStack);
extern unsigned long GAM_fn_ulWideNbFixObjects(void);
/* the coverage check: one line per block and the .gpt counts, appended to the file named by
   R2_WIDE_REPORT (nothing when it is unset) */
extern void GAM_fn_vWideReport(const char *_szLevel);

/*----------------------------------------------------------------------------------------*/
/* The per-module loaders (the original engine's console loaders: fn_h_LoadSuperObject,      */
/* fn_p_stLoadCharacter, ...): each builds the native object from a source address, once     */
/* (memo by address and kind), fills it field by field and loads what it points to through   */
/* the loader of that kind. A pointer field whose kind has no loader yet stays NULL           */
/* ("deferred"; the check counts it, the coverage report shows its slot unreached).          */
/*----------------------------------------------------------------------------------------*/

/* the memo's kinds */
typedef enum GAM_tdeWideKind_
{
    eWideKindNone = 0,
    eWideKindSuperObject,       /* HIE_tdstSuperObject */
    eWideKindMatrix,            /* POS_tdstCompletePosition */
    eWideKindCharacter,         /* tdstEngineObject (the perso) */
    eWideKindStandardGame,      /* tdstStandardGame */
    eWideKind3dData,            /* tdst3dData */
    eWideKindBrain,             /* struct tdstBrain_ */
    eWideKindMind,              /* AI_tdstMind */
    eWideKindAIModel,           /* AI_tdstAIModel */
    eWideKindScriptAI,          /* tdstScriptAI */
    eWideKindComport,           /* tdstComport: one element of a script AI's array */
    eWideKindTree,              /* tdstTreeInterpret: a rule, a schedule, a macro's tree */
    eWideKindNode,              /* tdstNodeInterpret: one element of a tree's node list */
    eWideKindMacro,             /* tdstMacro */
    eWideKindIntelligence,      /* tdstIntelligence (intelligence or reflex) */
    eWideKindActionTable,       /* tdstActionTable */
    eWideKindActionEntry,       /* tdstActionTableEntry: one element of a table's array */
    eWideKindDsgVar,            /* tdstDsgVar: a model's designer variables */
    eWideKindDsgMem,            /* tdstDsgMem: a mind's designer variable memory */
    eWideKindDsgBuffer,         /* a designer variable buffer (default, initial, current): checked by its owner */
    eWideKindFamily,            /* tdstFamily */
    eWideKindState,             /* tdstState */
    eWideKindTransition,        /* tdstTransition */
    eWideKindProhibit,          /* tdstProhibit */
    eWideKindObjectsTable,      /* tdstObjectsTablesList */
    eWideKindObjectsTableElement, /* tdstObjectsTableElement: one element of a table's array */
    eWideKindEventInTable,      /* tdstEventInTable: an objects table's event */
    eWideKindVector,            /* MTH3D_tdstVector: an objects table element's custom zoom */
    eWideKindBoundingSphere,    /* GEO_tdstBoundingSphere: a family's or a super-object's bounding volume */
    eWideKindParallelBox,       /* GEO_tdstParallelBox: a super-object's bounding volume */
    eWideKindMecIdCard,         /* DNM_tdstMecBaseIdCard or DNM_tdstMecCameraIdCard, by its identity */
    eWideKindGameMaterial,      /* GMT_tdstGameMaterial */
    eWideKindCollideMaterial,   /* GMT_tdstCollideMaterial: a game material's */
    eWideKindMecMatCharacteristics, /* DNM_tdstMecMatCharacteristics: a game material's mechanics material */
    eWideKindAnim,              /* tdstAnim3d: a state's animation (its events checked with it) */
    eWideKindPhysicalObject,    /* PO_tdstPhysicalObject */
    eWideKindInstanciatedPhysicalObject, /* IPO_tdstInstanciatedPhysicalObject */
    eWideKindRLI,               /* ISI_tdstRLI: a received light intensity */
    eWideKindLODRLI,            /* ISI_tdstLODRLI: an RLI's LOD entries, checked by the RLI */
    eWideKindVertexColor,       /* ISI_tdstColor: a LOD entry's colours, checked by the RLI */
    eWideKindVisualSet,         /* GEO_tdstVisualSet */
    eWideKindCollideSet,        /* tdstPhysicalCollSet */
    eWideKindGeometricObject,   /* GEO_tdstGeometricObject */
    eWideKindElementIndexedTriangles, /* GEO_tdstElementIndexedTriangles */
    eWideKindElementSprites,    /* GEO_tdstElementSprite */
    eWideKindSprite,            /* GEO_tdstSprite: an indexed sprite's */
    eWideKindElementSpheres,    /* GEO_tdstElementSpheres */
    eWideKindElementCones,      /* GEO_tdstElementCones */
    eWideKindElementAlignedBoxes, /* GEO_tdstElementAlignedBoxes */
    eWideKindElementPoints,     /* GEO_tdstElementPoints */
    eWideKindOctree,            /* COL_tdstOctree: a geometric object's */
    eWideKindOctreeNode,        /* COL_tdstOctreeNode */
    eWideKindDynam,             /* MS_tdstDynam: a perso's mechanics */
    eWideKindDynamics,          /* DNM_tdstDynamics, at the size its end flags name */
    eWideKindReport,            /* DNM_tdstReport: a dynamics' report */
    eWideKindParsingDatas,      /* DNM_tdstParsingDatas */
    eWideKindCineinfo,          /* tdstCineinfo */
    eWideKindInternalCineinfo,  /* tdstInternalStructurCineinfo: one of a cine info's four */
    eWideKindMicro,             /* tdstMicro */
    eWideKindWay,               /* tdstMSWay */
    eWideKindCollSet,           /* tdstCollSet: a perso's collision set */
    eWideKindZdxList,           /* tdstZdxList */
    eWideKindGeoZdxElement,     /* tdstGeometricZdxList: one element of a ZDx list */
    eWideKindCsaList,           /* tdstCsaList: an activation list */
    eWideKindZoneSetEncapsulation, /* tdstZoneSetEncapsulation: one element of an activation list */
    eWideKindZoneSetList,       /* tdstZoneSetList */
    eWideKindZdxIndexElement,   /* tdstZdxIndexList: one element of a zone set list */
    eWideKindSound,             /* tdstMSSound */
    eWideKindMSLight,           /* tdstMSLight */
    eWideKindSectInfo,          /* tdstSectInfo */
    eWideKindSector,            /* SECT_tdstSector */
    eWideKindSectCharacterNode, /* SECT_tdstListOfSOCharacters: one element of a sector's character list */
    eWideKindSectStaticLight,   /* SECT_tdstListOfStaticLights */
    eWideKindSectDNMLightNode,  /* SECT_tdstListOfDNMLights */
    eWideKindSectGraphicInteraction,   /* SECT_tdstListOfSOSectorsInGraphicInteraction */
    eWideKindSectCollisionInteraction, /* SECT_tdstListOfSOSectorsInCollisionInteraction */
    eWideKindSectActivityInteraction,  /* SECT_tdstListOfSOSectorsInActivityInteraction */
    eWideKindSectSoundInteraction,     /* SECT_tdstListOfSOSectorsInSoundInteraction */
    eWideKindSectSoundEvent,    /* SCT_tdstListOfSoundEvent */
    eWideKindLight,             /* GLI_tdstLight */
    eWideKindWayPoint,          /* WP_tdstWayPoint */
    eWideKindGraph,             /* WP_tdstGraph */
    eWideKindGraphNode,         /* WP_tdstGraphNode: one element of a graph's node list */
    eWideKindListOfArc,         /* WP_tdstListOfArc */
    eWideKindArc,               /* WP_tdstWayArc: one element of an arc list */
    eWideKindString,            /* a script's string (copied, checked by its contents) */
    eWideKindVisualMaterial,    /* GLI_tdstMaterial */
    eWideKindAnimatedTextureNode, /* GLI_tdstAnimatedTextureNode: one element of a visual material's chain */
    eWideKindTexture,           /* GLI_tdstTexture */
    eWideKindEntryElement,      /* IPT_tdstEntryElement: one element of the input structure's array */
    eWideKindLanguage,          /* tdstLanguage: one element of the language array, or the common language */
    eWideKindObjectTypeElement, /* tdstObjectTypeElement: a family, model or personal type name */
    eWideKindAlwaysModel,       /* tdstAlwaysModelList: one element of the always models' list */
    eWideKindAlwaysMind,        /* a generated always's mind: a buffer until a creation fills it */
    eWideKindKeyAndPadDefine,   /* IPT_tdstKeyAndPadDefine: the key and pad name table, to its end record */
    eWideKindAlwaysActiveCharacter, /* tdstAlwaysActiveCharacter: one element of the engine structure's always-active list */
    eWideKindListOfMacro,       /* tdstListOfMacro: an AI model's macros (the macros an array of eWideKindMacro) */
    eWideKindCamera,            /* GLI_tdstCamera: the engine structure's and the viewport array's */
    eWideKindViewportArray,     /* tdstViewportManagement: the engine structure's array (CAM_Nb_Viewport) */
    eWideKindLanguageTable,     /* tdstLanguageStructure: the engine structure's table (copied) */
    eWideKindTaggedFaces,       /* COL_g_d_lTaggedFacesTable (copied) */
    eWideKindMapLinkPos,        /* GAM_tdstWideMapLinkPos: one node of the PC's map link positions */
    /* arrays, checked by their owner */
    eWideKindReals,             /* MTH_tdxReal: thresholds, points, normals, UVs, sizes (copied) */
    eWideKindIndices,           /* ACP_tdxIndex: element types, faces, edges, index lists, draw modes, element bases (copied) */
    eWideKindFaceIndexList,     /* COL_tdxFaceIndex: an octree node's face index list (copied) */
    eWideKindPointerList,       /* an array of pointers, loaded element by element */
    eWideKindIndexedSprites,    /* GEO_tdstIndexedSprite: an element's sprites */
    eWideKindIndexedSpheres,    /* GEO_tdstIndexedSphere: an element's spheres */
    eWideKindIndexedCones,      /* GEO_tdstIndexedCone: an element's cones */
    eWideKindIndexedAlignedBoxes, /* GEO_tdstIndexedAlignedBox: an element's aligned boxes */
    eWideKindKeyWordElements,   /* IPT_tdstKeyWordElement: an entry element's key words */
    eWideKindNbKinds
} GAM_tdeWideKind;

struct HIE_tdstSuperObject_;
struct POS_stCompletePosition;
struct tdstEngineObject_;
struct tdstStandardGame_;
struct tdst3dData_;
struct tdstBrain_;
struct AI_tdstMind_;

/* HIE/Specif/WideHie.c (the original's SPO/Specif/HieLoad.c) */
extern struct HIE_tdstSuperObject_ *fn_h_LoadSuperObject(SNA_tdxWideAddress _xSuperObject);
extern struct POS_stCompletePosition *fn_p_stLoadMatrix(SNA_tdxWideAddress _xMatrix);
/* a matrix from its 0x58 retail bytes, given as 22 dwords */
extern void HIE_fn_vWideMatrixFromDwords(struct POS_stCompletePosition *_p_stMatrix, const unsigned long *_a_ulDword);
/* GAM/Specif/WideLvl.c (the original's GAM/Specif/LoadLvl.c) */
extern struct tdstEngineObject_ *fn_p_stLoadCharacter(SNA_tdxWideAddress _xCharacter);
extern struct tdst3dData_ *fn_h_Load3DData(SNA_tdxWideAddress _x3dData);
extern struct tdstBrain_ *GAM_fn_p_stWideLoadBrain(SNA_tdxWideAddress _xBrain);
/* GAM/Specif/WideStdG.c (the original's GAM/Specif/u_LdStdG.c) */
extern struct tdstStandardGame_ *fn_h_LoadStandardGame(SNA_tdxWideAddress _xStandardGame);
/* the perso's parts: GAM/Specif/WideDynm.c, WideCine.c, WideMicr.c, WideWLst.c (the original's
   GAM/Specif/u_LdDynm.c, u_LdCine.c, u_LdMicr.c, u_LdWLst.c) */
struct tdstDynam_;
struct tdstMicro_;
struct tdstMSWay_;
extern struct tdstDynam_ *fn_h_LoadCharacterDyn(SNA_tdxWideAddress _xDynam);
extern void fn_vLoadCineInfo(SNA_tdxWideAddress _xCineinfo, struct tdstEngineObject_ *_p_stEngineObject);
extern struct tdstMicro_ *fn_h_LoadMicro(SNA_tdxWideAddress _xMicro);
extern struct tdstMSWay_ *fn_h_LoadCharacterWay(SNA_tdxWideAddress _xWay);
/* GAM/Specif/WideColl.c, WideZdx.c, WideAcz.c, WideSnd.c, WideLgt.c (the original's
   GAM/Specif/u_LdColl.c, u_ZdxLd.c, u_AczLd.c, u_LdSnd.c, u_LdLgt.c); the sector info in
   WideLvl.c (no console loader) */
struct tdstCollSet_;
struct tdstZdxList_;
struct tdstCsaList_;
struct tdstZoneSetList_;
struct tdstMSSound_;
struct tdstMSLight_;
struct tdstSectInfo_;
extern struct tdstCollSet_ *fn_h_LoadCharacterCollSet(SNA_tdxWideAddress _xCollSet, struct tdstEngineObject_ *p_stCharacter);
extern struct tdstZdxList_ *fn_h_LoadZdxArray(SNA_tdxWideAddress _xZdxList);
extern struct tdstCsaList_ *fn_h_LoadArrayOfZoneSet(SNA_tdxWideAddress _xCsaList, struct tdstEngineObject_ *p_stCharacter);
extern struct tdstZoneSetList_ *fn_p_stLoadActivationZone(SNA_tdxWideAddress _xZoneSetList);
extern struct tdstMSSound_ *fn_h_LoadSound(SNA_tdxWideAddress _xSound);
extern struct tdstMSLight_ *fn_h_LoadCharacterLight(SNA_tdxWideAddress _xMSLight);
extern struct tdstSectInfo_ *GAM_fn_hWideLoadSectInfo(SNA_tdxWideAddress _xSectInfo);
/* SCT/Specif/WideSct.c (the original's SCT/Specif/Sectload.c): sectors and their lists; the
   elements of the character and DNM light lists also from a perso's sector info and light */
struct SECT_tdstSector_;
struct SECT_tdstListOfSOCharacters_;
struct SECT_tdstListOfDNMLights_;
extern struct SECT_tdstSector_ *fn_h_LoadSector(SNA_tdxWideAddress _xSector);
extern struct SECT_tdstListOfSOCharacters_ *SECT_fn_hWideLoadCharacterNode(SNA_tdxWideAddress _xNode);
extern struct SECT_tdstListOfDNMLights_ *SECT_fn_hWideLoadDNMLightNode(SNA_tdxWideAddress _xNode);
/* GAM/Specif/WideFml.c (the original's GAM/Specif/LoadFml.c): families, states */
struct tdstFamilyList_;
struct tdstState_;
struct tdstObjectsTablesList_;
extern struct tdstFamilyList_ *fn_h_LoadFamily(SNA_tdxWideAddress _xFamily);
extern struct tdstState_ *fn_h_LoadState(SNA_tdxWideAddress _xState);
/* a bounding sphere, GEO_tdstBoundingSphere (the family's; a super-object's when its flags
   name a sphere): untyped as the fields that hold it */
extern void *fn_hLoadBoundingVolume(SNA_tdxWideAddress _xSphere);
/* the engine's family list from its last element (the engine structure's), brothers and
   father set as the engine sets them after its read */
extern void GAM_fn_vWideLoadFamilyList(SNA_tdxWideAddress _xLastFamily);
/* MEC/Specif/WideDnm.c (the original's MEC/Specif/DNMLoadI.c): a mechanics identity card,
   base or camera by its identity; untyped as the fields that hold it */
extern void *fn_hLoadMecIdCard(SNA_tdxWideAddress _xIdCard);
struct DNM_stMecMatCharacteristics;
extern struct DNM_stMecMatCharacteristics *fn_h_LoadMecMatCharacteristics(SNA_tdxWideAddress _xMecMat);
/* GMT/Specif/WideGmt.c (the original's GMT/Specif/GmtLoad.c, GmtZnLod.c): game materials and
   their collide materials */
struct GMT_tdstGameMaterial_;
struct GMT_tdstCollideMaterial_;
extern struct GMT_tdstGameMaterial_ *fn_h_LoadGameMaterial(SNA_tdxWideAddress _xGameMaterial);
extern struct GMT_tdstCollideMaterial_ *fn_h_LoadCollideMaterial(SNA_tdxWideAddress _xCollideMaterial);
/* GAM/Specif/WideTbl.c (the original's GAM/Specif/TBLLoad.c): objects tables */
extern struct tdstObjectsTablesList_ *fn_h_LoadObjectsTable(SNA_tdxWideAddress _xTable);
struct tdstEventInTable_;
extern struct tdstEventInTable_ *fn_p_stLoadEventInTable(SNA_tdxWideAddress _xEvent);
/* GAM/Specif/WideAni.c (the original's GAM/Specif/LoadAni.c): animations; their events in a
   native event stack, the other animation stacks the engine's as read */
struct tdstAnim3d_;
extern struct tdstAnim3d_ *fn_p_stLoadAnim(SNA_tdxWideAddress _xAnim);
/* the stacks' source addresses and sizes (the fix's .gpt): the native event stack allocated */
/* the engine's animation stacks without the relocated image (R2_WIDE_NATIVE=3, the 64-bit
   targets): allocated and filled with the fix's part (addresses in eStack order); the level's
   part of a stack (not the events: native) copied from the .gpt's bytes */
extern unsigned char GAM_fn_bWideLoadAnimStacks(const SNA_tdxWideAddress *_a_xStack);
extern void GAM_fn_vWideCopyStackPart(long _lStack, unsigned long _ulFirst, const unsigned char *_p_ucSource,
                                      unsigned long _ulCount);
extern unsigned char GAM_fn_bWideInitAnimStacks(SNA_tdxWideAddress _xAnimEvents, unsigned long _ulMaxEvents,
                                                SNA_tdxWideAddress _xMorphData, unsigned long _ulMaxMorphData);
/* the buffer for the level's events as its .gpt holds them (from the stack's reset position;
   NULL for none or no memory) */
extern unsigned long *GAM_fn_d_ulWideLevelAnimEvents(unsigned long _ulReset, unsigned long _ulCount);
/* events written and stack addresses outside the stacks (none expected), since the last call */
extern void GAM_fn_vWideAnimCounts(unsigned long *_p_ulEventsWritten, unsigned long *_p_ulOutside);
/* PO/Specif/WidePO.c (the original's PO/Specif/POLoad.c): physical objects (the visual set and
   the collide set deferred) */
struct PO_tdstPhysicalObject_;
extern struct PO_tdstPhysicalObject_ *fn_h_LoadPhysicalObject(SNA_tdxWideAddress _xPhysicalObject);
/* IPO/Specif/WideIPO.c (the original's IPO/Specif/IPOLoad.c): instantiated physical objects and
   their received light intensities (LOD entries and colours copied) */
struct IPO_tdstInstanciatedPhysicalObject_;
struct ISI_tdstRLI_;
extern struct IPO_tdstInstanciatedPhysicalObject_ *fn_h_LoadInstanciatedPhysicalObject(SNA_tdxWideAddress _xInstanciatedPhysicalObject);
struct GEO_tdstVisualSet_;
extern struct ISI_tdstRLI_ *fn_h_LoadRLI(SNA_tdxWideAddress _xRLI);
/* PO/Specif/WideVS.c, WideCS.c (the original's PO/Specif/VSLoad.c, CSLoad.c): visual sets and
   collide sets */
struct GEO_tdstVisualSet_;
struct tdstPhysicalCollSet_;
extern struct GEO_tdstVisualSet_ *fn_h_LoadVisualSet(SNA_tdxWideAddress _xVisualSet);
extern struct tdstPhysicalCollSet_ *fn_h_LoadCollideSet(SNA_tdxWideAddress _xCollideSet);
/* GLI/Specif/WideGeo.c (the original's GLI/Specif/load.c): geometric objects, their elements
   (indexed triangles, sprites, spheres, cones; the other types deferred) and sprites */
struct GEO_tdstGeometricObject_;
struct GEO_tdstSprite_;
extern struct GEO_tdstGeometricObject_ *fn_h_LoadGeometricObject(SNA_tdxWideAddress _xGeometricObject);
extern struct GEO_tdstSprite_ *fn_h_LoadSprite(SNA_tdxWideAddress _xSprite);
/* GLI/Specif/WideLight.c (the original's GLI/Specif/LgtLoad.c): a light (static, dynamic or a
   perso's) */
struct GLI_tdstLight_;
extern struct GLI_tdstLight_ *fn_p_stLoadStaticLight(SNA_tdxWideAddress _xLight);
/* GLI/Specif/WideVmt.c (the original's GLI/Specif/load.c): visual materials (their animated
   texture nodes) and textures (the bitmaps the texture loader's) */
struct GLI_tdstMaterial_;
struct GLI_tdstTexture_;
extern struct GLI_tdstMaterial_ *fn_h_LoadVisualMaterial(SNA_tdxWideAddress _xVisualMaterial);
extern struct GLI_tdstTexture_ *fn_p_stLoadTexture(SNA_tdxWideAddress _xTexture);
/* AI/Specif/WideWP.c, WideGrph.c (the original's AI/AIBase/Specif/u_LdWP.c, u_LdGrph.c): the
   waypoints and the waypoint graphs (nodes, arc lists, arcs) */
struct WP_tdstWayPoint_;
struct WP_tdstGraph_;
extern struct WP_tdstWayPoint_ *fn_h_LoadWaypoint(SNA_tdxWideAddress _xWayPoint);
extern struct WP_tdstGraph_ *fn_hLoadGraph(SNA_tdxWideAddress _xGraph);
/* IPT/Specif/WideIpt.c (the original's IPT/Specif/U_IPTScr.c): the fix's input actions, the
   entry elements of the input structure's array and their key words; an entry the array does
   not hold built alone; the key and pad name table */
struct IPT_tdstEntryElement_;
struct IPT_tdstKeyAndPadDefine_;
extern void IPT_fn_vLoadAllKeyActions(SNA_tdxWideAddress _xEntryElementArray, unsigned long _ulNbEntries);
extern struct IPT_tdstEntryElement_ *IPT_fn_hWideLoadEntryElement(SNA_tdxWideAddress _xEntry);
extern struct IPT_tdstKeyAndPadDefine_ *IPT_fn_hWideLoadKeyAndPadDefine(SNA_tdxWideAddress _xTable);
/* the font module's languages and texts, at the fix's load (FON/Specif/WideFon.c) */
/* g_stAlways, retail layout: the dwords GAM_fn_vWideLoadAlways reads (GAM/Specif/WideAlw.c) */
#define GAM_C_ulWideAlwaysMaxNumber         0
#define GAM_C_ulWideAlwaysSuperObject       4
#define GAM_C_ulWideAlwaysEngineObjectInit  5
#define GAM_C_ulWideAlwaysGenerator         6
#define GAM_C_ulWideAlwaysNbDwords          7
extern void GAM_fn_vWideLoadAlways(const unsigned long *_a_ulAlways, SNA_tdxWideAddress _xLastModel);
/* the engine structure's always-active characters, from the first element (GAM/Specif/WideAlw.c) */
extern void GAM_fn_vWideLoadAlwaysActiveCharacters(SNA_tdxWideAddress _xFirstNode);
/* arrays of objects the image holds in place: every element remembered, then filled */
extern struct tdstEngineObject_ *GAM_fn_d_stWideReserveCharacterArray(SNA_tdxWideAddress _xArray, unsigned long _ulNb);
extern void GAM_fn_vWideFillCharacterArray(struct tdstEngineObject_ *_d_stEngineObject, SNA_tdxWideAddress _xArray,
                                           unsigned long _ulNb);
/* GLI/Specif/WideCam.c, GAM/Specif/WideEng.c, COL/Specif/WideOct.c: the engine structure's
   cameras, viewport array and language table, the tagged faces table */
extern struct GLI_tdstCamera_ *GLI_fn_p_stWideLoadCamera(SNA_tdxWideAddress _xCamera);
extern struct tdstViewportManagement_ *GAM_fn_d_stWideLoadViewportArray(SNA_tdxWideAddress _xArray);
extern struct tdstLanguageStructure_ *GAM_fn_d_stWideLoadLanguageTable(SNA_tdxWideAddress _xTable, unsigned long _ulNbLanguages);
extern long *COL_fn_d_lWideLoadTaggedFacesTable(SNA_tdxWideAddress _xTable);
/* GLI/Specif/WideTex.c: the texture archive's table, in place of the engine's load (mode 3) */
extern void GLI_fn_vWideLoadTextureArchive(void);
/* a node of the PC's map link positions (GAM/GAM_levelload.c reads its three dwords) */
typedef struct GAM_tdstWideMapLinkPos_
{
    unsigned long                    ulKey;          /* entry + (sub-map << 16) */
    struct POS_stCompletePosition *p_stPosition;
    struct GAM_tdstWideMapLinkPos_   *p_stNext;
} GAM_tdstWideMapLinkPos;
extern GAM_tdstWideMapLinkPos *GAM_fn_p_stWideLoadMapLinkPosList(SNA_tdxWideAddress _xHead);
extern struct HIE_tdstSuperObject_ *HIE_fn_p_stWideReserveSuperObjectTab(SNA_tdxWideAddress _xArray, unsigned long _ulNb);
extern void HIE_fn_vWideFillSuperObjectTab(struct HIE_tdstSuperObject_ *_d_stSuperObject, SNA_tdxWideAddress _xArray,
                                           unsigned long _ulNb);
/* one list of g_stObjectTypes from its last element (GAM/Specif/WideOTyp.c) */
extern void GAM_fn_vWideLoadObjectTypeList(long _lList, SNA_tdxWideAddress _xLastElement);
extern void FON_fn_vWideLoadLanguages(SNA_tdxWideAddress _xLanguageArray, unsigned long _ulNbLanguages,
                                      SNA_tdxWideAddress _xCommonLanguage);
/* COL/Specif/WideOct.c: a geometric object's octree, copied (the console builds it at load,
   COL_fn_bCreateOctree; the PC's image holds it) */
struct COL_tdstOctree_;
extern struct COL_tdstOctree_ *COL_fn_p_stWideLoadOctree(SNA_tdxWideAddress _xOctree, long _lNbElements);
/* AI/Specif/WideRule.c (the original's AI/AIBase/Specif/u_RdRule.c): the mind, its model,
   scripts (behaviours, rules, schedules, node lists, macros), intelligence and reflex */
struct AI_tdstAIModel_;
struct tdstMacro_;
extern struct AI_tdstMind_ *fn_p_stLoadBrain(SNA_tdxWideAddress _xMind);
extern struct AI_tdstAIModel_ *fn_pstLoadAIModel(SNA_tdxWideAddress _xAIModel);
extern struct tdstMacro_ *fn_p_stLoadMacro(SNA_tdxWideAddress _xMacro);
/* the AI's own counts for the report: node parameters whose slot disagrees with the node
   type, action table parameter dwords that are slots */
extern void AI_fn_vWideCounts(unsigned long *_p_ulNodeMismatches, unsigned long *_p_ulActionSlots);
/* the model's field a designer variable memory's p_p_stDsgVar points at, from the field's
   source address (AI/Specif/WideRule.c) */
struct tdstDsgVar_;
struct tdstDsgMem_;
extern struct tdstDsgVar_ **AI_fn_p_p_stWideDsgVarField(SNA_tdxWideAddress _xField);
/* AI/Specif/WideDsg.c (the original's AI/AIBase/Specif/u_RdRule.c, u_DsgMem.c): a model's
   designer variables and a mind's memory at the native layout (docs/PLAN.md "64-bit data") */
extern struct tdstDsgVar_ *fn_pstLoadDsgVar(SNA_tdxWideAddress _xDsgVar);
extern struct tdstDsgMem_ *fn_p_stLoadDsgMem(SNA_tdxWideAddress _xDsgMem);
/* models whose zones met the 1-byte variables (none expected), since the last call */
extern unsigned long AI_fn_ulWideDsgOverflows(void);

/* Arrays without pointers, copied element by element (the images are little-endian), once per
   source address and kind (GAM/Specif/WideLoad.c): NULL for a null address; an array of no
   element is allocated still (the engine's pointer is set). */
extern float *GAM_fn_d_fWideLoadReals(SNA_tdxWideAddress _xArray, unsigned long _ulNbReals);
extern short *GAM_fn_d_wWideLoadIndices(SNA_tdxWideAddress _xArray, unsigned long _ulNbIndices);
/* a string copied to its terminator (kind eWideKindString, checked by its contents) */
extern char *GAM_fn_szWideLoadString(SNA_tdxWideAddress _xString);
extern unsigned char *GAM_fn_d_ucWideLoadBytes(SNA_tdxWideAddress _xArray, unsigned long _ulNbBytes, unsigned long _ulKind);
/* An array of pointers (kind eWideKindPointerList): the native array, its elements NULL, when
   it is new (the caller loads them); NULL when it was built before (*_ppp_vOld: that one) or
   for a null address */
extern void **GAM_fn_d_p_vWideNewPointers(SNA_tdxWideAddress _xArray, unsigned long _ulNb, void ***_ppp_vOld);

/* The level's objects from its roots (GAM/Specif/WideLoad.c, after GAM_fn_bWideLoadLevelRoots):
   the fix objects patched as the engine's .gpt read patches them, the worlds, the main
   character. */
extern void GAM_fn_vWideLoadLevel(void);
/* 1 for a fix object's super-object whose links this level's .gpt sets (it lies in the fix
   image, its brothers in the level's lists); *_p_xNextBrother: its next brother */
extern unsigned char GAM_fn_bWideFixLinks(SNA_tdxWideAddress _xSuperObject, SNA_tdxWideAddress *_p_xNextBrother);

/*----------------------------------------------------------------------------------------*/
/* The x86 check: every native object against the engine's relocated one, field by field;    */
/* pointers through the memo (the native target is the object built from the source address  */
/* of the engine's target). Runs where the native layout is the retail one.                   */
/*----------------------------------------------------------------------------------------*/
#define GAM_M_bWideRetailLayout()   (sizeof(void *) == 4 && sizeof(long) == 4)

extern void GAM_fn_vWideCheck(void);
extern void GAM_fn_vWideCheckField(unsigned char _bSame, const char *_szField);
extern unsigned char GAM_fn_bWideSamePointer(void *_p_vNative, void *_p_vEngine, unsigned long _ulKind);
extern void GAM_fn_vWideCheckDeferred(void *_p_vEngine, const char *_szField);
/* the sound event fields (SNA_fn_vWideLoadSoundEvent) against the engine's, after its .snd
   load (GAM/Initeng.c); appends the sound tables' counts to the report */
extern void GAM_fn_vWideCheckSoundEvents(void);
/* the x86 test of the native objects (R2_WIDE_NATIVE=1): the engine's globals the fix's and the
   level's .gpt filled take the native objects (GAM/Specif/WideSwap.c) */
extern unsigned char GAM_fn_ucWideNativeMode(void);
extern void GAM_fn_vWideFillFix(void);
extern void GAM_fn_vWideFillLevel(unsigned char _bFirstLevelDone);
extern void GAM_fn_vWideSwapLevel(const char *_szLevel);

#define GAM_M_vWideCheckValue(_p_N, _p_E, _Field) \
    GAM_fn_vWideCheckField((unsigned char)(memcmp(&(_p_N)->_Field, &(_p_E)->_Field, sizeof((_p_N)->_Field)) == 0), #_Field)
#define GAM_M_vWideCheckPointer(_p_N, _p_E, _Field, _eKind) \
    GAM_fn_vWideCheckField(GAM_fn_bWideSamePointer((void *)(_p_N)->_Field, (void *)(_p_E)->_Field, (unsigned long)(_eKind)), #_Field)
#define GAM_M_vWideCheckDeferred(_p_E, _Field) \
    GAM_fn_vWideCheckDeferred((void *)(_p_E)->_Field, #_Field)
/* an array field: its pointer through the memo, then _ulBytes of it byte-equal */
extern void GAM_fn_vWideCheckArray(void *_p_vNative, void *_p_vEngine, unsigned long _ulBytes, unsigned long _ulKind,
                                   const char *_szField);
#define GAM_M_vWideCheckArray(_p_N, _p_E, _Field, _ulNb, _eKind) \
    GAM_fn_vWideCheckArray((void *)(_p_N)->_Field, (void *)(_p_E)->_Field, \
                           (unsigned long)(_ulNb) * sizeof(*(_p_E)->_Field), (unsigned long)(_eKind), #_Field)
/* an array of pointers: its pointer through the memo (eWideKindPointerList), then each element
   through the memo as _ulKind */
extern void GAM_fn_vWideCheckPointers(void **_d_p_vNative, void **_d_p_vEngine, unsigned long _ulNb,
                                      unsigned long _ulKind, const char *_szField);
#define GAM_M_vWideCheckPointers(_p_N, _p_E, _Field, _ulNb, _eKind) \
    GAM_fn_vWideCheckPointers((void **)(_p_N)->_Field, (void **)(_p_E)->_Field, (unsigned long)(_ulNb), \
                              (unsigned long)(_eKind), #_Field)

/* the check of one kind: native object, engine object */
extern void HIE_fn_vWideCheckSuperObject(void *_p_vNative, void *_p_vEngine);
extern void HIE_fn_vWideCheckMatrix(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckCharacter(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheck3dData(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckBrain(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckStandardGame(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckMind(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckAIModel(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckScriptAI(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckComport(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckTree(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckNode(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckMacro(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckIntelligence(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckActionTable(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckActionEntry(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckFamily(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckState(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckTransition(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckProhibit(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckObjectsTable(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckObjectsTableElement(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckEventInTable(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckVector(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckBoundingSphere(void *_p_vNative, void *_p_vEngine);
extern void HIE_fn_vWideCheckParallelBox(void *_p_vNative, void *_p_vEngine);
extern void DNM_fn_vWideCheckMecIdCard(void *_p_vNative, void *_p_vEngine);
extern void GMT_fn_vWideCheckGameMaterial(void *_p_vNative, void *_p_vEngine);
extern void GMT_fn_vWideCheckCollideMaterial(void *_p_vNative, void *_p_vEngine);
extern void DNM_fn_vWideCheckMecMatCharacteristics(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckAnim(void *_p_vNative, void *_p_vEngine);
extern void PO_fn_vWideCheckPhysicalObject(void *_p_vNative, void *_p_vEngine);
extern void IPO_fn_vWideCheckInstanciatedPhysicalObject(void *_p_vNative, void *_p_vEngine);
extern void ISI_fn_vWideCheckRLI(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckVisualSet(void *_p_vNative, void *_p_vEngine);
extern void PCS_fn_vWideCheckCollideSet(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckGeometricObject(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckElementIndexedTriangles(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckElementSprites(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckSprite(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckElementSpheres(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckElementCones(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckElementAlignedBoxes(void *_p_vNative, void *_p_vEngine);
extern void GEO_fn_vWideCheckElementPoints(void *_p_vNative, void *_p_vEngine);
extern void COL_fn_vWideCheckOctree(void *_p_vNative, void *_p_vEngine);
extern void COL_fn_vWideCheckOctreeNode(void *_p_vNative, void *_p_vEngine);
extern void DNM_fn_vWideCheckDynam(void *_p_vNative, void *_p_vEngine);
extern void DNM_fn_vWideCheckDynamics(void *_p_vNative, void *_p_vEngine);
extern void DNM_fn_vWideCheckReport(void *_p_vNative, void *_p_vEngine);
extern void DNM_fn_vWideCheckParsingDatas(void *_p_vNative, void *_p_vEngine);
extern void CAM_fn_vWideCheckCineinfo(void *_p_vNative, void *_p_vEngine);
extern void CAM_fn_vWideCheckInternalCineinfo(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckMicro(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckWay(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckCollSet(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckZdxList(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckGeoZdxElement(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckCsaList(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckZoneSetEncapsulation(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckZoneSetList(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckZdxIndexElement(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckSound(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckMSLight(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckSectInfo(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckSector(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckCharacterNode(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckStaticLight(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckDNMLightNode(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckGraphicInteraction(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckCollisionInteraction(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckActivityInteraction(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckSoundInteraction(void *_p_vNative, void *_p_vEngine);
extern void SECT_fn_vWideCheckSoundEvent(void *_p_vNative, void *_p_vEngine);
extern void GLI_fn_vWideCheckLight(void *_p_vNative, void *_p_vEngine);
extern void GLI_fn_vWideCheckVisualMaterial(void *_p_vNative, void *_p_vEngine);
extern void GLI_fn_vWideCheckAnimatedTextureNode(void *_p_vNative, void *_p_vEngine);
extern void GLI_fn_vWideCheckTexture(void *_p_vNative, void *_p_vEngine);
extern void IPT_fn_vWideCheckEntryElement(void *_p_vNative, void *_p_vEngine);
extern void FON_fn_vWideCheckLanguage(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckObjectTypeElement(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckAlwaysModel(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckAlwaysMind(void *_p_vNative, void *_p_vEngine);
extern void IPT_fn_vWideCheckKeyAndPadDefine(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckAlwaysActiveCharacter(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckListOfMacro(void *_p_vNative, void *_p_vEngine);
extern void GLI_fn_vWideCheckCamera(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckViewportArray(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckLanguageTable(void *_p_vNative, void *_p_vEngine);
extern void COL_fn_vWideCheckTaggedFaces(void *_p_vNative, void *_p_vEngine);
extern void GAM_fn_vWideCheckMapLinkPos(void *_p_vNative, void *_p_vEngine);
extern void WP_fn_vWideCheckWayPoint(void *_p_vNative, void *_p_vEngine);
extern void WP_fn_vWideCheckGraph(void *_p_vNative, void *_p_vEngine);
extern void WP_fn_vWideCheckGraphNode(void *_p_vNative, void *_p_vEngine);
extern void WP_fn_vWideCheckListOfArc(void *_p_vNative, void *_p_vEngine);
extern void WP_fn_vWideCheckArc(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckString(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckDsgVar(void *_p_vNative, void *_p_vEngine);
extern void AI_fn_vWideCheckDsgMem(void *_p_vNative, void *_p_vEngine);

#endif /* __WIDELOAD_H__ */

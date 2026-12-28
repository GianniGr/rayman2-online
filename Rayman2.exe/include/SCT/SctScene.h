#ifndef RAYMAN2_SCT_SCTSCENE_H
#define RAYMAN2_SCT_SCTSCENE_H
/*
 =======================================================================================
  Name        : SctScene.h
  Description : The scene feed of the modern renderer (docs/PLAN.md "Modern renderer"):
                every object of the active sectors in each draw, seen or not

  The original's draw hands the driver only what passes the culling. The feed is a list
  beside it, made before the sectors are sent: the objects the draw could send, with the
  matrix they are drawn with and the driver's elements. It only reads the engine.
 =======================================================================================
 */
#ifdef RAYMAN2_MODERN

#include "SPO.h"
#include "GEO.h"
#include "POS.h"
#include "GLI/GLI_hwdrv.h"
#include "GLI/MatScene.h"

struct GLD_tdstViewportAttributes_;
struct GLI_tdstInternalGlobalValuesFor3dEngine_;

#define SCT_C_ulSceneCharacter  0x00000001ul    /* a part of an actor, else of the sector */
#define SCT_C_ulSceneLookAt     0x00000002ul    /* the draw turns it to the camera; its matrix here is not turned */
#define SCT_C_ulSceneNoPrevious 0x00000008ul    /* nothing to move from: first seen, another object under the same
                                                   superobject, or a jump; the previous values are the current ones */
#define SCT_C_ulSceneMirror     0x00000004ul    /* a mirror's surface: the original sends it with the mirror's view only */

/* An element of an object: the driver's elements it is drawn from */
typedef struct SCT_tdstSceneElement_
{
	GLI_tdxHandleToHwElement	hHwElement;		/* NULL: the driver has none (sprites, refused at load) */
	GLI_tdxHandleToHwElement	hHwEnd;			/* a morphed object's: moved towards this one by xRatio, else NULL */
	MTH_tdxReal					xRatio;
	GLI_tdxHandleToHwElement	hPreviousElement;	/* the three in the previous draw: the same vertices in the same order */
	GLI_tdxHandleToHwElement	hPreviousEnd;
	MTH_tdxReal					xPreviousRatio;
	short						wIndex;			/* its index in the geometric object */
	GLI_tdstSceneMaterial		stMaterial;		/* of triangles; sprites have none yet */
} SCT_tdstSceneElement;

/* An object. hSprObj is its stable id: the same superobject from draw to draw. The pointers
   hold until the next logic step. */
typedef struct SCT_tdstSceneObject_
{
	HIE_tdstSuperObject			*hSprObj;
	HIE_tdstSuperObject			*hOwner;		/* the actor it is a part of, NULL: scenery */
	void						*hLinkedObject;	/* what the superobject shows (an animation's channels change it) */
	GEO_tdstGeometricObject		*p_stGeo;		/* the level of detail for the camera's distance */
	unsigned long				ulFlags;		/* SCT_C_ulScene* */
	long						lFirstElement;	/* in SCT_tdstScene's d_stElement */
	long						lNbElements;
	GLI_tdstHwMatrix			stMatrix;		/* object to world, as this draw shows it */
	GLI_tdstHwMatrix			stPreviousMatrix;	/* as the previous draw showed it */
} SCT_tdstSceneObject;

typedef struct SCT_tdstScene_
{
	SCT_tdstSceneObject		*d_stObject;
	long					lNbObjects;
	long					lMaxObjects;
	SCT_tdstSceneElement	*d_stElement;
	long					lNbElements;
	long					lMaxElements;
	POS_tdstCompletePosition	stCamera;		/* world to camera */
	POS_tdstCompletePosition	stPreviousCamera;
	ACP_tdxBool				bCameraCut;			/* no previous camera: the first draw, or a cut */
} SCT_tdstScene;

/* The scene of the current draw */
const SCT_tdstScene *SCT_fn_p_stGetScene(void);

/* Makes the scene for a draw seen from _hSprObjSector; nothing while the feed is off. The feed is
   on when the environment names a report file, R2_SCENE_REPORT */
void SCT_fn_vBuildScene(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask);

/* The next scene has no previous one (the engine clock starts: a level, a death, a reinit) */
void SCT_fn_vForgetScene(void);

/* The report: what the original's draw sends is looked up in the scene. The view being sent
   (SCT_C_lSceneView*), and an object it sent (p_stGeo NULL: nothing was) */
#define SCT_C_lSceneViewNone	0
#define SCT_C_lSceneViewMirror	1
#define SCT_C_lSceneViewMain	2
extern long SCT_g_lSceneView;
void SCT_fn_vSetSceneView(long _lView);
/* Before an object is sent, and at each of its elements: after the material selection (_p_stDraw
   NULL), and with what the GPU path gives the driver */
void SCT_fn_vSceneObjectBegin(HIE_tdstSuperObject *_hSprObj);
void SCT_fn_vSceneElementSent(const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals, short _wIndex, const GLI_tdstHwDraw *_p_stDraw);
void SCT_fn_vSceneObjectSent(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObj, GEO_tdstGeometricObject *_p_stGeo);

#endif /* RAYMAN2_MODERN */
#endif /* RAYMAN2_SCT_SCTSCENE_H */

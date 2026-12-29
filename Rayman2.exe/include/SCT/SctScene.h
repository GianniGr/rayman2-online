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
#include "GLI/light_st.h"
#include "GLI/light.h"

struct GLD_tdstViewportAttributes_;
struct GLI_tdstInternalGlobalValuesFor3dEngine_;

#define SCT_C_ulSceneCharacter  0x00000001ul    /* a part of an actor, else of the sector */
#define SCT_C_ulSceneLookAt     0x00000002ul    /* the draw turns it to the camera; its matrix here is not turned */
#define SCT_C_ulSceneNoPrevious 0x00000008ul    /* nothing to move from: first seen, another object under the same
                                                   superobject, or a jump; the previous values are the current ones */
#define SCT_C_ulSceneMirror     0x00000004ul    /* a mirror's surface: the original sends it with the mirror's view only */

#define SCT_C_ulSceneWave       0x00000010ul    /* the wave effect moves its points in the camera's space (GLI_vSinusEffetOn3DVertex);
                                                   its sprites here are moved already */

#define SCT_C_ulSceneWaveColors 0x00000020ul    /* the wave effect replaces its start colours (GLI_DoSinusEffetOnRLI) */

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

#define SCT_C_ulSceneLightMoving	0x00000001ul	/* of the sectors' dynamic lists */
#define SCT_C_ulSceneLightStatic	0x00000002ul	/* of a sector's static list: in the scenery's start colours already */
#define SCT_C_ulSceneLightActors	0x00000004ul	/* a static one that lights the sector's actors */
#define SCT_C_ulSceneLightOwn		0x00000008ul	/* an actor's own, for its parts only */

/* A light of the active sectors, each once, also when it is off (b_lOnOff). The original gives each
   object only some of them: the objects' lists */
typedef struct SCT_tdstSceneLight_
{
	const GLI_tdstLight			*p_stLight;		/* its stable id */
	HIE_tdstSuperObject			*hOwner;		/* the actor whose own it is, else NULL */
	unsigned long				ulFlags;		/* SCT_C_ulSceneLight* */
} SCT_tdstSceneLight;

/* An active sector: the fog and the far plane of its scenery and actors */
typedef struct SCT_tdstSceneSector_
{
	HIE_tdstSuperObject			*hSprObj;
	ACP_tdxBool					bFog;
	tdstFogParams				stFog;
	MTH_tdxReal					xFar;			/* 0: none */
	long						lFirstMapLight;	/* the static lights its scenery's start colours are the sum of: in d_lObjectLight */
	long						lNbMapLights;
} SCT_tdstSceneSector;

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
	long						lSector;		/* in SCT_tdstScene's d_stSector */
	long						lFirstLight;	/* the lights the original gives it: in SCT_tdstScene's d_lObjectLight */
	long						lNbLights;
	const ISI_tdstColor			*d_stStartColor;	/* the colours its points start from, before the lights; NULL: 0 */
	const ISI_tdstColor			*d_stEndColor;	/* not NULL: moved towards these by xColorRatio */
	MTH_tdxReal					xColorRatio;
	long						lNbStartColors;	/* may be less than its points (SCT_fn_bGetSceneStartColors) */
} SCT_tdstSceneObject;

#define SCT_C_ulSceneFacing		0x00000001ul	/* turned to the camera: its axes are the camera's */
#define SCT_C_ulSceneParticle	0x00000002ul	/* no object's: a part of AGO/AGO.c */
#define SCT_C_ulSceneScreen		0x00000004ul	/* a tint over all of the world: its place is in percent of the screen */

/* A sprite, a rectangle in the world. Its corners, with their texture coordinates:
   centre - X + Y (1,1), centre + X + Y (0,1), centre + X - Y (0,0), centre - X - Y (1,0) */
typedef struct SCT_tdstSceneSprite_
{
	const void				*p_vId;			/* an object's: its place in the element (GEO_tdstIndexedSprite), a stable id; else NULL */
	long					lObject;		/* in SCT_tdstScene's d_stObject; its fog is the sector's. -1: none */
	unsigned long			ulFlags;		/* SCT_C_ulScene* */
	MTH3D_tdstVector		stCenter;
	MTH3D_tdstVector		stAxisX, stAxisY;	/* half its size */
	GLI_tdstSceneMaterial	stMaterial;		/* its colour: GLI_fn_uiGetSceneSpriteColor */
} SCT_tdstSceneSprite;

/* The sky of the camera's sector: a picture over the screen, moved by where the camera looks */
typedef struct SCT_tdstSceneSky_
{
	ACP_tdxBool				bSky;
	MTH_tdxReal				a2_xUV[2];		/* at the top left; one more at the bottom right */
	MTH_tdxReal				xFog;			/* how much of the picture is left by the fog's colour, 0 to 1 */
	ACP_tdxBool				bFog;
	GEO_tdstColor			stFogColor;
	GLI_tdstSceneMaterial	stMaterial;
} SCT_tdstSceneSky;

typedef struct SCT_tdstScene_
{
	SCT_tdstSceneObject		*d_stObject;
	long					lNbObjects;
	long					lMaxObjects;
	SCT_tdstSceneElement	*d_stElement;
	long					lNbElements;
	long					lMaxElements;
	SCT_tdstSceneSector		*d_stSector;
	long					lNbSectors;
	long					lMaxSectors;
	SCT_tdstSceneLight		*d_stLight;
	long					lNbLights;
	long					lMaxLights;
	long					*d_lObjectLight;	/* indices in d_stLight; a light two sectors send is there twice */
	long					lNbObjectLights;
	long					lMaxObjectLights;
	SCT_tdstSceneSprite		*d_stSprite;		/* the objects', then the particles */
	long					lNbSprites;
	long					lMaxSprites;
	SCT_tdstSceneSky		stSky;
	POS_tdstCompletePosition	stCamera;		/* world to camera */
	POS_tdstCompletePosition	stPreviousCamera;
	ACP_tdxBool				bCameraCut;			/* no previous camera: the first draw, or a cut */
	HIE_tdstSuperObject		*hMainActor;		/* the one played */
	unsigned long			ulTime;				/* the engine's, in ms: stands still in a pause */
} SCT_tdstScene;

/* The scene of the current draw */
const SCT_tdstScene *SCT_fn_p_stGetScene(void);

/* The start colour of each point of an object into _d_stColor (2500 at most); 0: it has none */
long SCT_fn_bGetSceneStartColors(const SCT_tdstSceneObject *_p_stObject, ISI_tdstColor *_d_stColor);

/* Makes the scene for a draw seen from _hSprObjSector; nothing while the feed is off. The feed is
   on with the modern renderer (GliModern/GliModern.h), and when the environment names a report file, R2_SCENE_REPORT */
void SCT_fn_vBuildScene(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObjSector, long _lDrawMask);

/* The particles and the sky are only known when they are drawn, after the sectors: the draw adds them,
   after its material selection. Axes NULL: turned to the camera */
void SCT_fn_vAddSceneParticle(const MTH3D_tdstVector *_p_stCenter, const MTH3D_tdstVector *_p_stAxisX, const MTH3D_tdstVector *_p_stAxisY,
                              MTH_tdxReal _xScaleX, MTH_tdxReal _xScaleY, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals);
/* A tint: from _p_stMin to _p_stMax, in percent of the screen, _xAlpha 0 to 255 */
void SCT_fn_vAddSceneTint(const MTH3D_tdstVector *_p_stMin, const MTH3D_tdstVector *_p_stMax, MTH_tdxReal _xAlpha,
                          const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals);
void SCT_fn_vSetSceneSky(MTH_tdxReal _xU, MTH_tdxReal _xV, MTH_tdxReal _xFog, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals);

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
/* Before a sprite is sent, with its corners on the screen; _p_vId NULL: the particle added last */
struct GLI_tdstAligned2DVector_;
void SCT_fn_vSceneSpriteSent(const void *_p_vId, const struct GLI_tdstAligned2DVector_ *_a4_stCorner, const struct GLI_tdstInternalGlobalValuesFor3dEngine_ *_p_stGlobals);
void SCT_fn_vSceneObjectSent(struct GLD_tdstViewportAttributes_ *_p_stVpt, HIE_tdstSuperObject *_hSprObj, GEO_tdstGeometricObject *_p_stGeo);

#endif /* RAYMAN2_MODERN */
#endif /* RAYMAN2_SCT_SCTSCENE_H */

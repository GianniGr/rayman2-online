/*
 =======================================================================================
  Name        : HieBlend.c
  Description : The display between two logic steps

  The logic runs at a fixed step and the display at its own rate, one step behind: each
  draw shows the world between the previous step and the current one. At the start of
  every step the local matrices of the dynamic world (actors, platforms, the channels of
  their animations) and the camera are kept. While the main view is sent, the camera
  matrix stack holds two stacks: the one the vertices are drawn with (the blended camera
  times the blended local matrices) and the step's one, computed as the original does,
  which the culling reads. The viewport's camera holds the blended camera matrix while the
  main view is sent, so what the draw places from it (objects turned towards the camera,
  particles, sprites, lights, distances) sees the camera drawn; the culling reads the
  step's camera (HIE_fn_p_stGetStepViewCameraMatrix). So the culling, and the visibility
  the logic reads from it, stay those of the step; no logic value ever sees a blended
  matrix, and the camera is the step's again when the send ends.
 =======================================================================================
 */

#include <stddef.h>
#include <string.h>
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "POS.h"
#include "GLD/GLD_Pub.h"
#include "GLI/Vpt3D.h"
#include "GAM/Actions/StdGame.h"

/* The local matrices kept per step: a power of two, twice the superobjects of the dynamic world
   (the actors and the anim player's 512 channels) */
#define HIE_C_lMaxBlendMatrix       2048
#define HIE_M_lBlendIndex(_hSprObj) ((long)(((size_t)(_hSprObj) >> 4) & (HIE_C_lMaxBlendMatrix - 1)))

/* Jumps, drawn whole (measured over the 75 parts of the regression run: steady motion of actors
   and camera stays under 4 per step, teleports and camera cuts go from 4 to above 64). A move
   above 4 is a jump; a turn of the camera above about 45 degrees in one step is a cut (trace
   below 1 + 2 cos 45); an actor's turn above 120 degrees is taken whole by the blend itself. */
#define HIE_C_xBlendMaxSqrMove      MTH_M_xFloatToReal(16.0f)
#define HIE_C_xBlendCameraMinTrace  MTH_M_xFloatToReal(2.4f)
#define HIE_C_xBlendActorMinTrace   MTH_C_ZERO

typedef struct HIE_tdstBlendMatrix_
{
    HIE_tdstSuperObject      *hSprObj;
    HIE_tdstSuperObject      *hFather;       /* a superobject that changed father is not blended */
    unsigned long             ulStep;        /* the step the entry was kept in */
    POS_tdstCompletePosition  stPrevMatrix;  /* its local matrix before that step */
    unsigned long             ulDrawn;       /* the draw stDrawnMatrix was given for */
    POS_tdstCompletePosition  stDrawnMatrix; /* the local matrix that draw shows (an animation
                                                channel between two frames), else blended */
} HIE_tdstBlendMatrix;

static HIE_tdstBlendMatrix      HIE_gs_a_stBlendMatrix[HIE_C_lMaxBlendMatrix];
static unsigned long            HIE_gs_ulBlendStep = 0;
static ACP_tdxBool              HIE_gs_bBlendStepDone = FALSE;
static ACP_tdxBool              HIE_gs_bBlendRestart = TRUE;    /* the clock was started */
static ACP_tdxBool              HIE_gs_bBlendOn = TRUE;         /* HIE_fn_vSetBlendOn */

static POS_tdstCompletePosition HIE_gs_stPrevCameraMatrix;     /* the camera before the step */
static POS_tdstCompletePosition HIE_gs_stStepCameraMatrix;     /* the camera after it */
static POS_tdstCompletePosition HIE_gs_stBlendedCameraMatrix;
static MTH_tdxReal              HIE_gs_xBlendFactor = MTH_C_ONE;
static ACP_tdxBool              HIE_gs_bBlendActive = FALSE;
static unsigned long            HIE_gs_ulBlendDraw = 0;         /* counts the blended draws */
static POS_tdstCompletePosition *HIE_gs_p_stBlendedViewCamera = NULL;  /* the camera holding the blend */

/* The step's camera matrix stack, beside HIE_g_a_stCameraMatrixStack while it is blended */
static POS_tdstCompletePosition HIE_gs_a_stStepCameraMatrixStack[HIE_C_lMaxMatrixInStack + 1];
static ACP_tdxBool              HIE_gs_bCameraStackBlended = FALSE;

extern POS_tdstCompletePosition *g_p_stCurrentInCamCoordsMatrix;

/* The viewport's camera matrix, NULL before the viewport was first requested for a draw */
static POS_tdstCompletePosition *HIE_fn_p_stGetViewportCameraMatrix(struct GLD_tdstViewportAttributes_ *_hVpt)
{
    GLI_tdstSpecificAttributesFor3D *p_st3D = (GLI_tdstSpecificAttributesFor3D *)_hVpt->p_vSpecificToXD;

    if (p_st3D == NULL || p_st3D->p_stCam == NULL)
        return NULL;
    return &p_st3D->p_stCam->stMatrix;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Keeps the local matrix of a superobject for this step
 ----------------------------------------------------------------------------------------
 */
static void HIE_fn_vStoreBlendMatrix(HIE_tdstSuperObject *_hSprObj, HIE_tdstSuperObject *_hFather)
{
    HIE_tdstBlendMatrix *p_stEntry;
    long lIndex, lCount;

    lIndex = HIE_M_lBlendIndex(_hSprObj);
    for (lCount = 0; lCount < HIE_C_lMaxBlendMatrix; lCount++)
    {
        p_stEntry = &HIE_gs_a_stBlendMatrix[lIndex];
        if (p_stEntry->ulStep != HIE_gs_ulBlendStep)
        {
            p_stEntry->hSprObj = _hSprObj;
            p_stEntry->hFather = _hFather;
            p_stEntry->ulStep  = HIE_gs_ulBlendStep;
            p_stEntry->ulDrawn = 0;
            POS_fn_vCopyMatrix(&p_stEntry->stPrevMatrix, (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix);
            return;
        }
        lIndex = (lIndex + 1) & (HIE_C_lMaxBlendMatrix - 1);
    }
    /* table full: the superobject is drawn on the step */
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The local matrix kept for a superobject in this step, NULL when it has
                  none or changed father since
 ----------------------------------------------------------------------------------------
 */
static HIE_tdstBlendMatrix *HIE_fn_p_stFindBlendMatrix(HIE_tdstSuperObject *_hSprObj)
{
    HIE_tdstBlendMatrix *p_stEntry;
    long lIndex, lCount;

    lIndex = HIE_M_lBlendIndex(_hSprObj);
    for (lCount = 0; lCount < HIE_C_lMaxBlendMatrix; lCount++)
    {
        p_stEntry = &HIE_gs_a_stBlendMatrix[lIndex];
        if (p_stEntry->ulStep != HIE_gs_ulBlendStep)
            return NULL;
        if (p_stEntry->hSprObj == _hSprObj)
            return (p_stEntry->hFather == HIE_M_hGetSuperObjectFather(_hSprObj)) ? p_stEntry : NULL;
        lIndex = (lIndex + 1) & (HIE_C_lMaxBlendMatrix - 1);
    }
    return NULL;
}

static void HIE_fn_vSnapshotChildren(HIE_tdstSuperObject *_hFather)
{
    HIE_tdstSuperObject *hChild;
    ACP_tdxIndex i;

    HIE_M_ForEachChildOf(_hFather, hChild, i)
    {
        if (hChild->hLocalMatrix != NULL)
            HIE_fn_vStoreBlendMatrix(hChild, _hFather);
        HIE_fn_vSnapshotChildren(hChild);
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : At the start of a step: keeps the local matrices of the dynamic world's
                  superobjects and the viewport's camera, the positions the draws after
                  this step blend from
 ----------------------------------------------------------------------------------------
 */
void HIE_fn_vSnapshotLocalMatrices(HIE_tdstSuperObject *_hDynamicWorld, struct GLD_tdstViewportAttributes_ *_hVpt)
{
    POS_tdstCompletePosition *p_stCamera = HIE_fn_p_stGetViewportCameraMatrix(_hVpt);

    HIE_gs_ulBlendStep++;
    if (HIE_gs_ulBlendStep == 0)
        HIE_gs_ulBlendStep = 1;
    HIE_gs_bBlendStepDone = FALSE;
    if (p_stCamera == NULL || _hDynamicWorld == NULL)
        return;     /* nothing drawn yet: the next draw is on the step */
    HIE_fn_vSnapshotChildren(_hDynamicWorld);
    POS_fn_vCopyMatrix(&HIE_gs_stPrevCameraMatrix, p_stCamera);
    /* the first step after the clock started (level start, death, map reinit) is
       drawn on the step: what was kept before it may be another level's or a menu's */
    HIE_gs_bBlendStepDone = !HIE_gs_bBlendRestart;
    HIE_gs_bBlendRestart = FALSE;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The engine clock was started (fn_vStartEngineClock): the next step is
                  drawn on the step
 ----------------------------------------------------------------------------------------
 */
void HIE_fn_vRestartBlend(void)
{
    HIE_gs_bBlendStepDone = FALSE;
    HIE_gs_bBlendRestart = TRUE;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Frame interpolation on or off. Switched on again, the next step is drawn
                  on the step (nothing kept from before it)
 ----------------------------------------------------------------------------------------
 */
void HIE_fn_vSetBlendOn(ACP_tdxBool _bOn)
{
    if (_bOn && !HIE_gs_bBlendOn)
        HIE_fn_vRestartBlend();
    HIE_gs_bBlendOn = _bOn ? TRUE : FALSE;
}

ACP_tdxBool HIE_fn_bIsBlendOn(void)
{
    return HIE_gs_bBlendOn;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Before the main view is sent: the draw stands _xFactor of the way from
                  the previous step to the current one (1: on the step, nothing blended).
                  TRUE: the draw is blended, the factor is in *_p_xFactor
 ----------------------------------------------------------------------------------------
 */
ACP_tdxBool HIE_fn_bBeginBlend(struct GLD_tdstViewportAttributes_ *_hVpt, MTH_tdxReal *_p_xFactor)
{
    MTH_tdxReal _xFactor = *_p_xFactor;
    POS_tdstCompletePosition stPrevWorld, stStepWorld, stBlendedWorld;
    POS_tdstCompletePosition *p_stCamera = HIE_fn_p_stGetViewportCameraMatrix(_hVpt);

    HIE_gs_bBlendActive = FALSE;
    HIE_gs_bCameraStackBlended = FALSE;
    if (!HIE_gs_bBlendStepDone || p_stCamera == NULL || !MTH_M_bLess(_xFactor, MTH_C_ONE))
        return FALSE;
    if (MTH_M_bLess(_xFactor, MTH_C_ZERO))
        _xFactor = MTH_C_ZERO;
    HIE_gs_xBlendFactor = _xFactor;
    *_p_xFactor = _xFactor;
    HIE_gs_ulBlendDraw++;
    if (HIE_gs_ulBlendDraw == 0)
        HIE_gs_ulBlendDraw = 1;

    /* the camera matrix is the inverse of the camera's position: blend the positions */
    POS_fn_vCopyMatrix(&HIE_gs_stStepCameraMatrix, p_stCamera);
    POS_fn_vInvertIsoMatrix(&stPrevWorld, &HIE_gs_stPrevCameraMatrix);
    POS_fn_vInvertIsoMatrix(&stStepWorld, &HIE_gs_stStepCameraMatrix);
    if (POS_fn_bIsBlendJump(&stPrevWorld, &stStepWorld, HIE_C_xBlendMaxSqrMove, HIE_C_xBlendCameraMinTrace))
    {
        POS_fn_vCopyMatrix(&HIE_gs_stBlendedCameraMatrix, &HIE_gs_stStepCameraMatrix);     /* a cut */
    }
    else
    {
        POS_fn_vBlendPosition(&stBlendedWorld, &stPrevWorld, &stStepWorld, _xFactor);
        POS_fn_vInvertIsoMatrix(&HIE_gs_stBlendedCameraMatrix, &stBlendedWorld);
        /* the draw reads the camera from the viewport: it holds the blended one until the
           send ends */
        POS_fn_vCopyMatrix(p_stCamera, &HIE_gs_stBlendedCameraMatrix);
        HIE_gs_p_stBlendedViewCamera = p_stCamera;
    }
    HIE_gs_bBlendActive = TRUE;
    return TRUE;
}

void HIE_fn_vEndBlend(void)
{
    if (HIE_gs_p_stBlendedViewCamera != NULL)
        POS_fn_vCopyMatrix(HIE_gs_p_stBlendedViewCamera, &HIE_gs_stStepCameraMatrix);
    HIE_gs_p_stBlendedViewCamera = NULL;
    HIE_gs_bBlendActive = FALSE;
    HIE_gs_bCameraStackBlended = FALSE;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The step's camera matrix while the viewport's camera holds the blended
                  one (what the culling reads), else NULL
 ----------------------------------------------------------------------------------------
 */
POS_tdstCompletePosition *HIE_fn_p_stGetStepViewCameraMatrix(void)
{
    if (HIE_gs_p_stBlendedViewCamera == NULL)
        return NULL;
    return &HIE_gs_stStepCameraMatrix;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : HIE_fn_bInitCameraMatrixStack has put the viewport's camera at the
                  bottom of the stack: when that is the main view's camera (blended, or the
                  step's after a cut), the step's stack starts from the step's camera and
                  the drawn one from the blended camera. Other views (mirrors, the fix
                  viewport) keep their own camera and the step's local matrices.
 ----------------------------------------------------------------------------------------
 */
void HIE_fn_vInitBlendedCameraMatrixStack(POS_tdstCompletePosition *_p_stBottom)
{
    HIE_gs_bCameraStackBlended = FALSE;
    if (!HIE_gs_bBlendActive
     || memcmp(_p_stBottom, &HIE_gs_stBlendedCameraMatrix, sizeof(POS_tdstCompletePosition)) != 0)
        return;
    POS_fn_vCopyMatrix(&HIE_gs_a_stStepCameraMatrixStack[0], &HIE_gs_stStepCameraMatrix);
    HIE_gs_bCameraStackBlended = TRUE;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : While the draw is blended: the local matrix a kept superobject is drawn
                  with in this draw, in place of the one blended from the previous step (an
                  animation channel evaluated between two frames, PLA_fn_vBlendAnimations).
                  FALSE: not kept (or changed father), it is drawn as before.
 ----------------------------------------------------------------------------------------
 */
ACP_tdxBool HIE_fn_bSetDrawnLocalMatrix(HIE_tdstSuperObject *_hSprObj, POS_tdstCompletePosition *_p_stMatrix)
{
    HIE_tdstBlendMatrix *p_stEntry;

    if (!HIE_gs_bBlendActive)
        return FALSE;
    p_stEntry = HIE_fn_p_stFindBlendMatrix(_hSprObj);
    if (p_stEntry == NULL)
        return FALSE;
    POS_fn_vCopyMatrix(&p_stEntry->stDrawnMatrix, _p_stMatrix);
    p_stEntry->ulDrawn = HIE_gs_ulBlendDraw;
    return TRUE;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The local matrix of a superobject blended from the previous step into
                  _p_stBuffer, or the one given for this draw; NULL when it is drawn on the
                  step (not kept, changed father, or a jump)
 ----------------------------------------------------------------------------------------
 */
static POS_tdstCompletePosition *HIE_fn_p_stBlendLocalMatrix(HIE_tdstSuperObject *_hSprObj, POS_tdstCompletePosition *_p_stBuffer)
{
    HIE_tdstBlendMatrix *p_stEntry = HIE_fn_p_stFindBlendMatrix(_hSprObj);

    if (p_stEntry != NULL && p_stEntry->ulDrawn == HIE_gs_ulBlendDraw)
        return &p_stEntry->stDrawnMatrix;
    if (p_stEntry == NULL
     || POS_fn_bIsBlendJump(&p_stEntry->stPrevMatrix, (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix,
                            HIE_C_xBlendMaxSqrMove, HIE_C_xBlendActorMinTrace))
        return NULL;
    POS_fn_vBlendPosition(_p_stBuffer, &p_stEntry->stPrevMatrix,
                          (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix, HIE_gs_xBlendFactor);
    return _p_stBuffer;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The local matrix the main view's draw shows a superobject with: blended
                  (into _p_stBuffer) between HIE_fn_bBeginBlend and HIE_fn_vEndBlend, else
                  the step's
 ----------------------------------------------------------------------------------------
 */
POS_tdstCompletePosition *HIE_fn_p_stGetDrawnLocalMatrix(HIE_tdstSuperObject *_hSprObj, POS_tdstCompletePosition *_p_stBuffer)
{
    POS_tdstCompletePosition *p_stDrawnMatrix = HIE_gs_bBlendActive ? HIE_fn_p_stBlendLocalMatrix(_hSprObj, _p_stBuffer) : NULL;

    return p_stDrawnMatrix != NULL ? p_stDrawnMatrix : (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : HIE_fn_vPushOnCameraMatrixStack while the stack is blended: the step's
                  stack gets the local matrix as the original computes it, the drawn one
                  the local matrix blended from the previous step. FALSE: not blended,
                  push as the original does.
 ----------------------------------------------------------------------------------------
 */
ACP_tdxBool HIE_fn_bPushOnBlendedCameraMatrixStack(HIE_tdstSuperObject *_hSprObj)
{
    POS_tdstCompletePosition stBlendedMatrix;
    POS_tdstCompletePosition *p_stDrawnMatrix;
    long lTop;

    if (!HIE_gs_bCameraStackBlended)
        return FALSE;

    lTop = HIE_g_lNbMatrixInCameraStack;
    if (!lTop || lTop == HIE_C_lMaxMatrixInStack)
        return TRUE;    /* full: nothing pushed, as HIE_fn_bPushOnCameraMatrixStack */

    POS_fn_vMulMatrixMatrix(&HIE_gs_a_stStepCameraMatrixStack[lTop], &HIE_gs_a_stStepCameraMatrixStack[lTop - 1],
                            (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix);
    p_stDrawnMatrix = HIE_fn_p_stBlendLocalMatrix(_hSprObj, &stBlendedMatrix);
    if (p_stDrawnMatrix == NULL)
        p_stDrawnMatrix = (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix;
    POS_fn_vMulMatrixMatrix(&HIE_g_a_stCameraMatrixStack[lTop], &HIE_g_a_stCameraMatrixStack[lTop - 1],
                            p_stDrawnMatrix);
    HIE_g_lNbMatrixInCameraStack++;
    g_p_stCurrentInCamCoordsMatrix = &HIE_g_a_stCameraMatrixStack[HIE_g_lNbMatrixInCameraStack - 1];
    return TRUE;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The top of the step's camera matrix stack while the stack is blended
                  (what the culling reads), else NULL
 ----------------------------------------------------------------------------------------
 */
POS_tdstCompletePosition *HIE_fn_p_stGetStepCameraMatrix(void)
{
    if (!HIE_gs_bCameraStackBlended)
        return NULL;
    return &HIE_gs_a_stStepCameraMatrixStack[HIE_g_lNbMatrixInCameraStack - 1];
}

/*
 ----------------------------------------------------------------------------------------
  Description   : While the main view is blended: the matrix a character's body is drawn
                  with (HIE_fn_vSendCharacterToViewport pushes the platform it stands on,
                  then the character), blended, into _p_stBuffer; what the draw places on
                  the body (its shadow) follows the body drawn. NULL when nothing of it is
                  blended: the step's global matrix, as the original.
 ----------------------------------------------------------------------------------------
 */
POS_tdstCompletePosition *HIE_fn_p_stGetBlendedCharacterMatrix(HIE_tdstSuperObject *_hSprObj, POS_tdstCompletePosition *_p_stBuffer)
{
    POS_tdstCompletePosition stFather, stCharacter;
    POS_tdstCompletePosition *p_stFather = NULL, *p_stCharacter;
    HIE_tdstSuperObject *hFather;
    ACP_tdxBool bBlended;

    if (!HIE_gs_bCameraStackBlended)
        return NULL;

    p_stCharacter = HIE_fn_p_stBlendLocalMatrix(_hSprObj, &stCharacter);
    bBlended = (p_stCharacter != NULL);
    if (p_stCharacter == NULL)
        p_stCharacter = (POS_tdstCompletePosition *)_hSprObj->hLocalMatrix;

    hFather = HIE_M_hGetSuperObjectFather(_hSprObj);
    if (hFather && (HIE_fn_ulGetSuperObjectType(hFather) == HIE_C_ulActor)
     && (fn_ucStandardGameGetPlatFormType(M_GetMSHandle(hFather, StandardGame)) != 0))
    {
        p_stFather = HIE_fn_p_stBlendLocalMatrix(hFather, &stFather);
        bBlended = bBlended || (p_stFather != NULL);
        if (p_stFather == NULL)
            p_stFather = (POS_tdstCompletePosition *)hFather->hLocalMatrix;
    }

    if (!bBlended)
        return NULL;
    if (p_stFather != NULL)
        POS_fn_vMulMatrixMatrix(_p_stBuffer, p_stFather, p_stCharacter);
    else
        POS_fn_vCopyMatrix(_p_stBuffer, p_stCharacter);
    return _p_stBuffer;
}

/*
 =======================================================================================
  Name        : WideCam.c
  Description : level data for targets with wide pointers: the cameras, built from the 32-bit
                images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data")
  The engine creates its cameras (GLI_xCreateCamera: the game viewport's, the fix viewport's,
  each viewport management's); the PC's image holds them, and the engine structure and the
  viewport array point at them. A camera holds values only: every field is read at its retail
  offset, the matrix in place.
 =======================================================================================
 */

#include "POS.h"
#include "GLI/Camera.h"
#include "GAM/Specif/WideLoad.h"

/* GLI_tdstCamera, retail layout (0xDC bytes) */
#define C_ulCameraSizeOfThis            0x00
#define C_ulCameraTypeOfThis            0x04
#define C_ulCameraMode                  0x08
#define C_ulCameraMatrix                0x0C    /* POS_tdstCompletePosition, 0x58 */
#define C_ulCameraAlphaX                0x64
#define C_ulCameraAlphaY                0x68
#define C_ulCameraNear                  0x6C
#define C_ulCameraFar                   0x70
#define C_ulCameraScreen                0x74
#define C_ulCameraScale                 0x78    /* GLI_tdst2DVertex, 0x0C */
#define C_ulCameraTrans                 0x84
#define C_ulCameraXProjectionRatio      0x90
#define C_ulCameraYProjectionRatio      0x94
#define C_ulCameraPlaneLeft             0x98    /* MTH3D_tdstVector, then its distance */
#define C_ulCameraPlaneRight            0xA8
#define C_ulCameraPlaneUp               0xB8
#define C_ulCameraPlaneDown             0xC8
#define C_ulCameraRatio                 0xD8

#define C_ulMatrixDwords                (0x58 / 4)

static void fn_vRead2DVertex(GLI_tdst2DVertex *p_stVertex, SNA_tdxWideAddress xAddress)
{
    p_stVertex->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stVertex->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stVertex->xOoZ = SNA_fn_fWideReadFloat(xAddress + 8);
}

static void fn_vReadPlane(MTH3D_tdstVector *p_stNormal, MTH_tdxReal *p_xDistance, SNA_tdxWideAddress xAddress)
{
    p_stNormal->xX = SNA_fn_fWideReadFloat(xAddress);
    p_stNormal->xY = SNA_fn_fWideReadFloat(xAddress + 4);
    p_stNormal->xZ = SNA_fn_fWideReadFloat(xAddress + 8);
    *p_xDistance = SNA_fn_fWideReadFloat(xAddress + 12);
}

GLI_tdstCamera *GLI_fn_p_stWideLoadCamera(SNA_tdxWideAddress _xCamera)
{
    GLI_tdstCamera *p_stCamera;
    unsigned long a_ulDword[C_ulMatrixDwords];
    unsigned long ulDword;

    if (_xCamera == 0)
        return NULL;
    p_stCamera = (GLI_tdstCamera *)SNA_fn_p_vWideFind(_xCamera, eWideKindCamera);
    if (p_stCamera != NULL)
        return p_stCamera;
    p_stCamera = (GLI_tdstCamera *)SNA_fn_p_vWideAlloc(_xCamera, sizeof(GLI_tdstCamera));
    if (p_stCamera == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xCamera, eWideKindCamera, p_stCamera);
    p_stCamera->lSizeOfThis = SNA_fn_lWideReadLong(_xCamera + C_ulCameraSizeOfThis);
    p_stCamera->lTypeOfThis = SNA_fn_lWideReadLong(_xCamera + C_ulCameraTypeOfThis);
    p_stCamera->lCameraMode = SNA_fn_lWideReadLong(_xCamera + C_ulCameraMode);
    for (ulDword = 0; ulDword < C_ulMatrixDwords; ulDword++)
        a_ulDword[ulDword] = SNA_fn_ulWideReadDword(_xCamera + C_ulCameraMatrix + 4 * ulDword);
    HIE_fn_vWideMatrixFromDwords(&p_stCamera->stMatrix, a_ulDword);
    p_stCamera->xAlphaX = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraAlphaX);
    p_stCamera->xAlphaY = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraAlphaY);
    p_stCamera->xNear = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraNear);
    p_stCamera->xFar = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraFar);
    p_stCamera->xScreen = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraScreen);
    fn_vRead2DVertex(&p_stCamera->stScale, _xCamera + C_ulCameraScale);
    fn_vRead2DVertex(&p_stCamera->stTrans, _xCamera + C_ulCameraTrans);
    p_stCamera->xXProjectionRatio = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraXProjectionRatio);
    p_stCamera->xYProjectionRatio = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraYProjectionRatio);
    fn_vReadPlane(&p_stCamera->stNormPlaneLeft, &p_stCamera->xDistPlaneLeft, _xCamera + C_ulCameraPlaneLeft);
    fn_vReadPlane(&p_stCamera->stNormPlaneRight, &p_stCamera->xDistPlaneRight, _xCamera + C_ulCameraPlaneRight);
    fn_vReadPlane(&p_stCamera->stNormPlaneUp, &p_stCamera->xDistPlaneUp, _xCamera + C_ulCameraPlaneUp);
    fn_vReadPlane(&p_stCamera->stNormPlaneDown, &p_stCamera->xDistPlaneDown, _xCamera + C_ulCameraPlaneDown);
    p_stCamera->xRatio = SNA_fn_fWideReadFloat(_xCamera + C_ulCameraRatio);
    return p_stCamera;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GLI_fn_vWideCheckCamera(void *_p_vNative, void *_p_vEngine)
{
    GLI_tdstCamera *p_stN = (GLI_tdstCamera *)_p_vNative;
    GLI_tdstCamera *p_stE = (GLI_tdstCamera *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, lSizeOfThis);
    GAM_M_vWideCheckValue(p_stN, p_stE, lTypeOfThis);
    GAM_M_vWideCheckValue(p_stN, p_stE, lCameraMode);
    GAM_M_vWideCheckValue(p_stN, p_stE, stMatrix);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAlphaX);
    GAM_M_vWideCheckValue(p_stN, p_stE, xAlphaY);
    GAM_M_vWideCheckValue(p_stN, p_stE, xNear);
    GAM_M_vWideCheckValue(p_stN, p_stE, xFar);
    GAM_M_vWideCheckValue(p_stN, p_stE, xScreen);
    GAM_M_vWideCheckValue(p_stN, p_stE, stScale);
    GAM_M_vWideCheckValue(p_stN, p_stE, stTrans);
    GAM_M_vWideCheckValue(p_stN, p_stE, xXProjectionRatio);
    GAM_M_vWideCheckValue(p_stN, p_stE, xYProjectionRatio);
    GAM_M_vWideCheckValue(p_stN, p_stE, stNormPlaneLeft);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDistPlaneLeft);
    GAM_M_vWideCheckValue(p_stN, p_stE, stNormPlaneRight);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDistPlaneRight);
    GAM_M_vWideCheckValue(p_stN, p_stE, stNormPlaneUp);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDistPlaneUp);
    GAM_M_vWideCheckValue(p_stN, p_stE, stNormPlaneDown);
    GAM_M_vWideCheckValue(p_stN, p_stE, xDistPlaneDown);
    GAM_M_vWideCheckValue(p_stN, p_stE, xRatio);
}

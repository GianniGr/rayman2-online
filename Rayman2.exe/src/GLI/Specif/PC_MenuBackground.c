#include <math.h>
#include "GLI/light.h"
#include "GLD/GLD_Pub.h"
#include "GLI/GLI_BigGlobals.h"
#include "GLI/mater_st.h"
#include "GLI/Specif/PC_Globals.h"

#include "GLI/Object.h"

float ga_fColor1_PC[3] = { 8.0f, 23.0f, 34.0f };   /* 0x004A0730 */
float ga_fColor2_PC[3] = { 5.0f, 5.0f, 5.0f };     /* 0x004A0740 */
float ga_fColor3_PC[3] = { 94.0f, 17.0f, 9.0f };   /* 0x004A0750 */

struct GEO_tdstGeometricObject_ *GLI_g_hMenuBackgroundObject = NULL;   /* 0x004A724C */
void                            *GLI_gp_stMenuBackgroundElement = NULL;   /* 0x004A7250 */
static float GLI_PC_g_afColourGridAngle[5] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};   /* 0x004A7254 */

void GLI_fn_vInitMenuBackground(void)
{
}

void __cdecl GLI_fn_vComputeColorsForMenuBackground(void)
{
    signed char   a_cColumnSample[6];
    signed char   a_cRowSample[5];
    MTH_tdxReal   xA, xB, xC, xD, xE;
    long          lSum;
    GLI_tdstAligned2DVector *pstCell;
    int           i, j;

    xA = GLI_PC_g_afColourGridAngle[0];
    xB = GLI_PC_g_afColourGridAngle[1];
    xC = GLI_PC_g_afColourGridAngle[2];
    for (i = 0; i < 6; i++)
    {

        a_cColumnSample[i] = (signed char)(long)(MTH_M_xSin(xA) * 14.0f
                                           + MTH_M_xSin(xB) * 8.0f
                                           + MTH_M_xSin(xC) * 6.0f);
        xA = xA + 1.0471976f;
        xB = xB + 1.5707964f;
        xC = xC + 2.0943952f;
    }

    xD = GLI_PC_g_afColourGridAngle[3];
    xE = GLI_PC_g_afColourGridAngle[4];
    for (i = 0; i < 5; i++)
    {
        a_cRowSample[i] = (signed char)(long)(MTH_M_xSin(xD) * 12.0f
                                            + MTH_M_xSin(xE) * 10.0f);
        xD = xD + 1.5707964f;
        xE = xE + 0.9424778f;
    }

    GLI_PC_g_afColourGridAngle[0] = GLI_PC_g_afColourGridAngle[0] + 0.012271847f;
    GLI_PC_g_afColourGridAngle[1] = GLI_PC_g_afColourGridAngle[1] + 0.03681554f;
    GLI_PC_g_afColourGridAngle[2] = GLI_PC_g_afColourGridAngle[2] + 0.024543693f;
    GLI_PC_g_afColourGridAngle[3] = GLI_PC_g_afColourGridAngle[3] + 0.03365992f;
    GLI_PC_g_afColourGridAngle[4] = GLI_PC_g_afColourGridAngle[4] + 0.01682996f;

    pstCell = GLI_BIG_GLOBALS->GLI_ScreenPoint;
    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 6; j++)
        {

            pstCell->ulPackedColor = 0xff000000UL;
            lSum = (long)a_cRowSample[i] + (long)a_cColumnSample[j];
            if (lSum >= 0)
            {
                pstCell->ulPackedColor |= (unsigned long)(ga_fColor2_PC[0]
                             + ((ga_fColor3_PC[0] - ga_fColor2_PC[0]) * MTH_M_xLongToReal(lSum)) / 52.0f) << 16;
                pstCell->ulPackedColor |= (unsigned long)(ga_fColor2_PC[1]
                             + ((ga_fColor3_PC[1] - ga_fColor2_PC[1]) * MTH_M_xLongToReal(lSum)) / 52.0f) << 8;
                pstCell->ulPackedColor |= (unsigned long)(ga_fColor2_PC[2]
                             + ((ga_fColor3_PC[2] - ga_fColor2_PC[2]) * MTH_M_xLongToReal(lSum)) / 52.0f);
            }
            else if (lSum < 0)
            {
                pstCell->ulPackedColor |= (unsigned long)(ga_fColor2_PC[0]
                             + ((ga_fColor2_PC[0] - ga_fColor1_PC[0]) * MTH_M_xLongToReal(lSum)) / 52.0f) << 16;
                pstCell->ulPackedColor |= (unsigned long)(ga_fColor2_PC[1]
                             + ((ga_fColor2_PC[1] - ga_fColor1_PC[1]) * MTH_M_xLongToReal(lSum)) / 52.0f) << 8;
                pstCell->ulPackedColor |= (unsigned long)(ga_fColor2_PC[2]
                             + ((ga_fColor2_PC[2] - ga_fColor1_PC[2]) * MTH_M_xLongToReal(lSum)) / 52.0f);
            }
            pstCell++;
        }
    }

    /* 0x424414 */
    pstCell = &GLI_BIG_GLOBALS->GLI_ScreenPoint[14];
    pstCell->ulPackedColor = 0xff050505UL;
    pstCell++;
    pstCell->ulPackedColor = 0xff050505UL;
    pstCell += 5;
    pstCell[0].ulPackedColor = 0xff050505UL;
    pstCell[1].ulPackedColor = 0xff050505UL;
}

/* 0x005036B0 */
extern struct GLI_tdstMaterial_ *gs_hDefaultMaterial;

void __cdecl GLI_fn_vDisplayMenuBackground(void *pvParam)
{
    struct GLD_tdstViewportAttributes_ *pstFixVpt;
    unsigned long  ulCell;
    unsigned long  ulColStep;
    unsigned long  ulRowStep;
    unsigned long  ulX;
    unsigned long  ulY;
    int            iRow, iCol;

    GLI_vFogOff();
    GLI_BIG_GLOBALS->p_stVpt = 0;
    GLI_BIG_GLOBALS->lHierachDrawMask = ~(GLI_C_lIsWriteZBuffer | GLI_C_lIsTestingBackface);
    GLI_BIG_GLOBALS->lClippingModeMask = 0;
    GLI_BIG_GLOBALS->p_stObj = GLI_g_hMenuBackgroundObject;
    GLI_BIG_GLOBALS->gs_st_CurrentMatrix = 0;
    GLI_BIG_GLOBALS->gs_st_CameraMatrix = 0;
    GLI_BIG_GLOBALS->p_stCurrentCamera = 0;
    GLI_BIG_GLOBALS->hCurrentMaterial = 0;
    gs_hDefaultMaterial->p_stTexture = 0;

    pstFixVpt = (struct GLD_tdstViewportAttributes_ *)pvParam;

    GLI_DRV_g_vSetClipWindow(
        (float)pstFixVpt->dwClipLeftInPix,
        (float)pstFixVpt->dwClipRightInPix,
        (float)pstFixVpt->dwClipTopInPix,
        (float)pstFixVpt->dwClipBottomInPix,
        (void *)GLI_BIG_GLOBALS);

    GLI_vDoMaterialSelection(GLI_BIG_GLOBALS);

    ulColStep = pstFixVpt->dwWidth / 5;
    ulRowStep = pstFixVpt->dwHeight >> 2;
    ulY = pstFixVpt->dwClipTopInPix;

    ulCell = 0;
    iRow = 5;
    do
    {
        ulX = pstFixVpt->dwClipLeftInPix;
        iCol = 6;
        do
        {
            GLI_BIG_GLOBALS->GLI_ScreenPoint[ulCell].xX = (float)ulX;
            GLI_BIG_GLOBALS->GLI_ScreenPoint[ulCell].xY = (float)ulY;
            GLI_BIG_GLOBALS->GLI_ScreenPoint[ulCell].xOoZ = 0.0001f;
            ulCell++;
            ulX = ulX + ulColStep;
        } while (--iCol != 0);
        ulY = ulY + ulRowStep;
    } while (--iRow != 0);

    GLI_fn_vComputeColorsForMenuBackground();

    GLI_DRV_g_xSendElementTIToClip_TRIANGLES(GLI_gp_stMenuBackgroundElement, GLI_BIG_GLOBALS);
}

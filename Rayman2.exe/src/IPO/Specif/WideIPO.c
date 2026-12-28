/*
 =======================================================================================
  Name        : WideIPO.c
  Description : level data for targets with wide pointers: the instantiated physical objects
                and their received light intensities, built from the 32-bit images
                (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the original engine's console
                loader: IPO/Specif/IPOLoad.c, fn_h_LoadInstanciatedPhysicalObject)

  The instantiated physical object holds its physical object and its received light intensity
  (RLI): per LOD the colour of each vertex. The RLI is a kind of its own: the visual sets'
  RLI tables hold the same type. Its LOD entries and their colours are copied (the colours
  have no pointer); they are checked with the RLI.
 =======================================================================================
 */

#include <string.h>

#include "GEO.h"
#include "GLI/VisuS_st.h"
#include "PO/POStruc.h"
#include "IPO/IPOStruc.h"
#include "GAM/Specif/WideLoad.h"
#include "ISI/Specif/PC_Func.h"

/* IPO_tdstInstanciatedPhysicalObject, retail layout (0x08 bytes) */
#define C_ulInstanciatedPhysicalObjectPhysicalObject   0x00
#define C_ulInstanciatedPhysicalObjectRLI              0x04

/* ISI_tdstRLI, retail layout (0x08 bytes; the number of LODs a dword in the image, read as
   the engine's short) */
#define C_ulRLINbLOD                    0x00
#define C_ulRLILODRLI                   0x04

/* ISI_tdstLODRLI, retail layout (0x08 bytes; the number of vertices likewise) */
#define C_ulSizeofLODRLI                0x08
#define C_ulLODRLINbVertices            0x00
#define C_ulLODRLIVertexColor           0x04

/* ISI_tdstColor, retail layout (0x08 bytes: four shorts) */
#define C_ulSizeofColor                 0x08
#define C_ulColorRed                    0x00
#define C_ulColorGreen                  0x02
#define C_ulColorBlue                   0x04
#define C_ulColorAlpha                  0x06

static ACP_tdxIndex fn_xReadIndex(SNA_tdxWideAddress xAddress)
{
    return (ACP_tdxIndex)SNA_fn_uwWideReadWord(xAddress);
}

/* the colours of one LOD: xNbVertices of them. Some retail RLIs have fewer than their object has
   points: the draw completes them (GLI/VisuaSet.c) */
static ISI_tdstColor *fn_d_stLoadVertexColor(SNA_tdxWideAddress xColor, ACP_tdxIndex xNbVertices)
{
    ISI_tdstColor *d_stColor;
    ACP_tdxIndex xVertex;
    SNA_tdxWideAddress xOne;

    if (xColor == 0 || xNbVertices <= 0)
        return NULL;
    d_stColor = (ISI_tdstColor *)SNA_fn_p_vWideFind(xColor, eWideKindVertexColor);
    if (d_stColor != NULL)
        return d_stColor;
    d_stColor = (ISI_tdstColor *)SNA_fn_p_vWideAlloc(xColor, (unsigned long)xNbVertices * sizeof(ISI_tdstColor));
    if (d_stColor == NULL)
        return NULL;
    SNA_fn_bWideRemember(xColor, eWideKindVertexColor, d_stColor);
    for (xVertex = 0; xVertex < xNbVertices; xVertex++)
    {
        xOne = xColor + C_ulSizeofColor * (unsigned long)xVertex;
        d_stColor[xVertex].xRed = (ISI_tdxColorComp)SNA_fn_uwWideReadWord(xOne + C_ulColorRed);
        d_stColor[xVertex].xGreen = (ISI_tdxColorComp)SNA_fn_uwWideReadWord(xOne + C_ulColorGreen);
        d_stColor[xVertex].xBlue = (ISI_tdxColorComp)SNA_fn_uwWideReadWord(xOne + C_ulColorBlue);
        d_stColor[xVertex].xAlpha = (ISI_tdxColorComp)SNA_fn_uwWideReadWord(xOne + C_ulColorAlpha);
    }
    return d_stColor;
}

/* the LOD entries of an RLI: xNbLOD of them */
static ISI_tdstLODRLI *fn_d_stLoadLODRLI(SNA_tdxWideAddress xLODRLI, ACP_tdxIndex xNbLOD)
{
    ISI_tdstLODRLI *d_stLODRLI;
    ACP_tdxIndex xLOD;
    SNA_tdxWideAddress xOne;

    if (xLODRLI == 0 || xNbLOD <= 0)
        return NULL;
    d_stLODRLI = (ISI_tdstLODRLI *)SNA_fn_p_vWideFind(xLODRLI, eWideKindLODRLI);
    if (d_stLODRLI != NULL)
        return d_stLODRLI;
    d_stLODRLI = (ISI_tdstLODRLI *)SNA_fn_p_vWideAlloc(xLODRLI, (unsigned long)xNbLOD * sizeof(ISI_tdstLODRLI));
    if (d_stLODRLI == NULL)
        return NULL;
    SNA_fn_bWideRemember(xLODRLI, eWideKindLODRLI, d_stLODRLI);
    for (xLOD = 0; xLOD < xNbLOD; xLOD++)
    {
        xOne = xLODRLI + C_ulSizeofLODRLI * (unsigned long)xLOD;
        d_stLODRLI[xLOD].xNbVertices = fn_xReadIndex(xOne + C_ulLODRLINbVertices);
        d_stLODRLI[xLOD].d_stVertexColor =
            fn_d_stLoadVertexColor(SNA_fn_xWideReadPointer(xOne + C_ulLODRLIVertexColor), d_stLODRLI[xLOD].xNbVertices);
    }
    return d_stLODRLI;
}

ISI_tdstRLI *fn_h_LoadRLI(SNA_tdxWideAddress _xRLI)
{
    ISI_tdstRLI *hRLI;

    if (_xRLI == 0)
        return NULL;
    hRLI = (ISI_tdstRLI *)SNA_fn_p_vWideFind(_xRLI, eWideKindRLI);
    if (hRLI != NULL)
        return hRLI;
    hRLI = (ISI_tdstRLI *)SNA_fn_p_vWideAlloc(_xRLI, sizeof(ISI_tdstRLI));
    if (hRLI == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xRLI, eWideKindRLI, hRLI);
    hRLI->xNbLOD = fn_xReadIndex(_xRLI + C_ulRLINbLOD);
    hRLI->d_stLODRLI = fn_d_stLoadLODRLI(SNA_fn_xWideReadPointer(_xRLI + C_ulRLILODRLI), hRLI->xNbLOD);
    return hRLI;
}

IPO_tdxHandleToInstanciatedPhysicalObject fn_h_LoadInstanciatedPhysicalObject(SNA_tdxWideAddress _xInstanciatedPhysicalObject)
{
    IPO_tdxHandleToInstanciatedPhysicalObject hIPO;

    if (_xInstanciatedPhysicalObject == 0)
        return NULL;
    hIPO = (IPO_tdxHandleToInstanciatedPhysicalObject)SNA_fn_p_vWideFind(_xInstanciatedPhysicalObject,
                                                                          eWideKindInstanciatedPhysicalObject);
    if (hIPO != NULL)
        return hIPO;
    hIPO = (IPO_tdxHandleToInstanciatedPhysicalObject)SNA_fn_p_vWideAlloc(_xInstanciatedPhysicalObject,
                                                                           sizeof(IPO_tdstInstanciatedPhysicalObject));
    if (hIPO == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xInstanciatedPhysicalObject, eWideKindInstanciatedPhysicalObject, hIPO);
    hIPO->hPhysicalObject = fn_h_LoadPhysicalObject(
        SNA_fn_xWideReadPointer(_xInstanciatedPhysicalObject + C_ulInstanciatedPhysicalObjectPhysicalObject));
    hIPO->hReceivedLightIntensity = fn_h_LoadRLI(
        SNA_fn_xWideReadPointer(_xInstanciatedPhysicalObject + C_ulInstanciatedPhysicalObjectRLI));
    return hIPO;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void IPO_fn_vWideCheckInstanciatedPhysicalObject(void *_p_vNative, void *_p_vEngine)
{
    IPO_tdstInstanciatedPhysicalObject *p_stN = (IPO_tdstInstanciatedPhysicalObject *)_p_vNative;
    IPO_tdstInstanciatedPhysicalObject *p_stE = (IPO_tdstInstanciatedPhysicalObject *)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hPhysicalObject, eWideKindPhysicalObject);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hReceivedLightIntensity, eWideKindRLI);
}

/* the LOD entries and their colours: pointers through the memo, the colours by value */
void ISI_fn_vWideCheckRLI(void *_p_vNative, void *_p_vEngine)
{
    ISI_tdstRLI *p_stN = (ISI_tdstRLI *)_p_vNative;
    ISI_tdstRLI *p_stE = (ISI_tdstRLI *)_p_vEngine;
    ISI_tdstLODRLI *p_stLODN;
    ISI_tdstLODRLI *p_stLODE;
    ACP_tdxIndex xLOD;

    GAM_M_vWideCheckValue(p_stN, p_stE, xNbLOD);
    GAM_M_vWideCheckPointer(p_stN, p_stE, d_stLODRLI, eWideKindLODRLI);
    if (p_stN->xNbLOD != p_stE->xNbLOD || p_stN->d_stLODRLI == NULL || p_stE->d_stLODRLI == NULL)
        return;
    for (xLOD = 0; xLOD < p_stE->xNbLOD; xLOD++)
    {
        p_stLODN = p_stN->d_stLODRLI + xLOD;
        p_stLODE = p_stE->d_stLODRLI + xLOD;
        GAM_M_vWideCheckValue(p_stLODN, p_stLODE, xNbVertices);
        GAM_M_vWideCheckPointer(p_stLODN, p_stLODE, d_stVertexColor, eWideKindVertexColor);
        if (p_stLODN->xNbVertices == p_stLODE->xNbVertices && p_stLODE->xNbVertices > 0
            && p_stLODN->d_stVertexColor != NULL && p_stLODE->d_stVertexColor != NULL)
            GAM_fn_vWideCheckField((unsigned char)(memcmp(p_stLODN->d_stVertexColor, p_stLODE->d_stVertexColor,
                                                          (unsigned long)p_stLODE->xNbVertices * sizeof(ISI_tdstColor)) == 0),
                                   "d_stVertexColor[]");
    }
}

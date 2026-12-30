#include "AI.h"
#include "SPO.h"
#include "HIE/HieSpObj.h"
#include "SPO/HieConst.h"
#include "SPO/HieExt.h"
#include "SCT/SectHand.h"
#include "SCT/Sector.h"
#include "GLI/light.h"
#include "GLI/VisuSet.h"
#include "ISI/Specif/PC_Func.h"
#include "GLI/Object.h"
#include "ISI/ISI_Ext.h"
#include "IPO/IPOHandl.h"
#include "IPO/IPOFunct.h"
#include "PO/POProto.h"
#include "RAY/Specif/PC_Light.h"

/* 0x004B9C78 */
static GEO_tdstColor AI_PC_s_a_stTabColor[10000];

/* 0x00497260 */
void __cdecl RAY_vComputeAllIPOInSector(HIE_tdstSuperObject *p_stNode)
{
    void          *hVisualSet;
    long           lNbLOD;
    short          sLOD;
    ACP_tdxIndex   xNbVertex;
    ACP_tdxHandleToRadiosity hRLI;
    float          xThreshold;
    GEO_tdstGeometricObject *hObject;
    HIE_tdstSuperObject *p_stChild;
    ISI_tdstColor *d_stVertexColor;

    HIE_fn_vPushMatrix(p_stNode);
    /* 0x00497260 */
    if ((p_stNode->ulTypeOfLinkedObject & (HIE_C_ulIPO | HIE_C_ulIPO_Mirror)) != 0)
    {
        hVisualSet = PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(HIE_fn_hGetSuperObjectObject(p_stNode)));
        lNbLOD = GLI_lGetVisualSetNumbertOfLOD(hVisualSet);
        hRLI = IPO_fn_hGetRadiosity(HIE_fn_hGetSuperObjectObject(p_stNode));
        if (hRLI == NULL)
        {
            hRLI = ISI_fn_hCreateISI((ACP_tdxIndex)lNbLOD);
            for (sLOD = 0; sLOD < lNbLOD; sLOD++)
            {
                GLI_vGetVisualSetLOD(hVisualSet, sLOD, &xThreshold, &hObject);
                /* 0x00497260 */
                ISI_fn_hCreateISILOD(hRLI, sLOD, hObject->xNbPoints);
            }
            IPO_fn_vSetRadiosity(HIE_fn_hGetSuperObjectObject(p_stNode), hRLI);
        }

        for (sLOD = 0; sLOD < lNbLOD; sLOD++)
        {
            GLI_vGetVisualSetLOD(hVisualSet, sLOD, &xThreshold, &hObject);
            GLI_xComputeLightForObject(hObject, AI_PC_s_a_stTabColor);
            xNbVertex = ISI_fn_xGetNbVertexRLILOD(hRLI, sLOD);
            d_stVertexColor = ISI_fn_dGetVertexRLILOD(hRLI, sLOD);
            ISI_ColGEOToISI((short *)d_stVertexColor, &AI_PC_s_a_stTabColor[0].xR, xNbVertex);
        }
    }
    for (p_stChild = p_stNode->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn)
    {
        RAY_vComputeAllIPOInSector(p_stChild);
    }
    HIE_fn_vPopMatrix();
}

/* 0x004973A0 */
void __cdecl RAY_vComputeAllSectorRec(HIE_tdstSuperObject *p_stSuperObj)
{
    SECT_tdxHandleOfElementLstStaticLights hStaticLightsElement;
    struct GLI_tdstLight_                 *hLight;
    HIE_tdstSuperObject *p_stChild;
    ACP_tdxIndex   xNbLights;
    long           lCount;

    HIE_fn_vPushMatrix(p_stSuperObj);
    if (HIE_fn_ulGetSuperObjectType(p_stSuperObj) == HIE_C_ulSector)
    {
        GLI_vClearListOfLightInViewport(NULL);
        lCount = LST2_M_StaticGetNumberOfElements(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(p_stSuperObj))->stListOfStaticLights);
        hStaticLightsElement = LST2_M_StaticGetFirstElement(&((SECT_tdxHandleOfSectorObject)HIE_fn_hGetSuperObjectObject(p_stSuperObj))->stListOfStaticLights);
        xNbLights = (ACP_tdxIndex)lCount;
        if (0 < (ACP_tdxIndex)lCount)
        {
            lCount = xNbLights;
            do
            {
                hLight = hStaticLightsElement->hStaticLights;
                if ((GLI_ucGetObjectLighted(hLight) & 1) != 0)
                {
                    GLI_vAddLightToViewport(NULL, hLight);
                }
                hStaticLightsElement = LST2_M_StaticGetNextElement(hStaticLightsElement);
                lCount--;
            } while (lCount != 0);
        }
        p_stChild = p_stSuperObj->hFirstElementDyn;
        if (p_stChild != NULL)
        {
            do
            {
                RAY_vComputeAllIPOInSector(p_stChild);
                p_stChild = p_stChild->hNextBrotherDyn;
            } while (p_stChild != NULL);
            HIE_fn_vPopMatrix();
            return;
        }
    }
    else
    {
        for (p_stChild = p_stSuperObj->hFirstElementDyn; p_stChild != NULL; p_stChild = p_stChild->hNextBrotherDyn)
        {
            RAY_vComputeAllSector(p_stChild);
        }
    }
    HIE_fn_vPopMatrix();
}

/* 0x00497440 */
void __cdecl RAY_vComputeAllSector(HIE_tdstSuperObject *p_stSuperObj)
{
    HIE_fn_bLoadIdentity();
    HIE_fn_vInvalidateAllGlobalMatrices();
    GLI_vResetTableOfActiveLightsForChar(1);
    RAY_vComputeAllSectorRec(p_stSuperObj);
    HIE_fn_vPopMatrix();
}

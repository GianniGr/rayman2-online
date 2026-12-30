/*
 =======================================================================================
  Name        : WideEng.c
  Description : level data for targets with wide pointers: the engine structure's arrays,
                built from the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data")
  The viewport array (CAM_fn_vInitCameras: CAM_Nb_Viewport viewport managements, each with
  its camera super-objects and its camera) and the language table (ucNbLanguages language
  codes and texts). The PC's image holds both; the engine structure points at them.
  Also the PC's map link positions (gs_hFirstSubMapPosition, GAM/GAM_levelload.c): a
  list of a key (sub-map, entry), the position the main character takes there, the next node.
 =======================================================================================
 */

#include <string.h>

#include "GAM.h"
#include "GAM/ToolCam.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "GLI/Camera.h"
#include "GAM/Specif/WideLoad.h"

/* tdstViewportManagement, retail layout (0x10 bytes) */
#define C_ulViewportCamera              0x00
#define C_ulViewportTempCamera          0x04
#define C_ulViewportGliCamera           0x08
#define C_ulViewportValid               0x0C
#define C_ulSizeofViewport              0x10

/* tdstLanguageStructure, retail layout (0x28 bytes: two strings) */
#define C_ulSizeofLanguage              0x28

/* a map link position node, retail layout (0x0C bytes) */
#define C_ulMapLinkPosKey               0x00
#define C_ulMapLinkPosPosition          0x04
#define C_ulMapLinkPosNext              0x08
#define C_lMaxMapLinkPos                0x10000

tdstViewportManagement *GAM_fn_d_stWideLoadViewportArray(SNA_tdxWideAddress _xArray)
{
    tdstViewportManagement *d_stViewport;
    SNA_tdxWideAddress xViewport;
    long lIndex;

    if (_xArray == 0)
        return NULL;
    d_stViewport = (tdstViewportManagement *)SNA_fn_p_vWideFind(_xArray, eWideKindViewportArray);
    if (d_stViewport != NULL)
        return d_stViewport;
    d_stViewport = (tdstViewportManagement *)SNA_fn_p_vWideAlloc(_xArray, CAM_Nb_Viewport * sizeof(tdstViewportManagement));
    if (d_stViewport == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xArray, eWideKindViewportArray, d_stViewport);
    for (lIndex = 0; lIndex < CAM_Nb_Viewport; lIndex++)
    {
        xViewport = _xArray + C_ulSizeofViewport * lIndex;
        d_stViewport[lIndex].hCamera = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xViewport + C_ulViewportCamera));
        d_stViewport[lIndex].hTempCamera = fn_h_LoadSuperObject(SNA_fn_xWideReadPointer(xViewport + C_ulViewportTempCamera));
        d_stViewport[lIndex].p_stCamera = GLI_fn_p_stWideLoadCamera(SNA_fn_xWideReadPointer(xViewport + C_ulViewportGliCamera));
        d_stViewport[lIndex].bValid = SNA_fn_ucWideReadByte(xViewport + C_ulViewportValid);
    }
    return d_stViewport;
}

/* the table holds values only: copied */
tdstLanguageStructure *GAM_fn_d_stWideLoadLanguageTable(SNA_tdxWideAddress _xTable, unsigned long _ulNbLanguages)
{
    tdstLanguageStructure *d_stLanguage;
    unsigned long ulByte;

    if (_xTable == 0 || _ulNbLanguages == 0)
        return NULL;
    d_stLanguage = (tdstLanguageStructure *)SNA_fn_p_vWideFind(_xTable, eWideKindLanguageTable);
    if (d_stLanguage != NULL)
        return d_stLanguage;
    d_stLanguage = (tdstLanguageStructure *)SNA_fn_p_vWideAlloc(_xTable, _ulNbLanguages * sizeof(tdstLanguageStructure));
    if (d_stLanguage == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xTable, eWideKindLanguageTable, d_stLanguage);
    for (ulByte = 0; ulByte < _ulNbLanguages * C_ulSizeofLanguage; ulByte++)
        ((unsigned char *)d_stLanguage)[ulByte] = SNA_fn_ucWideReadByte(_xTable + ulByte);
    return d_stLanguage;
}

/* the nodes from the head: each remembered, then linked to the next */
GAM_tdstWideMapLinkPos *GAM_fn_p_stWideLoadMapLinkPosList(SNA_tdxWideAddress _xHead)
{
    GAM_tdstWideMapLinkPos *p_stNode;
    GAM_tdstWideMapLinkPos *p_stPrevious = NULL;
    GAM_tdstWideMapLinkPos *p_stHead = NULL;
    SNA_tdxWideAddress xNode;
    long lNode;

    for (xNode = _xHead, lNode = 0; xNode != 0 && lNode < C_lMaxMapLinkPos; lNode++)
    {
        p_stNode = (GAM_tdstWideMapLinkPos *)SNA_fn_p_vWideFind(xNode, eWideKindMapLinkPos);
        if (p_stNode == NULL)
        {
            p_stNode = (GAM_tdstWideMapLinkPos *)SNA_fn_p_vWideAlloc(xNode, sizeof(GAM_tdstWideMapLinkPos));
            if (p_stNode == NULL)
                break;
            SNA_fn_bWideRemember(xNode, eWideKindMapLinkPos, p_stNode);
            p_stNode->ulKey = SNA_fn_ulWideReadDword(xNode + C_ulMapLinkPosKey);
            p_stNode->p_stPosition = fn_p_stLoadMatrix(SNA_fn_xWideReadPointer(xNode + C_ulMapLinkPosPosition));
            p_stNode->p_stNext = NULL;
        }
        if (p_stPrevious != NULL)
            p_stPrevious->p_stNext = p_stNode;
        else
            p_stHead = p_stNode;
        p_stPrevious = p_stNode;
        xNode = SNA_fn_xWideReadPointer(xNode + C_ulMapLinkPosNext);
    }
    return p_stHead;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

void GAM_fn_vWideCheckViewportArray(void *_p_vNative, void *_p_vEngine)
{
    tdstViewportManagement *d_stN = (tdstViewportManagement *)_p_vNative;
    tdstViewportManagement *d_stE = (tdstViewportManagement *)_p_vEngine;
    long lIndex;

    for (lIndex = 0; lIndex < CAM_Nb_Viewport; lIndex++)
    {
        GAM_M_vWideCheckPointer(&d_stN[lIndex], &d_stE[lIndex], hCamera, eWideKindSuperObject);
        GAM_M_vWideCheckPointer(&d_stN[lIndex], &d_stE[lIndex], hTempCamera, eWideKindSuperObject);
        GAM_M_vWideCheckPointer(&d_stN[lIndex], &d_stE[lIndex], p_stCamera, eWideKindCamera);
        GAM_M_vWideCheckValue(&d_stN[lIndex], &d_stE[lIndex], bValid);
    }
}

void GAM_fn_vWideCheckMapLinkPos(void *_p_vNative, void *_p_vEngine)
{
    GAM_tdstWideMapLinkPos *p_stN = (GAM_tdstWideMapLinkPos *)_p_vNative;
    GAM_tdstWideMapLinkPos *p_stE = (GAM_tdstWideMapLinkPos *)_p_vEngine;

    GAM_M_vWideCheckValue(p_stN, p_stE, ulKey);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stPosition, eWideKindMatrix);
    GAM_M_vWideCheckPointer(p_stN, p_stE, p_stNext, eWideKindMapLinkPos);
}

void GAM_fn_vWideCheckLanguageTable(void *_p_vNative, void *_p_vEngine)
{
    GAM_fn_vWideCheckField((unsigned char)(memcmp(_p_vNative, _p_vEngine, g_stEngineStructure.ucNbLanguages
                                                  * sizeof(tdstLanguageStructure)) == 0), "szLanguageCode");
}

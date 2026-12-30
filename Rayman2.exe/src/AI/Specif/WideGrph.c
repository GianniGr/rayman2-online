/*
 =======================================================================================
  Name        : WideGrph.c
  Description : level data for targets with wide pointers: the waypoint graphs, built from
                the 32-bit images (RAYMAN2_WIDE_LEVELS, docs/PLAN.md "64-bit data"; the
                original engine's console loader: AI/AIBase/Specif/u_LdGrph.c, fn_hLoadGraph,
                fn_h_LoadNode)

  As the console loader: the graph is created with an empty node list, each node is created
  and added to it (LST2_M_DynamicAddTail), then given its waypoint, its type and its arcs;
  each arc list is created empty and its arcs added in their order. The nodes of a graph are
  all created before any is filled, so an arc finds its target node linked, and the lists
  come out in the image's order. The graph in the image is 0x14: the exe's graph is the node
  list's anchor (0x0C, WPG_fn_hCreate); +0C and +10 are the name and reference section of
  the build that wrote the data (the original engine structure's script fields), not loaded.
 =======================================================================================
 */

#include <string.h>

#define _WP_D_WAYPOINT_FRIEND_

#include "AI.h"
#include "AI/WPWayPt.h"
#include "AI/WPgraphe.h"
#include "AI/WParc.h"
#include "GAM/Specif/WideLoad.h"

/* the anchor of a dynamic list, retail layout (0x0C bytes) */
#define C_ulAnchorFirst                 0x00
#define C_ulAnchorLast                  0x04
#define C_ulAnchorNumberOfElements      0x08

/* WP_tdstGraph, retail layout (0x0C bytes in the exe; 0x14 in the image) */
#define C_ulGraphListOfNode             0x00    /* dynamic anchor */

/* WP_tdstGraphNode, retail layout (0x1C bytes) */
#define C_ulGraphNodeNext               0x00
#define C_ulGraphNodePrev               0x04
#define C_ulGraphNodeFather             0x08
#define C_ulGraphNodeWayPoint           0x0C
#define C_ulGraphNodeTypeOfWP           0x10
#define C_ulGraphNodeTypeOfWPInit       0x14
#define C_ulGraphNodeListOfArc          0x18

/* WP_tdstListOfArc, retail layout (0x0C bytes) */
#define C_ulListOfArcArc                0x00    /* dynamic anchor */

/* WP_tdstWayArc, retail layout (0x20 bytes) */
#define C_ulArcNext                     0x00
#define C_ulArcPrev                     0x04
#define C_ulArcFather                   0x08
#define C_ulArcNode                     0x0C
#define C_ulArcCapability               0x10
#define C_ulArcCapabilityInit           0x14
#define C_ulArcWeight                   0x18
#define C_ulArcWeightInit               0x1C

#define C_lMaxElements                  0x10000

/* an element of a list, built once per source address (its fields set by its list) */
static void *fn_p_vCreateElement(SNA_tdxWideAddress _xElement, unsigned long _ulKind, unsigned long _ulSize)
{
    void *p_vElement;

    p_vElement = SNA_fn_p_vWideFind(_xElement, _ulKind);
    if (p_vElement != NULL)
        return p_vElement;
    p_vElement = SNA_fn_p_vWideAlloc(_xElement, _ulSize);
    if (p_vElement != NULL)
        SNA_fn_bWideRemember(_xElement, _ulKind, p_vElement);
    return p_vElement;
}

static WP_tdhGraphNode fn_h_LoadNode(SNA_tdxWideAddress _xNode);

/* an arc list (the original's WPARCLST_fn_hInit, then WPG_fn_vAddArc for each arc) */
static WP_tdHandleOfListOfArc fn_h_LoadListOfArc(SNA_tdxWideAddress _xList)
{
    WP_tdHandleOfListOfArc hList;
    WP_tdHandleOfArc hArc;
    SNA_tdxWideAddress xArc;
    long lNbArcs;
    long lArc;

    if (_xList == 0)
        return NULL;
    hList = (WP_tdHandleOfListOfArc)SNA_fn_p_vWideFind(_xList, eWideKindListOfArc);
    if (hList != NULL)
        return hList;
    hList = (WP_tdHandleOfListOfArc)SNA_fn_p_vWideAlloc(_xList, sizeof(struct WP_tdstListOfArc_));
    if (hList == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xList, eWideKindListOfArc, hList);
    LST2_M_DynamicInitAnchor(&hList->m_hArc);
    xArc = SNA_fn_xWideReadPointer(_xList + C_ulListOfArcArc + C_ulAnchorFirst);
    lNbArcs = SNA_fn_lWideReadLong(_xList + C_ulListOfArcArc + C_ulAnchorNumberOfElements);
    for (lArc = 0; lArc < lNbArcs && lArc < C_lMaxElements && xArc != 0; lArc++)
    {
        hArc = (WP_tdHandleOfArc)fn_p_vCreateElement(xArc, eWideKindArc, sizeof(struct WP_tdstArc_));
        if (hArc == NULL)
            break;
        LST2_M_DynamicAddTail(&hList->m_hArc, hArc);
        hArc->m_hNode = fn_h_LoadNode(SNA_fn_xWideReadPointer(xArc + C_ulArcNode));
        hArc->m_ulCapability = SNA_fn_ulWideReadDword(xArc + C_ulArcCapability);
        hArc->m_ulCapabilityInit = SNA_fn_ulWideReadDword(xArc + C_ulArcCapabilityInit);
        hArc->m_lWeight = SNA_fn_lWideReadLong(xArc + C_ulArcWeight);
        hArc->m_lWeightInit = SNA_fn_lWideReadLong(xArc + C_ulArcWeightInit);
        xArc = SNA_fn_xWideReadPointer(xArc + C_ulArcNext);
    }
    return hList;
}

static void fn_vFillNode(WP_tdhGraphNode _hNode, SNA_tdxWideAddress _xNode)
{
    _hNode->m_hWayPoint = fn_h_LoadWaypoint(SNA_fn_xWideReadPointer(_xNode + C_ulGraphNodeWayPoint));
    _hNode->m_lTypeOfWP = SNA_fn_lWideReadLong(_xNode + C_ulGraphNodeTypeOfWP);
    _hNode->m_lTypeOfWPInit = SNA_fn_lWideReadLong(_xNode + C_ulGraphNodeTypeOfWPInit);
    _hNode->m_hListOfArc = fn_h_LoadListOfArc(SNA_fn_xWideReadPointer(_xNode + C_ulGraphNodeListOfArc));
}

WP_tdHandleOfGraph fn_hLoadGraph(SNA_tdxWideAddress _xGraph)
{
    WP_tdHandleOfGraph hGraph;
    WP_tdhGraphNode hNode;
    SNA_tdxWideAddress xNode;
    long lNbNodes;
    long lNode;

    if (_xGraph == 0)
        return NULL;
    hGraph = (WP_tdHandleOfGraph)SNA_fn_p_vWideFind(_xGraph, eWideKindGraph);
    if (hGraph != NULL)
        return hGraph;
    hGraph = (WP_tdHandleOfGraph)SNA_fn_p_vWideAlloc(_xGraph, sizeof(WP_tdstGraph));
    if (hGraph == NULL)
        return NULL;
    SNA_fn_bWideRemember(_xGraph, eWideKindGraph, hGraph);
    LST2_M_DynamicInitAnchor(&hGraph->m_hListOfNode);
    /* the nodes created and added in their order */
    xNode = SNA_fn_xWideReadPointer(_xGraph + C_ulGraphListOfNode + C_ulAnchorFirst);
    lNbNodes = SNA_fn_lWideReadLong(_xGraph + C_ulGraphListOfNode + C_ulAnchorNumberOfElements);
    for (lNode = 0; lNode < lNbNodes && lNode < C_lMaxElements && xNode != 0; lNode++)
    {
        hNode = (WP_tdhGraphNode)fn_p_vCreateElement(xNode, eWideKindGraphNode, sizeof(WP_tdstGraphNode));
        if (hNode == NULL)
            break;
        LST2_M_DynamicAddTail(&hGraph->m_hListOfNode, hNode);
        xNode = SNA_fn_xWideReadPointer(xNode + C_ulGraphNodeNext);
    }
    /* then filled */
    xNode = SNA_fn_xWideReadPointer(_xGraph + C_ulGraphListOfNode + C_ulAnchorFirst);
    for (hNode = LST2_M_DynamicGetFirstElement(&hGraph->m_hListOfNode); hNode != NULL && xNode != 0;
         hNode = LST2_M_DynamicGetNextElement(hNode))
    {
        fn_vFillNode(hNode, xNode);
        xNode = SNA_fn_xWideReadPointer(xNode + C_ulGraphNodeNext);
    }
    return hGraph;
}

/* a node reached from an arc: its graph builds it in its list; a node in no graph is built
   alone */
static WP_tdhGraphNode fn_h_LoadNode(SNA_tdxWideAddress _xNode)
{
    WP_tdhGraphNode hNode;
    SNA_tdxWideAddress xFather;

    if (_xNode == 0)
        return NULL;
    xFather = SNA_fn_xWideReadPointer(_xNode + C_ulGraphNodeFather);
    if (xFather != 0)
        fn_hLoadGraph(xFather - C_ulGraphListOfNode);
    hNode = (WP_tdhGraphNode)SNA_fn_p_vWideFind(_xNode, eWideKindGraphNode);
    if (hNode != NULL)
        return hNode;
    hNode = (WP_tdhGraphNode)fn_p_vCreateElement(_xNode, eWideKindGraphNode, sizeof(WP_tdstGraphNode));
    if (hNode == NULL)
        return NULL;
    LST2_M_DynamicInitElement(hNode);
    fn_vFillNode(hNode, _xNode);
    return hNode;
}

/*----------------------------------------------------------------------------------------*/
/* the x86 check                                                                           */
/*----------------------------------------------------------------------------------------*/

#define M_vCheckAnchor(_p_N, _p_E, _Anchor, _eKind) \
    GAM_M_vWideCheckPointer(_p_N, _p_E, _Anchor.hFirstElementDyn, _eKind); \
    GAM_M_vWideCheckPointer(_p_N, _p_E, _Anchor.hLastElementDyn, _eKind); \
    GAM_M_vWideCheckValue(_p_N, _p_E, _Anchor.lNumberOfElementsDyn)

void WP_fn_vWideCheckGraph(void *_p_vNative, void *_p_vEngine)
{
    WP_tdHandleOfGraph p_stN = (WP_tdHandleOfGraph)_p_vNative;
    WP_tdHandleOfGraph p_stE = (WP_tdHandleOfGraph)_p_vEngine;

    M_vCheckAnchor(p_stN, p_stE, m_hListOfNode, eWideKindGraphNode);
}

void WP_fn_vWideCheckGraphNode(void *_p_vNative, void *_p_vEngine)
{
    WP_tdhGraphNode p_stN = (WP_tdhGraphNode)_p_vNative;
    WP_tdhGraphNode p_stE = (WP_tdhGraphNode)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindGraphNode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindGraphNode);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hFatherDyn, eWideKindGraph);      /* the anchor is the graph's first field */
    GAM_M_vWideCheckPointer(p_stN, p_stE, m_hWayPoint, eWideKindWayPoint);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_lTypeOfWP);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_lTypeOfWPInit);
    GAM_M_vWideCheckPointer(p_stN, p_stE, m_hListOfArc, eWideKindListOfArc);
}

void WP_fn_vWideCheckListOfArc(void *_p_vNative, void *_p_vEngine)
{
    WP_tdHandleOfListOfArc p_stN = (WP_tdHandleOfListOfArc)_p_vNative;
    WP_tdHandleOfListOfArc p_stE = (WP_tdHandleOfListOfArc)_p_vEngine;

    M_vCheckAnchor(p_stN, p_stE, m_hArc, eWideKindArc);
}

void WP_fn_vWideCheckArc(void *_p_vNative, void *_p_vEngine)
{
    WP_tdHandleOfArc p_stN = (WP_tdHandleOfArc)_p_vNative;
    WP_tdHandleOfArc p_stE = (WP_tdHandleOfArc)_p_vEngine;

    GAM_M_vWideCheckPointer(p_stN, p_stE, hNextBrotherDyn, eWideKindArc);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hPrevBrotherDyn, eWideKindArc);
    GAM_M_vWideCheckPointer(p_stN, p_stE, hFatherDyn, eWideKindListOfArc);  /* the anchor is the list's first field */
    GAM_M_vWideCheckPointer(p_stN, p_stE, m_hNode, eWideKindGraphNode);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_ulCapability);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_ulCapabilityInit);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_lWeight);
    GAM_M_vWideCheckValue(p_stN, p_stE, m_lWeightInit);
}

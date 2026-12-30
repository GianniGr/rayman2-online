#ifndef RAYMAN2_AI_WPGRAPHE_H
#define RAYMAN2_AI_WPGRAPHE_H

#include "LST/LstDef2.h"
#include "AI/WParc.h"

#include "AI/WP_Handl.h"

LST2_M_DynamicUseListOf(WP_tdhGraphNode);

typedef struct WP_tdstGraph_ {
    LST2_M_DynamicAnchorDeclaration(WP_tdhGraphNode) m_hListOfNode;
} WP_tdstGraph;

typedef struct WP_tdstGraphNode_ {
    LST2_M_DynamicElementDeclaration(WP_tdhGraphNode)
    WP_tdhWayPoint m_hWayPoint;
    long m_lTypeOfWP;
    long m_lTypeOfWPInit;
    WP_tdHandleOfListOfArc m_hListOfArc;
} WP_tdstGraphNode;

void __cdecl WPG_fn_vReinitGraph(WP_tdHandleOfGraph hGraph);   /* 0x0047F920 */
void __cdecl WPG_fn_vDestroy(WP_tdHandleOfGraph hGraph);                     /* 0x0047F5E0 */
WP_tdhGraphNode __cdecl WPG_fn_hCreateNode(WP_tdhWayPoint hWayPoint, long lTypeOfWP); /* 0x00480070 */
void __cdecl WPG_fn_vDestroyNode(WP_tdhGraphNode hNode);                     /* 0x004800E0 */
void __cdecl WPG_fn_vAddArc(WP_tdhGraphNode hSrcNode, WP_tdhGraphNode hDstNode,
                            unsigned long ulCapability, long lWeight);       /* 0x00480120 */
long __cdecl WPG_fn_lAddWayPoint(WP_tdHandleOfGraph hGraph, WP_tdhWayPoint hWayPoint,
                                 long lTypeOfWP);                            /* 0x0047F680 */
long __cdecl WPG_fn_lAddArcToWayPoint(WP_tdHandleOfGraph hGraph, WP_tdhWayPoint hSrcWayPoint,
                                      WP_tdhWayPoint hDstWayPoint, long lWeight,
                                      unsigned long ulCapability);            /* 0x0047F730 */

long WPG_fn_lChangeLinkCapabilities (WP_tdHandleOfGraph hGraph,
                                     WP_tdhWayPoint hSrcWayPoint,
                                     WP_tdhWayPoint hDstWayPoint,
                                     unsigned long ulCapability, long lValue ) ;   /* 0x0047F7A0 */
long WPG_fn_lGetLinkCapabilities (WP_tdHandleOfGraph hGraph,
                                  WP_tdhWayPoint hSrcWayPoint,
                                  WP_tdhWayPoint hDstWayPoint,
                                  unsigned long* p_ulCapability ) ;                /* 0x0047F800 */
long WPG_fn_lChangeLinkWeight (WP_tdHandleOfGraph hGraph,
                               WP_tdhWayPoint hSrcWayPoint,
                               WP_tdhWayPoint hDstWayPoint,
                               long lWeight) ;                                     /* 0x0047F860 */
long WPG_fn_lGetLinkWeight (WP_tdHandleOfGraph hGraph,
                            WP_tdhWayPoint hSrcWayPoint,
                            WP_tdhWayPoint hDstWayPoint,
                            long *p_lWeight ) ;                                    /* 0x0047F8C0 */

WP_tdHandleOfGraph  WPG_fn_lShortestPath (WP_tdHandleOfGraph hGraph,
                                          WP_tdhWayPoint hSrcWayPoint,
                                          WP_tdhWayPoint hDstWayPoint,
                                          unsigned long ulCapability) ;

WP_tdHandleOfGraph WPG_fn_lBuildOrderedPath(WP_tdHandleOfGraph hGraph, WP_tdhWayPoint hStartWP);

WP_tdhWayPoint WPG_fn_hGetWaypointOfGraph (WP_tdHandleOfGraph hGraph,
                                           int iIndex, long* _plTypeOfWP) ;

/* 0x00480150 */
WP_tdHandleOfListOfArc WPG_fn_hGetArcList (WP_tdhGraphNode hSrcNode) ;

#endif

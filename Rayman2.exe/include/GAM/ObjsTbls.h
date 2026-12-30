#pragma once

#include "MTH/MTH3D.h"
#include "GAM/GAMLst.h"
#include "SPO/HieHand.h"
#include "acp_base.h"

#define C_wTdO_Undefined        0xffff
#define C_wTdO_PhysicalObject   0
#define C_wTdO_Animation        1
#define C_wTdO_Light            2
#define C_wTdO_Camera           3
#define C_wTdO_Mirror           4
#define C_wTdO_Event            5

#define  C_wObjectTableHasZdd   0x0001
#define  C_wObjectTableHasZde   0x0002

typedef struct tdstObjectsTableElement_
{
    MTH3D_tdstVector *p_stCustomZoom;
    void             *h_Target;
    unsigned long     uwChannelNumber;
    unsigned short    wTypeOfTarget;
    unsigned char     ucPhoneme;
    unsigned char     ucIntensity;
    unsigned char     ucExpression;
    unsigned char     _pad11[3];
} tdstObjectsTableElement;

typedef struct tdstObjectsTablesList_
{
    LST2_M_StaticElementDeclaration(tdxHandleToObjectsTablesList)
    tdstObjectsTableElement *d_stObjectsTable;
    tdstObjectsTableElement *d_stInitObjectsTable;
    unsigned short           wNumberOfElement;
    unsigned short           wZDxUsed;
} tdstObjectsTablesList;

/* 0x004193A0 */
void fn_vExchangeTwoObjectsInCurrentObjectsTable(HIE_tdxHandleToSuperObject p_stSuperObject
																								 ,unsigned short w_ObjectA ,unsigned short w_ObjectB);

/* 0x004194C0 */
extern ACP_tdxBool fn_bObjectTableHasZde (tdxHandleToObjectsTablesList _hObjectTableList);

/* 0x004194B0 */
extern tdxHandleToObjectsTableElement fn_d_hGetInitObjectsTable(tdxHandleToObjectsTablesList h_ObjectsTablesListElement);

/* 0x00419480 */
extern void fn_vReInitObjectTable(tdxHandleToObjectsTablesList hObjTableList);

/* 0x00419420 */
void __cdecl fn_vCopyObjectFromObjectTabletoAnother(tdxHandleToObjectsTablesList _hTargetTable, tdxHandleToObjectsTablesList _hSourceTable, unsigned short _uwTargetObject, unsigned short _uwSourceObject);

/* 0x00419460 */
unsigned short __cdecl fn_uwGetObjectTableNumberOfelements(tdxHandleToObjectsTablesList _hTargetTable);

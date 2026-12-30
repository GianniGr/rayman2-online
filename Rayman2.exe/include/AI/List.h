#ifndef RAYMAN2_AI_LIST_H
#define RAYMAN2_AI_LIST_H

#include "acp_base.h"
#include "HDL/HDL.h"
#include "HDL/GmtHandl.h"
#include "MEC/hMecMatC.h"
#include "GMT/GmtProto.h"
#include "GMT/GmtStruc.h"
#include "GMT/GmtFunct.h"

struct HIE_tdstSuperObject_;
struct AI_tdstAIModel_;
struct tdstFamilyList_;
struct tdstNodeInterpret_;

#define C_ucSizeOfMinimalList 2
#define C_ucSizeOfMaximalList 30
#define C_ucEndOfList 255

#define C_TypeOfPersoInList		struct HIE_tdstSuperObject_ *
#define C_SizeOfPersoInList		(sizeof (C_TypeOfPersoInList))

#define C_TypeOfList1			struct tdstList1_
#define C_SizeOfList1			(sizeof (C_TypeOfList1))

#define M_Min(a,b) (((a)>(b)) ? (b) : (a))

#define M_bListEmptyTest(p_List) (((p_List)->ucNbElt) == 0)
#define M_ucNbEltInList(p_List) ((p_List)->ucNbElt)
#define M_ucGetMaxSizeOfList(p_List) ((p_List)->ucMaxSize)
#define M_ClearList(p_List) (p_List)->ucNbElt = 0;
#define M_InitList(p_List, ucNbEltMax) \
{\
	M_ClearList(p_List);\
	(p_List)->ucMaxSize = ucNbEltMax;\
}

#define M_Init3List(p_List) (p_List)->ucNbElt = 3;

#define M_InitScanList(p_List, p_p_Perso) p_p_Perso=p_List->d_TabElt
#define M_EndingCondScanList(p_List, p_p_Perso) (p_p_Perso < (p_List->d_TabElt + p_List->ucNbElt))
#define M_GoNextScanList(p_List, p_p_Perso) p_p_Perso++

typedef enum tdePosInList_{
	E_pil_First,
	E_pil_Last,
	E_pil_StartedPos,
	E_pil_StartedPos3,
	E_pil_StartedPosMAx = (255+2 -E_pil_StartedPos)
}tdePosInList;

typedef char Bool;

typedef struct tdstList1_ {
	unsigned char ucNbElt;
	unsigned char ucMaxSize;
	struct HIE_tdstSuperObject_ *d_TabElt[1];
} tdstList1;

typedef struct tdstList_ {
	unsigned char ucNbElt;
	unsigned char ucMaxSize;
	struct HIE_tdstSuperObject_ *d_TabElt[C_ucSizeOfMaximalList];
} tdstList;

void fn_vPutInList (tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso);                                  /* 0x00483120 */
void fn_vInsertPersoAtPositionInList (tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso, unsigned char ucPosition); /* 0x00483150 */
Bool fn_bFindPersoInList(tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso);                              /* 0x004831D0 */
Bool fn_bFindModelInList(tdstList *p_List, AI_tdstAIModel *_p_stModel);                                /* 0x00483210 */
Bool fn_bFindFamilyInList(tdstList *p_List, struct tdstFamilyList_ *hFamily);                                  /* 0x00483260 */
Bool fn_bFindPersoAndDeleteInList (tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso);                    /* 0x004832B0 */
HIE_tdxHandleToSuperObject fn_p_stGetPersoInList(tdstList *p_List, unsigned char ucPosition);                /* 0x004838F0 */
void fn_vDeletePersoAtPositionInList (tdstList *p_List, unsigned char ucPosition);                             /* 0x00483340 */
void fn_vSortListByFamily(tdstList *p_List, struct tdstFamilyList_ *hFamily);                                  /* 0x004833D0 */
void fn_vSortListByModel(tdstList *p_List, AI_tdstAIModel *_p_stModel);                                /* 0x00483460 */
void fn_vUnionList (tdstList *p_ListA, tdstList *p_ListB, tdstList *p_ListC);                                  /* 0x00483510 */
void fn_vInterList (tdstList *p_ListA, tdstList *p_ListB, tdstList *p_ListC);                                  /* 0x004835D0 */
void fn_vDiffList (tdstList *p_ListA, tdstList *p_ListB, tdstList *p_ListC);                                   /* 0x00483640 */
void fn_vAddList (tdstList *p_ListA, tdstList *p_ListB);                                                       /* 0x004836C0 */

void fn_vAffectZddInList(tdstList *, HIE_tdxHandleToSuperObject , unsigned char, ACP_tdxIndex);                 /* 0x00483740 */
void fn_vAffectZdeInList(tdstList *, HIE_tdxHandleToSuperObject , unsigned char, ACP_tdxIndex, GMT_tdxMask uwMask); /* 0x004837A0 */
void fn_vAffectTypeZdeWithTypeZdeInList(tdstList *, HIE_tdxHandleToSuperObject , GMT_tdxMask xPersoMask, GMT_tdxMask xOthersMask); /* 0x00483810 */

unsigned char fn_ucAtLeastOnePersoInZdd(HIE_tdxHandleToSuperObject p_stPerso, unsigned char ucModulOrCharact, ACP_tdxIndex xZoneId); /* 0x00483870 */
unsigned char fn_ucAtLeastOnePersoInZde(HIE_tdxHandleToSuperObject p_stPerso, unsigned char ucModulOrCharact, ACP_tdxIndex xZoneId, GMT_tdxMask xMask); /* 0x004838B0 */

struct tdstNodeInterpret_ * fn_p_stListSelect(tdstList * p_List, char b_cInverse, struct tdstNodeInterpret_ *p_stTree );   /* 0x00483930 */
struct tdstNodeInterpret_ * fn_p_stListSort (tdstList * p_List, unsigned char ucWantedNbElt, char b_cIncrease, struct tdstNodeInterpret_ *p_stTree ); /* 0x004839D0 */

#endif

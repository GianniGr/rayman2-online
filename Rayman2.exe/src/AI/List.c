#include <string.h>
#include "AI.h"
#include "AI/AI_Struc.h"
#include "AI/AI_Erm.h"
#include "AI/List.h"
#include "ERM/CpaError.h"
#include "MTH/MTH_flt.h"
#include "GAM.h"
#include "GAM/PlayAnim.h"
#include "GAM/Actions/3dData.h"
#include "GAM/PhysiCol.h"
#include "GAM/ZdxStuff.h"

/* 0x00483120 */
void fn_vPutInList (tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso)

{
    if (p_List->ucNbElt < p_List->ucMaxSize){
        p_List->d_TabElt[p_List->ucNbElt++]=p_Perso;
    }
    else {
        M_AIFatalError(E_uwAIFatalPersoListFull);
    }
}

/* 0x00483150 */
void fn_vInsertPersoAtPositionInList (tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso, unsigned char ucPosition)

{
    unsigned char ucI;

    ucPosition = (unsigned char) M_Min (p_List->ucNbElt+1, ucPosition);

    if (p_List->ucNbElt < p_List->ucMaxSize){

        for (ucI=p_List->ucNbElt; ucI>ucPosition; ucI--){
            p_List->d_TabElt [ucI]= p_List->d_TabElt[ucI-1];
        }
        p_List->d_TabElt[ucPosition]=p_Perso;
        p_List->ucNbElt++;
    }
    else {
        M_AIFatalError(E_uwAIFatalPersoListFull);
    }
}

/* 0x004831D0 */
Bool fn_bFindPersoInList(tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso)

{
    unsigned char ucPosition;

    if (p_List->ucNbElt==0)
        return 0;

    for (ucPosition=0; (ucPosition < p_List->ucNbElt) && ( p_List->d_TabElt[ucPosition] != p_Perso); ucPosition++) {};
    return ((Bool) (ucPosition < p_List->ucNbElt) );
}

/* 0x00483210 */
Bool fn_bFindModelInList(tdstList *p_List, AI_tdstAIModel *_p_stModel)
{
    unsigned char ucPosition;

    if (p_List->ucNbElt==0)
        return 0;

    for (
      ucPosition=0;
      (ucPosition < p_List->ucNbElt)
        && ( AI_M_p_stGetAIModel(M_pstGetMindOfBrain(M_GetMSHandle(p_List->d_TabElt[ucPosition],Brain))) != _p_stModel );
      ucPosition++)
      {};
    return ((Bool) (ucPosition < p_List->ucNbElt) );
}

/* 0x00483260 */
Bool fn_bFindFamilyInList(tdstList *p_List, tdxHandleToFamilyList hFamily)
{
    unsigned char ucPosition;

    if (p_List->ucNbElt==0)
        return 0;

    for (
      ucPosition=0;
      (ucPosition < p_List->ucNbElt)
        && ( fn_h3dDataGetFamily( M_GetMSHandle( p_List->d_TabElt[ucPosition], 3dData) ) != hFamily );
      ucPosition++)
      {};
    return ((Bool) (ucPosition < p_List->ucNbElt) );
}

/* 0x004832B0 */
Bool fn_bFindPersoAndDeleteInList (tdstList *p_List, HIE_tdxHandleToSuperObject p_Perso)

{
    unsigned char ucI;
    unsigned char ucPosition;

    for (ucPosition=0; (ucPosition < p_List->ucNbElt) && (p_List->d_TabElt[ucPosition] != p_Perso); ucPosition++) {};

    if (p_List->d_TabElt[ucPosition] == p_Perso){

        for (ucI=ucPosition; ucI<=p_List->ucNbElt-2; ucI++){
            p_List->d_TabElt[ucI]= p_List->d_TabElt[ucI+1];
        }
        p_List->ucNbElt--;
        return 1;
    }
    else return 0;
}

/* 0x00483340 */
void fn_vDeletePersoAtPositionInList (tdstList *p_List, unsigned char ucPosition)

{
    unsigned char ucI;

    if (ucPosition == C_ucEndOfList) ucPosition = (unsigned char) (p_List->ucNbElt-1);

    if (ucPosition <= p_List->ucNbElt-1){

        for (ucI=ucPosition; ucI<=p_List->ucNbElt-2; ucI++){
            p_List->d_TabElt[ucI]= p_List->d_TabElt[ucI+1];
        }
        p_List->ucNbElt--;
    }
    else{
        /* 0x004833A3 */
        Erm_M_UpdateLastError(AI, C_ucErmDefaultChannel, E_uwAIFatalPbDeleteInPersoList, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, NULL);
    }
}

/* 0x004833D0 */
void fn_vSortListByFamily(tdstList *p_List, tdxHandleToFamilyList hFamily)
{
	unsigned char ucI, ucJ = 0;
	HIE_tdxHandleToSuperObject a_hSupObjElt[C_ucSizeOfMaximalList],hSupObjElt;
	tdxHandleToFamilyList hFamilyElt;

    for (ucI = 0; ucI < M_ucNbEltInList(p_List); ucI++)
	{
		hSupObjElt = p_List->d_TabElt[ucI];
		hFamilyElt = fn_h3dDataGetFamily(M_GetMSHandle(hSupObjElt,3dData));
		if (hFamilyElt == hFamily)
			a_hSupObjElt[ucJ++] = hSupObjElt;
    }

	M_ClearList(p_List);
    for (ucI = 0; ucI < ucJ; ucI++)
	{
		fn_vPutInList(p_List, a_hSupObjElt[ucI]);
	}
}

/* 0x00483460 */
void fn_vSortListByModel(tdstList *p_stList, AI_tdstAIModel *_p_stModel)
{
	HIE_tdxHandleToSuperObject	hPerso;
	unsigned char				ucPos = 0;
	HIE_tdxHandleToSuperObject a_hSupObjElt[C_ucSizeOfMaximalList];
	unsigned char ucI, ucJ = 0;

	hPerso = fn_p_stGetPersoInList(p_stList, ucPos);
	while(hPerso)
	{
		if
		(
			(M_GetMSHandle(hPerso,Brain))
			&&	(AI_M_p_stGetAIModel(M_pstGetMindOfBrain(M_GetMSHandle(hPerso,Brain))) == _p_stModel)
		)
			a_hSupObjElt[ucJ++] = hPerso;

		ucPos++;
		hPerso = fn_p_stGetPersoInList(p_stList, ucPos);
	}

	M_ClearList(p_stList);
    for (ucI = 0; ucI < ucJ; ucI++)
	{
		fn_vPutInList(p_stList, a_hSupObjElt[ucI]);
	}
}

/* 0x00483510 */
void fn_vUnionList (tdstList *p_ListA, tdstList *p_ListB, tdstList *p_ListC)

{
    unsigned char ucI, ucJ;
    HIE_tdxHandleToSuperObject p_Perso;

    for (ucI = 0; ucI < p_ListB->ucNbElt; ucI++)
    {
        fn_vPutInList(p_ListA, p_ListB->d_TabElt[ucI]);
    }

    for (ucI = 0; ucI < p_ListC->ucNbElt; ucI++){
        p_Perso = p_ListC->d_TabElt[ucI];

        for (	ucJ=0;
        (ucJ< p_ListB->ucNbElt) && (p_ListB->d_TabElt[ucJ] != p_Perso);
        ucJ++) {};
        if (p_ListB->d_TabElt[ucJ] != p_Perso)
        {
            fn_vPutInList(p_ListA,p_Perso);
        }
    }
}

/* 0x004835D0 */
void fn_vInterList (tdstList *p_ListA, tdstList *p_ListB, tdstList *p_ListC)

{
    unsigned char ucB, ucC;
    HIE_tdxHandleToSuperObject p_Perso;

    for (ucB=0; ucB<p_ListB->ucNbElt; ucB++)
    {
        p_Perso = p_ListB->d_TabElt[ucB];

        for (ucC=0; ucC<p_ListC->ucNbElt; ucC++)
        {
            if (p_ListC->d_TabElt[ucC] == p_Perso)
            {
                fn_vPutInList(p_ListA,p_Perso);
                break;
            }
        }
    }
}

/* 0x00483640 */
void fn_vDiffList (tdstList *p_ListA, tdstList *p_ListB, tdstList *p_ListC)

{
    unsigned char ucB, ucC;
    HIE_tdxHandleToSuperObject p_Perso;

    for (ucB=0; ucB<p_ListB->ucNbElt; ucB++)
    {
        p_Perso = p_ListB->d_TabElt[ucB];
        for (	ucC=0;
        (ucC< p_ListC->ucNbElt) && (p_ListC->d_TabElt[ucC] != p_Perso);
        ucC++) {};
        if (p_ListC->d_TabElt[ucC] != p_Perso)
        {
            fn_vPutInList(p_ListA,p_Perso);
        }
    }
}

/* 0x004836C0 */
void fn_vAddList (tdstList *p_ListA, tdstList *p_ListB)
{
    unsigned char ucA, ucB, ucSizeA;
    HIE_tdxHandleToSuperObject hPerso;

    ucSizeA = p_ListA->ucNbElt;
    for (ucB = 0; ucB < p_ListB->ucNbElt; ucB++)
    {
        hPerso = p_ListB->d_TabElt[ucB];

        for (ucA = 0; (ucA<ucSizeA) && p_ListA->d_TabElt[ucA] != hPerso; ucA++) {};

        if (p_ListA->d_TabElt[ucA] != hPerso)
        {
            fn_vPutInList(p_ListA,hPerso);
        }
    }
}

/* 0x00483740 */
HIE_tdxHandleToSuperObject g_a_hPersoInZone[C_ucSizeOfMaximalList];
void fn_vAffectZddInList(tdstList *p_List, HIE_tdxHandleToSuperObject p_stPerso,
						 unsigned char ucModulOrCharact, ACP_tdxIndex xZoneId)
{
    unsigned short uwI, uwNbDetectedPerso;
    M_ClearList(p_List);

    uwNbDetectedPerso = M_ucGetMaxSizeOfList(p_List);
    fn_vGetAllObjectsInZdd(p_stPerso, ucModulOrCharact, (unsigned char)xZoneId, g_a_hPersoInZone, &uwNbDetectedPerso);

    for (uwI=0; uwI < uwNbDetectedPerso; uwI++)
        fn_vPutInList(p_List, g_a_hPersoInZone[uwI]);
}

/* 0x004837A0 */
void fn_vAffectZdeInList(tdstList *p_List, HIE_tdxHandleToSuperObject p_stPerso,
						 unsigned char ucModulOrCharact, ACP_tdxIndex xZoneId, GMT_tdxMask xMask)
{
    unsigned short uwI, uwNbDetectedPerso;
    M_ClearList(p_List);

    uwNbDetectedPerso = M_ucGetMaxSizeOfList(p_List);
    fn_vGetAllCharactersInContactWithThisZde(p_stPerso, ucModulOrCharact, (unsigned char)xZoneId, g_a_hPersoInZone, &uwNbDetectedPerso, (unsigned short) xMask);

    for (uwI=0; uwI < uwNbDetectedPerso; uwI++)
        fn_vPutInList(p_List, g_a_hPersoInZone[uwI]);
}

/* 0x00483810 */
void fn_vAffectTypeZdeWithTypeZdeInList(tdstList *p_List, HIE_tdxHandleToSuperObject p_stPerso, GMT_tdxMask xPersoMask, GMT_tdxMask xOthersMask)
{
    unsigned short uwI, uwNbDetectedPerso;
    M_ClearList(p_List);

    uwNbDetectedPerso = M_ucGetMaxSizeOfList(p_List);
    fn_vThisTypeVsThisType(p_stPerso,xPersoMask,xOthersMask,g_a_hPersoInZone,&uwNbDetectedPerso);

    for (uwI=0; uwI < uwNbDetectedPerso; uwI++)
        fn_vPutInList(p_List, g_a_hPersoInZone[uwI]);
}

/* 0x00483870 */
unsigned char fn_ucAtLeastOnePersoInZdd(HIE_tdxHandleToSuperObject p_stPerso, unsigned char ucModulOrCharact, ACP_tdxIndex xZoneId)
{
	unsigned short uwNbDetectedPerso = 1;
    fn_vGetAllObjectsInZdd(p_stPerso, ucModulOrCharact, (unsigned char)xZoneId, g_a_hPersoInZone, &uwNbDetectedPerso);
	return((unsigned char) (uwNbDetectedPerso!=0));
}

/* 0x004838B0 */
unsigned char fn_ucAtLeastOnePersoInZde(HIE_tdxHandleToSuperObject p_stPerso, unsigned char ucModulOrCharact, ACP_tdxIndex xZoneId, GMT_tdxMask xMask)
{
	unsigned short uwNbDetectedPerso = 1;
    fn_vGetAllCharactersInContactWithThisZde(p_stPerso, ucModulOrCharact, (unsigned char)xZoneId, g_a_hPersoInZone, &uwNbDetectedPerso, (unsigned short) xMask);
	return((unsigned char) (uwNbDetectedPerso!=0));
}

/* 0x004838F0 */
HIE_tdxHandleToSuperObject fn_p_stGetPersoInList(tdstList *p_List, unsigned char ucPosition)

{

    if (p_List->ucNbElt==0)
        return NULL;

    if ((ucPosition>=p_List->ucNbElt) && (ucPosition!=C_ucEndOfList))
        return NULL;

    if (ucPosition==C_ucEndOfList)
        return p_List->d_TabElt[p_List->ucNbElt-1];
    else
        return p_List->d_TabElt[ucPosition];
}

/* 0x00483930 */
struct tdstNodeInterpret_ * fn_p_stListSelect(tdstList * p_List, char b_cInverse, struct tdstNodeInterpret_ *p_stTree)
{
    HIE_tdxHandleToSuperObject *p_p_stPerso;
    tdstList stWorkList;
    char b_cCondResult;
    struct tdstNodeInterpret_ * p_stTreeSv = p_stTree;
    tdstGetSetParam stParam;

    M_InitScanList(p_List, p_p_stPerso);
    M_ClearList (&stWorkList);
    /* FIX(BUGS.md#44): left to chance, and copied to the list below */
    stWorkList.ucMaxSize = p_List->ucMaxSize;
    while (M_EndingCondScanList(p_List, p_p_stPerso)){

		M_EvalOneParameter(*p_p_stPerso,p_stTree,p_stTreeSv,&stParam);
        b_cCondResult = (char) M_GetSetParam_lValue(&stParam);

        if (b_cCondResult ^ b_cInverse)
            fn_vPutInList (&stWorkList, *p_p_stPerso);

        M_GoNextScanList(p_List, p_p_stPerso);
    }

    memcpy (p_List, &stWorkList, sizeof (tdstList1) + (stWorkList.ucNbElt -1) * C_SizeOfPersoInList);
    return (p_stTree);
}

/* 0x004839D0 */
struct tdstNodeInterpret_ * fn_p_stListSort (tdstList * p_List, unsigned char ucWantedNbElt, char b_cIncrease, struct tdstNodeInterpret_ *p_stTree)
{
    HIE_tdxHandleToSuperObject *p_p_stPerso;
    HIE_tdxHandleToSuperObject p_stPerso;
    unsigned char ucI, ucJ;
    MTH_tdxReal a_xCriteraResult[C_ucSizeOfMaximalList];
    MTH_tdxReal *p_xCriteraResult;
    MTH_tdxReal xValue;
    unsigned char ucId = 0;
    struct tdstNodeInterpret_ * p_stTreeSv = p_stTree;
    tdstGetSetParam stParam;

    M_InitScanList(p_List, p_p_stPerso);
    p_xCriteraResult = a_xCriteraResult;

    while (M_EndingCondScanList(p_List, p_p_stPerso)){
		M_EvalOneParameter(*p_p_stPerso,p_stTree,p_stTreeSv,&stParam);
        *(p_xCriteraResult++) = M_ReturnParam_xValue(&stParam);
        M_GoNextScanList(p_List, p_p_stPerso);
    }

    if (b_cIncrease == 0)
	{
		xValue=MTH_C_InfinitMinus;
        for (ucI=0; (ucI < p_List->ucNbElt-1) && (ucI < ucWantedNbElt); ucI++)
		{
            for (ucJ = ucI; ucJ<p_List->ucNbElt; ucJ++)
			{
                if (a_xCriteraResult[ucJ]>xValue)
				{
                    xValue = a_xCriteraResult[ucJ];
                    ucId = ucJ;
                }
            }

            a_xCriteraResult[ucId] = a_xCriteraResult[ucI];

            p_stPerso = p_List->d_TabElt[ucId];
            p_List->d_TabElt[ucId] = p_List->d_TabElt[ucI];
            p_List->d_TabElt[ucI] = p_stPerso;
        }
    }
    else
	{

		xValue= MTH_C_InfinitPlus;
        for (ucI=0; (ucI < p_List->ucNbElt-1) && (ucI < ucWantedNbElt); ucI++)
		{
            for (ucJ = ucI; ucJ<p_List->ucNbElt; ucJ++)
			{
				if (a_xCriteraResult[ucJ]<xValue)
				{
                    xValue = a_xCriteraResult[ucJ];
                    ucId = ucJ;
                }
            }

			a_xCriteraResult[ucId] = a_xCriteraResult[ucI];
            p_stPerso = p_List->d_TabElt[ucId];
            p_List->d_TabElt[ucId] = p_List->d_TabElt[ucI];
            p_List->d_TabElt[ucI] = p_stPerso;
        }
    }
    p_List->ucNbElt = (unsigned char) M_Min(p_List->ucNbElt, ucWantedNbElt);
    return (p_stTree);
}

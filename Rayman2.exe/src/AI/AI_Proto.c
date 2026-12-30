



















#include <string.h>

#include "AI.h"
#include "AI/Action.h"
#include "AI/AI_Struc.h"
#include "AI/AI_Mmg.h"
#include "AI/AIMacros.h"
#include "AI/DsgMem.h"
#include "AI/AI_Proto.h"
#include "AI/ActConst.h"
#include "AI/ActTable.h"
#include "AI/StrIntel.h"
#include "AI/List.h"
#include "AI/ConvVar.h"
#include "SAI/SAI.h"
#include "GAM.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"

/* 0x004E9728 */
unsigned char AI_g_ucMemoryBlockUsed;

















void fn_vTestUnusedComport(void)
{
}




void __cdecl AI_fn_vMemoryLogFile(void *p_vPointer, unsigned char ucAction, char *szFile, unsigned long ulLine)
{
    (void)p_vPointer;
    (void)ucAction;
    (void)szFile;
    (void)ulLine;
}




void fn_vSecondPassOfMindLoading(AI_tdxHandleToMind p_stMind,ACP_tdxBool _bPersoInFix,enum tdeObjectTreeInit_ _eObjectInit)
{
    (void)p_stMind;
    (void)_bPersoInFix;
    (void)_eObjectInit;
}





















#define eDsgVarType_WayPoint        0x08
#define eDsgVarType_Perso           0x09
#define eDsgVarType_List            0x0A
#define eDsgVarType_Vector          0x0B
#define eDsgVarType_Comport         0x0C
#define eDsgVarType_Action          0x0D
#define eDsgVarType_GameMaterial    0x0F
#define eDsgVarType_PersoArray      0x12
#define eDsgVarType_VectorArray     0x13
#define eDsgVarType_FloatArray      0x14
#define eDsgVarType_IntegerArray    0x15
#define eDsgVarType_WayPointArray   0x16
#define eDsgVarType_TextArray       0x17


AI_tdstMind *__cdecl fn_pstAllocMind(void)
{
    AI_tdstMind *p_stMind = NULL;

#line 198 ".\\AIBase\\AI_Proto.c"
    M_AIAlloc(p_stMind, AI_tdstMind *, sizeof(AI_tdstMind));


    AI_M_SetAIModel(p_stMind, NULL);
    AI_M_SetIntelligence(p_stMind, NULL);
    AI_M_SetReflex(p_stMind, NULL);
    AI_M_SetDsgMem(p_stMind, NULL);

    AI_M_SetDoingIntel(p_stMind, 0);



    return p_stMind;
}

/* 0x00466770 */

void __cdecl fn_vFirstInitAIMemory(void)
{
    Erm_M_InitErrMsg(AI);
    Mmg_M_InitMmg(AI);


}








void __cdecl fn_vInitAIFixMemory(unsigned long ulSize)
{
    Mmg_M_InitSpecificBlock(AI, E_ucAIBlockFix, ulSize, C_ulDefaultMaxNbStaticMalloc, 4, C_BlockWithFreeFlag | C_Check_AlignementFlag | C_Check_OverflowFlag);
}




void __cdecl fn_vInitAILevelMemory(unsigned long ulSize)
{

    Mmg_M_InitSpecificBlock(AI, E_ucAIBlockLevel, ulSize, C_ulDefaultMaxNbStaticMalloc, 4, C_BlockWithFreeFlag | C_Check_AlignementFlag | C_Check_OverflowFlag);
}

void fn_vFreeAILevelMemory(void)
{
	Mmg_M_FreeBlock(AI, E_ucAIBlockLevel);
}




void fn_vDeleteAILevelMemory(void)
{
	Mmg_M_DeleteBlock(AI, E_ucAIBlockLevel);
}




void AI_fn_vAIUseFixMemory(void)
{
 AI_g_ucMemoryBlockUsed = E_ucAIBlockFix;
}

void AI_fn_vAIUseLevelMemory(void)
{
 AI_g_ucMemoryBlockUsed = E_ucAIBlockLevel;
}

/* 0x4B9B4C */
unsigned char AI_g_ucDynamicAlloc = FALSE;

void *AI_fn_p_vTrueAlloc(unsigned long ulSize)
{
 void *p_vPointer = NULL;

 M_AIChooseMemoryBlock();

 if (AI_g_ucDynamicAlloc||(p_vPointer = Mmg_fn_p_vAlloc4Ch(ulSize,C_ucMmgDefaultChannel))==NULL)
 {
 }
 memset(p_vPointer,0,ulSize);

 return (p_vPointer);
}


void AI_fn_vTrueFree(void *p_vPointer)
{
 M_AIChooseMemoryBlock();
 Mmg_fn_vFree4Ch(p_vPointer,C_ucMmgDefaultChannel);
}








/* 0x004668e0 */





void fn_vInitAI(ACP_tdxBool _bLoadSnapShot)
{

	g_ucNewActionReturn = C_ACTION_ENGINE_NOTDEFINED;
	g_ucUseDefaultActionReturn = TRUE;


}






ACP_tdxBool __cdecl fn_bDoIntelligencePerso(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
	AI_tdstMind *p_stPerso = AI_M_stGetMindOfSuperObj(p_SuperObjPerso);
	AI_M_SetDoingIntel(p_stPerso, 1);


	if (AI_M_p_stGetIntelligence(p_stPerso)!=NULL)
	{
		return fn_bIntelligenceEngine(p_SuperObjPerso, AI_M_p_stGetIntelligence(p_stPerso));
	}
	else
		return FALSE;
}






ACP_tdxBool __cdecl fn_bDoReflexPerso(HIE_tdxHandleToSuperObject p_SuperObjPerso)
{
	AI_tdstMind *p_stPerso = AI_M_stGetMindOfSuperObj(p_SuperObjPerso);

	AI_M_SetDoingIntel(p_stPerso, 0);


	if (AI_M_p_stGetReflex(p_stPerso)!=NULL)
	{
		return fn_bIntelligenceEngine(p_SuperObjPerso, AI_M_p_stGetReflex(p_stPerso));
	}
	else
		return FALSE;
}








void __cdecl fn_vReinitDesignerVariablesWithFlags(AI_tdxHandleToMind p_stMind, tdeObjectTreeInit eObjIniType)
{
    if (p_stMind != NULL)
    {

        if (M_GetDsgMem(p_stMind)!=NULL)
        {
            char *ptrSrc=NULL;
            char *ptrDst=M_GetDsgMemBuffer(p_stMind);
            unsigned char ucVarId;


            if (M_GetDsgMemBufferInit(p_stMind)==NULL)
            {

                ptrSrc=M_GetDsgMemDefaultInit(p_stMind);
            }
            else
            {

                ptrSrc=M_GetDsgMemBufferInit(p_stMind);
            }


            for (ucVarId=0;ucVarId<M_GetNbDsgVar(p_stMind);ucVarId++)
            {
                tdeDsgVarTypeId eDsgVarType=M_GetDsgVarType(p_stMind,ucVarId);


                if (eDsgVarType == eDsgVarType_List)
                {
                    tdstList *p_stDstList=(tdstList*) ( (char*) (ptrDst+M_GetDsgVarOffset(p_stMind,ucVarId)) );
                    tdstList *p_stSrcList=(tdstList*) ( (char*) (ptrSrc+M_GetDsgVarOffset(p_stMind,ucVarId)) );

                    M_InitList(p_stDstList,M_ucGetMaxSizeOfList(p_stSrcList));
                }

                else
                {
                    tdeObjectTreeInit eFlags = M_GetDsgVarInitType(p_stMind, ucVarId);


                    if (eObjIniType <= eFlags)
                    {

                        unsigned long ulMyVarOffset = M_GetDsgVarOffset(p_stMind, ucVarId);
                        unsigned long ulMyVarSize;

                        if (fn_GetDsgVarType(eDsgVarType) == E_vt_Array)
                        {
                            tdstArray *p_stArray = (tdstArray *)M_GetDsgVarAddrDefault(p_stMind, ucVarId);
                            ulMyVarSize=fn_ulSizeOfDsgVar(eDsgVarType,M_ARRAY_SIZE(p_stArray));
                        }
                        else
                            ulMyVarSize = fn_ulSizeOfDsgVar(eDsgVarType, 0);
                        memcpy(ptrDst + ulMyVarOffset, ptrSrc + ulMyVarOffset, ulMyVarSize);
                    }
                }
            }
        }
    }
}












void __cdecl ReinitDesignerVariables(AI_tdxHandleToMind p_stMind)
{





















	if (p_stMind!=NULL)
	{

		if (M_GetDsgMem(p_stMind)!=NULL)
		{
			char *ptrSrc=NULL;
			char *ptrDst=M_GetDsgMemBuffer(p_stMind);
			unsigned char ucVarId;


			if (M_GetDsgMemBufferInit(p_stMind)==NULL)
			{

				ptrSrc=M_GetDsgMemDefaultInit(p_stMind);
			}
			else
			{

				ptrSrc=M_GetDsgMemBufferInit(p_stMind);
			}


			for (ucVarId=0;ucVarId<M_GetNbDsgVar(p_stMind);ucVarId++)
			{
				tdeDsgVarTypeId		eDsgVarType	= M_GetDsgVarType(p_stMind,ucVarId);
				tdeObjectTreeInit	eFlags		= M_GetDsgVarInitType(p_stMind,ucVarId);

				if (eFlags != OTI_WhenGameStart)
				{

					unsigned long ulMyVarOffset=M_GetDsgVarOffset(p_stMind,ucVarId);
					unsigned long ulMyVarSize;

					if (fn_GetDsgVarType(eDsgVarType)==E_vt_Array)
					{
						 tdstArray *p_stArray=(tdstArray*) M_GetDsgVarAddrDefault(p_stMind,ucVarId);
						 ulMyVarSize=fn_ulSizeOfDsgVar(eDsgVarType,M_ARRAY_SIZE(p_stArray));
					}
					else
						ulMyVarSize=fn_ulSizeOfDsgVar(eDsgVarType,0);
					memcpy(ptrDst + ulMyVarOffset,ptrSrc + ulMyVarOffset,ulMyVarSize);
				}
			}
		}
	}


}







void __cdecl fn_vInsertDsgvarOneDsgVarInSAI(char *p_MyVarAddr,
                                            tdeDsgVarTypeId eDsgVarType,
                                            SAI_tdeFlags eFlags)
{
    switch (eDsgVarType)
    {

        case eDsgVarType_WayPoint:
        case eDsgVarType_Comport:
        case eDsgVarType_Action:
        case eDsgVarType_Perso:
        case eDsgVarType_GameMaterial:
            SAI_fn_bInsertPointerInTable((void *)p_MyVarAddr, eFlags);
            break;
        case eDsgVarType_List:

            break;
        case eDsgVarType_PersoArray:
        case eDsgVarType_VectorArray:
        case eDsgVarType_FloatArray:
        case eDsgVarType_IntegerArray:
        case eDsgVarType_WayPointArray:
        case eDsgVarType_TextArray:

            break;
        default:
            SAI_fn_bInsertArrayInTable((void *)p_MyVarAddr, fn_ulSizeOfDsgVar(eDsgVarType, 0), eFlags);
            break;
    }
}







void __cdecl AI_fn_vInsertDsgVarInSAI(AI_tdstMind *p_stMind)
{


  if (p_stMind!=NULL)
  {

	if ( (AI_M_p_stGetDsgMem(p_stMind) != NULL) && (AI_M_p_stGetDsgVar(p_stMind)!=NULL) )
	{
	  unsigned char ucVarId;

	  for (ucVarId=0;ucVarId<M_GetNbDsgVar(p_stMind);ucVarId++)
	  {
		SAI_tdeFlags eFlags=M_GetDsgVarSaveType(p_stMind,ucVarId);

		if (eFlags!=(SAI_tdeFlags) 0)
		{

		  char *p_MyVarAddr=(char*) M_GetDsgVarAddr(p_stMind,ucVarId);
		  tdeDsgVarTypeId eDsgVarType=M_GetDsgVarType(p_stMind,ucVarId);


		  if (fn_GetDsgVarType(eDsgVarType)==E_vt_Array)
		  {
			unsigned char ucIndex=0;
			tdstArray *p_stArray=(tdstArray*) p_MyVarAddr;
			tdeDsgVarTypeId eDsgVarTypeId=M_ARRAY_TYPE(p_stArray);

			for (ucIndex=0;ucIndex<M_ARRAY_SIZE(p_stArray);ucIndex++)
			{
				p_MyVarAddr=(char*) M_ARRAY_ELEMENT(p_stArray,ucIndex);
				fn_vInsertDsgvarOneDsgVarInSAI(p_MyVarAddr,eDsgVarTypeId,eFlags);
			}
		  }
		  else
		  {
			fn_vInsertDsgvarOneDsgVarInSAI(p_MyVarAddr,eDsgVarType,eFlags);
		  }
		}
	  }
	}
  }



}







void __cdecl fn_vReinitAIComport(AI_tdxHandleToMind p_stMind)
{

    fn_vSetUltraOperatorPerso(NULL, NULL);

    if (p_stMind != NULL)
    {
        tdstIntelligence *p_stReflexOrIntelligence;


        if ((p_stReflexOrIntelligence = AI_M_p_stGetIntelligence(p_stMind)) != NULL)
        {
            fn_vReinitComport(p_stReflexOrIntelligence);
        }


        if ((p_stReflexOrIntelligence = AI_M_p_stGetReflex(p_stMind)) != NULL)
        {
            fn_vReinitComport(p_stReflexOrIntelligence);
        }
    }
}







void __cdecl fn_vReinitAI(AI_tdxHandleToMind p_stMind)
{
    if (p_stMind != NULL)
    {
        fn_vReinitAIComport(p_stMind);
        ReinitDesignerVariables(p_stMind);
    }
}






void __cdecl fn_vReinitAIComportWithFlags(AI_tdxHandleToMind p_stMind, tdeObjectTreeInit eObjIniType)
{
    fn_vReinitAIComport(p_stMind);
}





void __cdecl fn_vReinitAIWithFlags(AI_tdxHandleToMind p_stMind, tdeObjectTreeInit eObjIniType)
{
    if (p_stMind != NULL)
    {

        fn_vReinitAIComportWithFlags(p_stMind, eObjIniType);


        fn_vReinitDesignerVariablesWithFlags(p_stMind, eObjIniType);
    }
}







char *__cdecl fn_p_cSimulateAllocDsgMemBuffer(char **p_ptr,
                                                 unsigned long ulSize)
{
  char *p_cDsgMemBuffer=NULL;
  p_cDsgMemBuffer=(char*) (*p_ptr);
  (*p_ptr)+=ulSize*sizeof(char);

  memset(p_cDsgMemBuffer,0,ulSize);
  return(p_cDsgMemBuffer);
}







tdstDsgMem *__cdecl fn_p_stSimulateAllocDsgMem(
    char **p_ptr, tdstDsgVar **p_p_stDsgVar, unsigned long ulSize)
{
  tdstDsgMem *p_stDsgMem=NULL;
  p_stDsgMem=(tdstDsgMem*) (*p_ptr);
  memset(*p_ptr,0,sizeof(tdstDsgMem));
  (*p_ptr)+=sizeof(tdstDsgMem);


  p_stDsgMem->p_p_stDsgVar=p_p_stDsgVar;


  p_stDsgMem->p_cDsgMemBufferInit=NULL;


  p_stDsgMem->p_cDsgMemBuffer=fn_p_cSimulateAllocDsgMemBuffer(p_ptr,ulSize);
  return(p_stDsgMem);
}






tdstActionTableEntry *__cdecl fn_p_stSimulateAllocActionTableEntry(
    char **p_ptr,
    unsigned char ucActionTableNbEntry)
{
  tdstActionTableEntry *p_stActionTableEntry=NULL;
  p_stActionTableEntry=(tdstActionTableEntry*) (*p_ptr);
  memset(*p_ptr,0,ucActionTableNbEntry*sizeof(tdstActionTableEntry));
  (*p_ptr)+=(ucActionTableNbEntry*sizeof(tdstActionTableEntry));
  return(p_stActionTableEntry);
}







tdstActionTable *__cdecl fn_p_stSimulateAllocActionTable(
    char **p_ptr,
    unsigned char ucActionTableNbEntry)
{

  tdstActionTable *p_stActionTable=NULL;
  tdstActionTableEntry *p_stEntry=NULL;

  unsigned char ucNEntry;



	if(ucActionTableNbEntry!=0)
	{
  p_stActionTable=(tdstActionTable*) (*p_ptr);
  memset(*p_ptr,0,sizeof(tdstActionTable));
  (*p_ptr)+=sizeof(tdstActionTable);
	}
	else
	{
		return NULL;
	}



  M_TableNbEntries(p_stActionTable)=ucActionTableNbEntry;
  M_TableEntry(p_stActionTable)=fn_p_stSimulateAllocActionTableEntry(p_ptr,ucActionTableNbEntry);

  p_stActionTable->ucNbEntriesUsed=0;
  p_stActionTable->ucCurrentEntry=0;

  for (ucNEntry=0,p_stEntry=M_TableEntry(p_stActionTable);ucNEntry<ucActionTableNbEntry;ucNEntry++,p_stEntry++)
  {
	p_stEntry -> bUseDefaultActionReturn	= g_ucUseDefaultActionReturn;
	p_stEntry -> ucNewActionReturn			= g_ucNewActionReturn;
  }


  return(p_stActionTable);

}









tdstIntelligence *__cdecl fn_p_stSimulateAllocIntelligence(
    char **p_ptr, tdstScriptAI **p_p_stScriptAI,
    unsigned char ucActionTableNbEntry)
{
   tdstIntelligence *p_stIntelligence=NULL;

   if (M_GetScriptAINbComport(*p_p_stScriptAI)!=0)
   {
	 p_stIntelligence=(tdstIntelligence *) (*p_ptr);
	 memset(*p_ptr,0,sizeof(tdstIntelligence));
	 (*p_ptr)+=sizeof(tdstIntelligence);


	 p_stIntelligence->p_p_stScriptAI=p_p_stScriptAI;


	 M_GetNoComportInit(p_stIntelligence)=M_GetScriptAINoComportInitDefault(*p_p_stScriptAI);

	 M_ActionTable(p_stIntelligence)=fn_p_stSimulateAllocActionTable(p_ptr,ucActionTableNbEntry);



   }

   return(p_stIntelligence);
}

void __cdecl fn_vSimulateMindAllocationFromAnotherMind(AI_tdxHandleToMind p_stMindSrc,
                                                       AI_tdxHandleToMind p_stMindDst)
{
    if ((p_stMindSrc != NULL) && (p_stMindDst != NULL))
    {
        AI_tdstAIModel      *p_stLoadedAIModel;
        AI_tdstMind         *p_stLoadedMind = p_stMindDst;
        tdstScriptAI    **p_p_stScriptAI = NULL;
        tdstIntelligence *p_stIntelligenceOrReflex = NULL;

        char *ptr = (char *)(p_stMindDst + 1);


        p_stLoadedAIModel = AI_M_p_stGetAIModel(p_stMindSrc);
        AI_M_SetAIModel(p_stLoadedMind, p_stLoadedAIModel);


        p_p_stScriptAI = &AI_M_p_stGetIntelligenceScriptAIModel(p_stLoadedAIModel);
        if (*p_p_stScriptAI != NULL)
        {
            AI_M_SetIntelligence(p_stLoadedMind,
                fn_p_stSimulateAllocIntelligence(&ptr,
                p_p_stScriptAI,
                M_GetScriptAIActionTableNbEntry(*p_p_stScriptAI)
                )
                );
            p_stIntelligenceOrReflex=AI_M_p_stGetIntelligence(p_stMindSrc);
            if (p_stIntelligenceOrReflex!=NULL)
            {
                M_GetNoComportInit(AI_M_p_stGetIntelligence(p_stLoadedMind))=M_GetNoComportInit(p_stIntelligenceOrReflex);
            }
        }
        else
        {
            AI_M_SetIntelligence(p_stLoadedMind,NULL);
        }

        p_stIntelligenceOrReflex=AI_M_p_stGetIntelligence(p_stMindSrc);
        if (p_stIntelligenceOrReflex!=NULL)
        {
            M_GetNoComportInit(AI_M_p_stGetIntelligence(p_stLoadedMind))=M_GetNoComportInit(p_stIntelligenceOrReflex);
        }


        p_p_stScriptAI=&AI_M_p_stGetReflexScriptAIModel(p_stLoadedAIModel);
        if (*p_p_stScriptAI!=NULL)
        {
            AI_M_SetReflex(p_stLoadedMind,
                fn_p_stSimulateAllocIntelligence(&ptr,
                p_p_stScriptAI,
                M_GetScriptAIActionTableNbEntry(*p_p_stScriptAI)
                )
                );

            p_stIntelligenceOrReflex=AI_M_p_stGetReflex(p_stMindSrc);
            if (p_stIntelligenceOrReflex != NULL)
            {
                M_GetNoComportInit(AI_M_p_stGetReflex(p_stLoadedMind))=M_GetNoComportInit(p_stIntelligenceOrReflex);
            }
        }
        else
        {
            AI_M_SetReflex(p_stLoadedMind,NULL);
        }



        M_GetDsgMem(p_stLoadedMind)=NULL;
        if (AI_M_p_stGetDsgVar(p_stLoadedMind) != NULL)
        {
            if (M_GetDsgVarSize(p_stLoadedMind)!=0)
            {
                AI_M_p_stGetDsgMem(p_stLoadedMind)=fn_p_stSimulateAllocDsgMem(&ptr,&AI_M_p_stGetDsgVar(p_stLoadedMind),M_GetDsgVarSize(p_stLoadedMind) );
                M_GetDsgVar(p_stLoadedMind)=M_GetDsgVar(p_stMindSrc);


                if (M_GetDsgMemBufferInit(p_stMindSrc)!=NULL)
                {
                    M_GetDsgMemBufferInit(p_stLoadedMind)=fn_p_cSimulateAllocDsgMemBuffer(&ptr,M_GetDsgVarSize(p_stLoadedMind));


                    memcpy(M_GetDsgMemBufferInit(p_stLoadedMind),M_GetDsgMemBufferInit(p_stMindSrc),M_GetDsgVarSize(p_stLoadedMind));
                }
            }
        }


        p_stIntelligenceOrReflex=AI_M_p_stGetIntelligence(p_stLoadedMind);
        if(p_stIntelligenceOrReflex)
        {
            M_GetCurrentComport(p_stIntelligenceOrReflex) = (tdstComport *)M_GetNoComportInit(p_stIntelligenceOrReflex);
            M_GetPrevComport(p_stIntelligenceOrReflex) = M_GetCurrentComport(p_stIntelligenceOrReflex);
        }

        p_stIntelligenceOrReflex=AI_M_p_stGetReflex(p_stLoadedMind);
        if (p_stIntelligenceOrReflex)
        {
            M_GetCurrentComport(p_stIntelligenceOrReflex) = (tdstComport *)M_GetNoComportInit(p_stIntelligenceOrReflex);
            M_GetPrevComport(p_stIntelligenceOrReflex) = M_GetCurrentComport(p_stIntelligenceOrReflex);
        }

        if (M_GetDsgMem(p_stLoadedMind)!=NULL)
        {

            if (M_GetDsgMemBufferInit(p_stLoadedMind)==NULL)
            {

                memcpy(M_GetDsgMemBuffer(p_stLoadedMind),M_GetDsgMemDefaultInit(p_stLoadedMind),M_GetDsgVarSize(p_stLoadedMind));
            }
            else
            {

                memcpy(M_GetDsgMemBuffer(p_stLoadedMind),M_GetDsgMemBufferInit(p_stLoadedMind),M_GetDsgVarSize(p_stLoadedMind));
            }
        }
    }
}

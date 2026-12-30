#include "acp_base.h"
#include "cpa_std.h"
#include <stdint.h>

#include "ERM/CpaError.h"

#define __DeclareGlobalVariableErrMmg_h__
#include "MMG/ErrMmg.h"
#undef __DeclareGlobalVariableErrMmg_h__

#define __DeclareGlobalVariableInCpaMmg_h__
#include "MMG/CpaMmg.h"
#undef __DeclareGlobalVariableInCpaMmg_h__

#include "MMG/PrivMmg.h"

#include "SND/snddef.h"
/* System memory of the MMG blocks from the C runtime (docs/PLAN.md Phase 5, step 3) */
#include <stdlib.h>
#define CPA_MALLOC(size)	malloc(size)
#define CPA_FREE(ptr)		free(ptr)

void * fn_p_vDynAlloc			(unsigned long ulSize, unsigned char ucChannel);
void fn_vDynFree				(void *p_vMemBlock, unsigned char ucChannel);
void * fn_p_vDynRealloc			(void *p_vMemBlock, unsigned long ulSize, unsigned char ucChannel);
void * fn_p_vStaAlloc			(unsigned long ulSize, unsigned char ucChannel);
void fn_vStaFree				(void *p_vMemBlock, unsigned char ucChannel);
void * fn_p_vStaRealloc			(void *p_vMemBlock, unsigned long ulSize, unsigned char ucChannel);
void fn_vSortMallocInfoTable	(tdstMallocInfo * p_stMyMallocInfo, unsigned long ulSizeTable);

#include <string.h>

#include "TMP/TmpMem.h"
unsigned char TMP_g_ucMemoryBlock;
TypeCriticalSection g_csMmg;   /* 0x50B0C0 */

/* 0x0050B0C0 */
void __cdecl Mmg_fn_vTestMallocIntegrityAt(void *p_vMemBlock)
{
    (void)p_vMemBlock;
}

void __cdecl Mmg_fn_cCheckAlignmentValidity(void)
{
}

/* 0x4423B0 */
void Mmg_fn_vWriteOverflowCheckKey (char * p_cTarget){
		char * p_cScan;
		char * p_cSource;
		unsigned long ulOverflowCheckKey = C_ulOverflowCheckKey;

		for (p_cScan = p_cTarget, p_cSource = (char*) (&ulOverflowCheckKey);
				p_cScan < p_cTarget+sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree);
				p_cScan++, p_cSource++){
			*p_cScan = *p_cSource;
		}
}

/* 0x4423E0 */
char Mmg_fn_b_cIsItEqualToOverflowCheckKey (char * p_cTarget){
		char * p_cScan;
		char * p_cSource;
		unsigned long ulOverflowCheckKey = C_ulOverflowCheckKey;

		for (p_cScan = p_cTarget, p_cSource = (char*) (&ulOverflowCheckKey);
				p_cScan < p_cTarget+sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree);
				p_cScan++, p_cSource++){
			if (*p_cScan != *p_cSource) break;
		}
		return ((char) (p_cScan == p_cTarget+sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree)));
}

/* 0x00442420 */
void Mmg_fn_vInitSpecificBlock (unsigned char _ucBlockId, unsigned char _ucModuleId,
                                struct tdstBlockInfoPriv_ *_p_stMyBlocksInfo, unsigned long _ulSize,
                                unsigned long _ulMaxNbStaticMalloc, unsigned char _ucAlignment,
                                unsigned char _ucMode)
{

        char * p_cBegin;
        unitAlloc ulI; /* an address: the allocation unit's size (pointer-sized on the 64-bit targets) */
        unitAlloc * p_uaPtr;
		struct tdstBlockInfoPriv_ *p_stMyBlockInfo = _p_stMyBlocksInfo+_ucBlockId;
		unsigned char ucAlignment;
		char * szErrTxt = NULL;

		if (!(_ucMode & C_BlockWithoutFreeFlag)){
			ucAlignment = C_uwAllocSize;
		}
		else {
			ucAlignment = _ucAlignment;
			Mmg_M_BigBoundSize (_ulSize, ucAlignment);
			_ulSize+=sizeof(tdstInformationHeaderOfBolckWithoutFree);
		}

		Mmg_M_BigBoundSize (_ulSize, ucAlignment);

        p_cBegin = (char *)CPA_MALLOC(_ulSize);

        ulI = (unitAlloc) p_cBegin;

        Mmg_M_BigBoundSize (ulI, ucAlignment);

        if (p_cBegin != (char *) ulI){

			Mmg_M_UpdateLastError (E_uwMmgPbAlignmentBlock, szErrTxt);
        }

        if (p_cBegin  == NULL){

				Mmg_M_UpdateLastError (E_uwMmgPbAllocateBlock, NULL);

        }
		else{

			p_stMyBlockInfo->p_cBeginBlock = p_cBegin;

			p_stMyBlockInfo->p_cEndBlock = p_cBegin + _ulSize - 1;
			if (!(_ucMode & C_BlockWithoutFreeFlag)){
				p_stMyBlockInfo->p_cFirstFree = p_cBegin;
				p_stMyBlockInfo->p_cMaxMem = p_cBegin;

				p_uaPtr = (unitAlloc *) p_cBegin ;
				*p_uaPtr = (unitAlloc) (_ulSize >> C_uwShiftAllocSize );
				*(p_uaPtr+1) = (unitAlloc) 0;

				if (_ucMode & C_FillTheBlockWithCleanKeyFlag){
					for (p_uaPtr = ((unitAlloc*) (p_cBegin)) +C_ucFreeHeaderSize , _ulSize -= (ucAlignment<<1); _ulSize > 0; _ulSize= _ulSize - ucAlignment,p_uaPtr++) {
							*p_uaPtr = C_uaCleanKey;
					}
				}

			}

			else{

            unitAlloc lTemporaryValue; /* an address: the allocation unit's size (pointer-sized on the 64-bit targets) */

				tdstInformationHeaderOfBolckWithoutFree *p_stInfoBlockHeader;
				p_stMyBlockInfo->p_cMaxMem = p_cBegin+sizeof(tdstInformationHeaderOfBolckWithoutFree);
            lTemporaryValue = (unitAlloc)p_stMyBlockInfo->p_cMaxMem;
				Mmg_M_BigBoundSize (lTemporaryValue, ucAlignment);
				p_stMyBlockInfo->p_cMaxMem = (char*)lTemporaryValue;

				p_stMyBlockInfo->p_cMaxMem-=1;

				p_stMyBlockInfo->p_cFirstFree = C_FirstFreeValueForBlockWithoutFree;

				if (_ucMode & C_FillTheBlockWithCleanKeyFlag){
					for (p_cBegin = p_stMyBlockInfo->p_cMaxMem+1; p_cBegin <= p_stMyBlockInfo->p_cEndBlock; p_cBegin++){
							*p_cBegin = (char)C_uaCleanKeyForBlockWithoutFree;
					}
				}

				p_stInfoBlockHeader = (tdstInformationHeaderOfBolckWithoutFree*) p_stMyBlockInfo->p_cBeginBlock;

				ulI = sizeof(tdstInformationHeaderOfBolckWithoutFree);
				Mmg_M_BigBoundSize (ulI, ucAlignment);
				p_stInfoBlockHeader->ucBoundededHeaderSize = (unsigned char) ulI;

				p_stInfoBlockHeader->ucAlignment = ucAlignment;
				p_stInfoBlockHeader->ucMode = _ucMode;

				if ((p_stMyBlockInfo->p_cEndBlock - p_stMyBlockInfo->p_cMaxMem)>= (long)sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree)){
					Mmg_fn_vWriteOverflowCheckKey(p_stMyBlockInfo->p_cMaxMem+1);
				}

			}

		}

}

/* 0x004425d0 */
void Mmg_fn_vFreeBlock (unsigned char ucBlockId, unsigned char ucModuleId, struct tdstBlockInfoPriv_ *p_stMyBlocksInfo){

        char * p_cBegin;
        unitAlloc * p_uaPtr;
		struct tdstBlockInfoPriv_ *p_stMyBlockInfo = p_stMyBlocksInfo+ucBlockId;

        p_cBegin = p_stMyBlockInfo->p_cBeginBlock;

		if (p_stMyBlockInfo->p_cFirstFree != C_FirstFreeValueForBlockWithoutFree){

			p_uaPtr = (unitAlloc *) p_cBegin ;
			*p_uaPtr = (unitAlloc) (((unitAlloc)(p_stMyBlockInfo->p_cEndBlock - p_cBegin + 1))>> C_uwShiftAllocSize );
			p_uaPtr ++;
			*p_uaPtr = (unitAlloc) 0;

			p_stMyBlockInfo->p_cFirstFree = p_cBegin;
			p_stMyBlockInfo->p_cMaxMem = p_cBegin-1;

		}
		else
		{
			tdstInformationHeaderOfBolckWithoutFree *p_stInfoBlockHeader;

			p_stInfoBlockHeader = (tdstInformationHeaderOfBolckWithoutFree*) p_cBegin;
			p_stMyBlockInfo->p_cMaxMem = p_cBegin + p_stInfoBlockHeader->ucBoundededHeaderSize-1;

			if (p_stInfoBlockHeader->ucMode & C_FillTheBlockWithCleanKeyFlag){
				for (p_cBegin = p_stMyBlockInfo->p_cMaxMem+1; p_cBegin <= p_stMyBlockInfo->p_cEndBlock; p_cBegin++){
						*p_cBegin = (char) C_uaCleanKeyForBlockWithoutFree;
				}
			}

			if ((p_stInfoBlockHeader->ucMode & C_Check_OverflowFlag) &&
				(p_stMyBlockInfo->p_cEndBlock - p_stMyBlockInfo->p_cMaxMem)>= (long)sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree)){
				Mmg_fn_vWriteOverflowCheckKey(p_stMyBlockInfo->p_cMaxMem+1);
			}

		}

}

/* 0x00442650 */
void Mmg_fn_vDeleteBlock (unsigned char ucBlockId, unsigned char ucModuleId, struct tdstBlockInfoPriv_ *p_stMyBlocksInfo){

		struct tdstBlockInfoPriv_ *p_stMyBlockInfo = p_stMyBlocksInfo+ucBlockId;

		CPA_FREE (p_stMyBlockInfo->p_cBeginBlock);

		p_stMyBlockInfo->p_cBeginBlock = C_p_cBlockNotValidKey;

}

void * fn_p_vDynAlloc (unsigned long ulSize, unsigned char ucChannel){

        unitAlloc *p_uaMalloc;

        /* the address, whole (unsigned long has 4 bytes on Windows x64) */
        unitAlloc ulMalloc;

        if (ulSize == 0){

                return NULL;
        }

		Mmg_MEnterCriticalSection();

        Mmg_M_BigBoundSize (ulSize, C_uwAllocSize);
        ulSize >>= C_uwShiftAllocSize;
        ulSize += (C_ucMallocHeaderSize + C_ucMallocFooterSize);

        p_uaMalloc = (unitAlloc *) CPA_MALLOC (ulSize<<C_uwShiftAllocSize);
        ulMalloc = (unitAlloc) p_uaMalloc;

        Mmg_M_BigBoundSize (ulMalloc, C_uwAllocSize);
        if (p_uaMalloc != (unitAlloc *) ulMalloc){
			Mmg_M_UpdateLastErrorWithCurrentModeInfo (E_uwMmgPbDynAllacationAlignment, NULL, ucChannel);
        }

        if (p_uaMalloc == NULL){
			Mmg_M_UpdateLastErrorWithCurrentModeInfo (E_uwMmgPbDynAllacateMemory, NULL, ucChannel);
				Mmg_MLeaveCriticalSection();
                return (NULL);
        }

        *p_uaMalloc = (unitAlloc)ulSize;

		Mmg_MLeaveCriticalSection();
        return ( (void *) (p_uaMalloc + C_ucMallocHeaderSize) );

}

void fn_vDynFree (void *p_vMemBlock, unsigned char ucChannel){

		Mmg_MEnterCriticalSection();

		{

			CPA_FREE (((unitAlloc *)p_vMemBlock) - C_ucMallocHeaderSize);

		}
		Mmg_MLeaveCriticalSection();

}

/* 0x00442770 */
void *__cdecl fn_p_vDynRealloc(void *p_vMemBlock, unsigned long ulSize, unsigned char ucChannel)
{
        unitAlloc *p_uaTmp, *p_uaSizeMalloc;
        long lDiffSize;

		Mmg_MEnterCriticalSection();

		{
			if (ulSize == 0){

					fn_vDynFree (p_vMemBlock, ucChannel);
					Mmg_MLeaveCriticalSection();
					return ((void * )0);
			}

			Mmg_M_BigBoundSize (ulSize, C_uwAllocSize);
			ulSize >>= C_uwShiftAllocSize;
			ulSize += (C_ucMallocHeaderSize + C_ucMallocFooterSize);

			p_uaSizeMalloc = ((unitAlloc *) p_vMemBlock) - C_ucMallocHeaderSize;
			lDiffSize = (long)(*p_uaSizeMalloc - ulSize);

			if (lDiffSize == 0){

					Mmg_MLeaveCriticalSection();
					return (p_vMemBlock);
			}
			else if (lDiffSize >0){

					ulSize -= (C_ucMallocHeaderSize + C_ucMallocFooterSize);
					ulSize <<= C_uwShiftAllocSize;

					p_uaTmp = (unitAlloc *) fn_p_vDynAlloc ((ulSize -(C_ucMallocHeaderSize + C_ucMallocFooterSize))<<C_uwShiftAllocSize, ucChannel);

					memcpy ((void *) p_uaTmp, p_vMemBlock, ((unsigned long)((*p_uaSizeMalloc - (unsigned long)lDiffSize - C_ucMallocFooterSize - C_ucMallocHeaderSize)))<< C_uwShiftAllocSize);

					fn_vDynFree (p_vMemBlock, ucChannel);

					Mmg_MLeaveCriticalSection();
					return ((void *) p_uaTmp);
			}
			else {

					lDiffSize = -lDiffSize;

					p_uaTmp = (unitAlloc *) fn_p_vDynAlloc ((ulSize -(C_ucMallocHeaderSize + C_ucMallocFooterSize))<<C_uwShiftAllocSize, ucChannel);

					memcpy ((void *) p_uaTmp, p_vMemBlock, (*p_uaSizeMalloc - C_ucMallocFooterSize - C_ucMallocHeaderSize)<< C_uwShiftAllocSize);

					fn_vDynFree (p_vMemBlock, ucChannel);

					Mmg_MLeaveCriticalSection();
					return ((void *) p_uaTmp);
			}
		}
}

#ifndef M_CheckPointer
#define M_CheckPointer(a)
#endif

/* 0x00442850 */
void *__cdecl fn_p_vStaAlloc (unsigned long ulSize, unsigned char ucChannel){

		tdstBlockInfoPriv * p_stMyBlockInfo = (tdstBlockInfoPriv *) g_d_stCurrentModeInfo[ucChannel].p_vTdstBlockInfoOrTdstDynInfo;

        if (ulSize == 0){

                return NULL;
        }

		Mmg_MEnterCriticalSection();

		M_CheckPointer(p_stMyBlockInfo);

		if (p_stMyBlockInfo->p_cFirstFree != C_FirstFreeValueForBlockWithoutFree){
			unitAlloc *p_uaMyFreeSpace;
			unitAlloc *p_uaBeforeMyFreeSpace;
			unsigned char b_ucFound = C_ucFalse;

			Mmg_M_BigBoundSize (ulSize, C_uwAllocSize);
			ulSize >>= C_uwShiftAllocSize;
			ulSize += (C_ucMallocHeaderSize + C_ucMallocFooterSize);

			p_uaMyFreeSpace = (unitAlloc *) p_stMyBlockInfo->p_cFirstFree;
			p_uaBeforeMyFreeSpace = p_uaMyFreeSpace;

			while ((p_uaMyFreeSpace != (unitAlloc *) 0 ) && !b_ucFound){
					  if ((*p_uaMyFreeSpace)>=(unitAlloc) ulSize){
							  b_ucFound = C_ucTrue;
					  }
					  else {
							p_uaBeforeMyFreeSpace = p_uaMyFreeSpace;
							p_uaMyFreeSpace = (unitAlloc *) *(p_uaMyFreeSpace+1);
					  }
			}
			if (b_ucFound){

				*p_uaMyFreeSpace -= ((unitAlloc) ulSize);

				if (*p_uaMyFreeSpace < (unitAlloc) C_ucFreeHeaderSize)
				{

					ulSize += (*p_uaMyFreeSpace);

					if (p_uaMyFreeSpace == p_uaBeforeMyFreeSpace){
						p_stMyBlockInfo->p_cFirstFree = (char *) *(p_uaMyFreeSpace + 1);
					}
					else {

						*(p_uaBeforeMyFreeSpace + 1) = *(p_uaMyFreeSpace + 1);
					}
				}
				else {
					*(p_uaMyFreeSpace+ulSize)= *p_uaMyFreeSpace;

					*(p_uaMyFreeSpace+ulSize+1)= *(p_uaMyFreeSpace+1);

					if (p_uaMyFreeSpace == (unitAlloc *) p_stMyBlockInfo->p_cFirstFree)
					{
						p_stMyBlockInfo->p_cFirstFree = (char *) (p_uaMyFreeSpace+ulSize);
					}
					else {

						*(p_uaBeforeMyFreeSpace + 1) = (unitAlloc) (p_uaMyFreeSpace + ulSize);
					}
				}

				*p_uaMyFreeSpace = (unitAlloc)ulSize;

				if ((char *)(p_uaMyFreeSpace+ *p_uaMyFreeSpace) -1 >=p_stMyBlockInfo->p_cMaxMem)
				{

					p_stMyBlockInfo->p_cMaxMem=(char *)(p_uaMyFreeSpace+ *p_uaMyFreeSpace)-1;

				}

				Mmg_MLeaveCriticalSection();
				return ( (void *) (p_uaMyFreeSpace + C_ucMallocHeaderSize) );
			}
			else{

				Mmg_M_UpdateLastErrorWithCurrentModeInfo (E_uwMmgPbBLockFull, NULL, ucChannel);

				Mmg_MLeaveCriticalSection();
				return (NULL);
			}

		}
		else{
                unitAlloc ulI; /* an address: the allocation unit's size (pointer-sized on the 64-bit targets) */
			tdstInformationHeaderOfBolckWithoutFree *p_stInfoHeaderBolck =
				(tdstInformationHeaderOfBolckWithoutFree *) p_stMyBlockInfo->p_cBeginBlock;

			Mmg_M_BigBoundSize (ulSize, p_stInfoHeaderBolck->ucAlignment);

			ulI = p_stMyBlockInfo->p_cEndBlock-p_stMyBlockInfo->p_cMaxMem;
			if (ulSize > ulI) {
				Mmg_M_UpdateLastErrorWithCurrentModeInfo (E_uwMmgPbBLockFull, NULL, ucChannel);
				Mmg_MLeaveCriticalSection();
				return (NULL);
			}

			if ((p_stInfoHeaderBolck->ucMode & C_Check_OverflowFlag) &&
				(ulI >= (long)sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree)) &&
				(!Mmg_fn_b_cIsItEqualToOverflowCheckKey(p_stMyBlockInfo->p_cMaxMem+1)) ) {
				Mmg_M_UpdateLastErrorWithCurrentModeInfo (E_uwMmgPbOverFlowBeforeOnTheRemainTag, NULL, ucChannel);
			}

			if (p_stInfoHeaderBolck->ucMode & C_FillTheBlockWithCleanKeyFlag){
				char * p_cTmp;
				for (p_cTmp = p_stMyBlockInfo->p_cMaxMem+1;
						(p_cTmp <= p_stMyBlockInfo->p_cMaxMem+sizeof(C_TypeOfOverflowCheckKeyForBlockWithoutFree)) &&
							(p_cTmp <= p_stMyBlockInfo->p_cEndBlock);
						p_cTmp++){
						*p_cTmp = (char)C_uaCleanKeyForBlockWithoutFree;
				}
			}

			if (p_stInfoHeaderBolck->ucMode & C_Check_AlignementFlag){
				ulI = ulSize;
				Mmg_M_BigBoundSize (ulSize, p_stInfoHeaderBolck->ucAlignment);

				if (ulI != ulSize) {
					Mmg_M_UpdateLastErrorWithCurrentModeInfo (E_uwMmgPbAlignmentAllocationRequested, NULL, ucChannel);
				}
			}

                ulI = (unitAlloc) p_stMyBlockInfo->p_cMaxMem + 1;

			p_stMyBlockInfo->p_cMaxMem += ulSize;

			if ((p_stMyBlockInfo->p_cEndBlock - p_stMyBlockInfo->p_cMaxMem) >= (long)sizeof (C_TypeOfOverflowCheckKeyForBlockWithoutFree)){
				Mmg_fn_vWriteOverflowCheckKey(p_stMyBlockInfo->p_cMaxMem+1);
			}
			Mmg_MLeaveCriticalSection();
			return ((void*) ulI);

		}

}

/* 0x00442A70 */
void __cdecl fn_vStaFree (void *p_vMemBlock, unsigned char ucChannel){

        tdstBlockInfoPriv * p_stMyBlockInfo = (tdstBlockInfoPriv *) g_d_stCurrentModeInfo[ucChannel].p_vTdstBlockInfoOrTdstDynInfo;
        unitAlloc * p_uaNextFree;
        unitAlloc * p_uaSizeMalloc;
        unitAlloc *p_uaAfterFreeSpace;
        unitAlloc *p_uaBeforeFreeSpace;

		if (p_stMyBlockInfo->p_cFirstFree == C_FirstFreeValueForBlockWithoutFree){
			Mmg_M_UpdateLastError(E_uwMmgPbNoAvailableFunctionForBlockWithoutFree, NULL)
		}

#ifdef RAYMAN2_WIDE_LEVELS
        /* an object outside the block is not the block's: a native object of the wide levels
           (MMG/SNA_wide.c), freed with its image (docs/DEVIATIONS.md row 72) */
        if ((char *) p_vMemBlock < p_stMyBlockInfo->p_cBeginBlock || (char *) p_vMemBlock > p_stMyBlockInfo->p_cEndBlock)
                return;
#endif /* RAYMAN2_WIDE_LEVELS */

		Mmg_MEnterCriticalSection();

				p_uaBeforeFreeSpace = p_uaAfterFreeSpace = (unitAlloc *) p_stMyBlockInfo->p_cFirstFree;
				while ((p_uaAfterFreeSpace != (unitAlloc *) 0 ) && (p_uaAfterFreeSpace < (unitAlloc *) p_vMemBlock) ){
						p_uaBeforeFreeSpace = p_uaAfterFreeSpace;
						p_uaAfterFreeSpace = (unitAlloc *) *(p_uaAfterFreeSpace+1);
				}

				p_uaNextFree = ((unitAlloc *) p_vMemBlock) - C_ucMallocHeaderSize + 1;
				p_uaSizeMalloc = ((unitAlloc *) p_vMemBlock) - C_ucMallocHeaderSize;

				if (p_uaBeforeFreeSpace == p_uaAfterFreeSpace) {

						if ( (p_uaSizeMalloc + *p_uaSizeMalloc) == p_uaAfterFreeSpace ){

								*(p_uaNextFree-1) = *(p_uaNextFree-1) + *p_uaAfterFreeSpace;
								*p_uaNextFree = *(p_uaAfterFreeSpace + 1);
						}
						else{
								*p_uaNextFree = (unitAlloc) p_uaAfterFreeSpace;
						}

						p_stMyBlockInfo->p_cFirstFree = (char *) (((unitAlloc *) p_vMemBlock) - C_ucMallocHeaderSize);
				}

				else {

						if ( (p_uaSizeMalloc + *p_uaSizeMalloc) == p_uaAfterFreeSpace ){
								*(p_uaNextFree-1) = *(p_uaNextFree-1) + *p_uaAfterFreeSpace;
								*p_uaNextFree = *(p_uaAfterFreeSpace + 1);
						}
						else {
								*p_uaNextFree = *(p_uaBeforeFreeSpace +1);
						}

						if ( (p_uaBeforeFreeSpace  + *p_uaBeforeFreeSpace) == p_uaSizeMalloc ){
								*(p_uaBeforeFreeSpace) =*(p_uaBeforeFreeSpace) + *(p_uaNextFree-1);
								*(p_uaBeforeFreeSpace +1) = *p_uaNextFree;
						}
						else{
								*(p_uaBeforeFreeSpace +1) = (unitAlloc)(((unitAlloc*) p_vMemBlock) - C_ucMallocHeaderSize);
						}
				}

		Mmg_MLeaveCriticalSection();

}

/* 0x00442b60 */
void * fn_p_vStaRealloc (void *p_vMemBlock, unsigned long ulSize, unsigned char ucChannel){

        tdstBlockInfoPriv * p_stMyBlockInfo = (tdstBlockInfoPriv *) g_d_stCurrentModeInfo[ucChannel].p_vTdstBlockInfoOrTdstDynInfo;
        unitAlloc * p_uaTmp;
        unitAlloc * p_uaSizeMalloc;
        unitAlloc *p_uaBeforeBeforeFreeSpace;
        unitAlloc *p_uaBeforeFreeSpace;
        unitAlloc *p_uaAfterFreeSpace;
        unitAlloc *p_uaAfterAfterFreeSpace;
        unitAlloc uaBeforeFreeSize = 0, uaAfterFreeSize;
        long lDiffSize;
        unsigned char b_ucFound = C_ucFalse;

        if (p_stMyBlockInfo->p_cFirstFree == C_FirstFreeValueForBlockWithoutFree){
            Mmg_M_UpdateLastError(E_uwMmgPbNoAvailableFunctionForBlockWithoutFree, NULL)
        }

        Mmg_MEnterCriticalSection();

        {

                if (ulSize == 0){

                        fn_vStaFree (p_vMemBlock, ucChannel);
                        Mmg_MLeaveCriticalSection();
                        return ((void * )0);
                }

                Mmg_M_BigBoundSize (ulSize, C_uwAllocSize);
                ulSize >>= C_uwShiftAllocSize;
                ulSize += (C_ucMallocHeaderSize + C_ucMallocFooterSize);

                p_uaSizeMalloc = ((unitAlloc *) p_vMemBlock) - C_ucMallocHeaderSize;
                lDiffSize = (long)(*p_uaSizeMalloc - ulSize);

                p_uaBeforeBeforeFreeSpace = p_uaBeforeFreeSpace = (unitAlloc *) p_stMyBlockInfo->p_cFirstFree;
                b_ucFound = C_ucFalse;
                while ((p_uaBeforeFreeSpace != (unitAlloc *) 0 ) && (p_uaBeforeFreeSpace < p_uaSizeMalloc) && !b_ucFound ){
                          if ((*p_uaBeforeFreeSpace)>=(unitAlloc) ulSize){
                                  b_ucFound = C_ucTrue;
                          }
                          else {
                                p_uaBeforeBeforeFreeSpace = p_uaBeforeFreeSpace;
                                p_uaBeforeFreeSpace = (unitAlloc *) *(p_uaBeforeFreeSpace+1);
                          }
                }
                if (b_ucFound){

                        ulSize -= (C_ucMallocHeaderSize + C_ucMallocFooterSize);
                        ulSize <<= C_uwShiftAllocSize;

                        p_uaTmp = (unitAlloc *) fn_p_vStaAlloc (ulSize, ucChannel);

                        memcpy ((void *) p_uaTmp, p_vMemBlock, ulSize);

                        fn_vStaFree (p_vMemBlock, ucChannel);

                        p_uaSizeMalloc = p_uaTmp - C_ucMallocHeaderSize;
                        if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem){

                                p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                        }

                        Mmg_MLeaveCriticalSection();
                        return ((void *) p_uaTmp);

                }

                p_uaBeforeBeforeFreeSpace = p_uaBeforeFreeSpace = p_uaAfterFreeSpace = (unitAlloc *) p_stMyBlockInfo->p_cFirstFree;
                while ((p_uaAfterFreeSpace != (unitAlloc *) 0 ) && (p_uaAfterFreeSpace < (unitAlloc *) p_vMemBlock) ){
                        p_uaBeforeBeforeFreeSpace = p_uaBeforeFreeSpace;
                        p_uaBeforeFreeSpace = p_uaAfterFreeSpace;
                        p_uaAfterFreeSpace = (unitAlloc *) *(p_uaAfterFreeSpace+1);
                }

                if ((lDiffSize == 0) && ((p_uaBeforeFreeSpace != (unitAlloc *) 0) && (p_uaBeforeFreeSpace + *p_uaBeforeFreeSpace == p_uaSizeMalloc))){

                        p_uaTmp = p_uaSizeMalloc + *p_uaSizeMalloc - *p_uaBeforeFreeSpace;

                        memmove (p_uaBeforeFreeSpace, p_uaSizeMalloc, (*p_uaSizeMalloc - (unsigned long)lDiffSize - C_ucMallocFooterSize)<< C_uwShiftAllocSize );
                        *(p_uaTmp+1) = (unitAlloc) p_uaAfterFreeSpace;
                        *p_uaTmp = (unitAlloc) (((unitAlloc *)p_vMemBlock) - p_uaBeforeFreeSpace - C_ucMallocHeaderSize);

                        p_vMemBlock = (void *) (p_uaBeforeFreeSpace + C_ucMallocHeaderSize);
                        p_uaSizeMalloc = p_uaBeforeFreeSpace;

                        if (p_uaBeforeBeforeFreeSpace == p_uaBeforeFreeSpace){
                                p_stMyBlockInfo->p_cFirstFree = (char *) p_uaTmp;
                        }
                        else {
                                *(p_uaBeforeBeforeFreeSpace +1) = (unitAlloc) p_uaTmp;
                        }

                        if ((p_uaTmp + *p_uaTmp)== p_uaAfterFreeSpace){

                                *p_uaTmp = *p_uaTmp + *p_uaAfterFreeSpace;
                                *(p_uaTmp+1) = *(p_uaAfterFreeSpace + 1);

                        }

                        *p_uaSizeMalloc = (unitAlloc)ulSize;
                        p_vMemBlock = (void *)(p_uaSizeMalloc + C_ucMallocHeaderSize);

                        if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem){

                                p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                        }

                        Mmg_MLeaveCriticalSection();
                        return (p_vMemBlock);
                }

                else if (lDiffSize > 0){

                        if ((p_uaBeforeFreeSpace != (unitAlloc *) 0) && (p_uaBeforeFreeSpace + *p_uaBeforeFreeSpace == p_uaSizeMalloc)){

                                p_uaTmp = p_uaSizeMalloc + *p_uaSizeMalloc - lDiffSize - *p_uaBeforeFreeSpace;

                                memmove (p_uaBeforeFreeSpace, p_uaSizeMalloc, (*p_uaSizeMalloc - (unsigned long)lDiffSize - C_ucMallocFooterSize)<< C_uwShiftAllocSize );
                                *(p_uaTmp+1) = (unitAlloc) p_uaAfterFreeSpace;
                                *p_uaTmp = (unitAlloc)(((unitAlloc *)p_vMemBlock) - p_uaBeforeFreeSpace - C_ucMallocHeaderSize + lDiffSize);

                                p_vMemBlock = (void *) (p_uaBeforeFreeSpace + C_ucMallocHeaderSize);
                                p_uaSizeMalloc = p_uaBeforeFreeSpace;

                                if (p_uaBeforeBeforeFreeSpace == p_uaBeforeFreeSpace){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) p_uaTmp;
                                }
                                else {
                                        *(p_uaBeforeBeforeFreeSpace +1) = (unitAlloc) p_uaTmp;
                                }

                                if ((p_uaTmp + *p_uaTmp)== p_uaAfterFreeSpace){

                                        *p_uaTmp = *p_uaTmp + *p_uaAfterFreeSpace;
                                        *(p_uaTmp+1) = *(p_uaAfterFreeSpace + 1);

                                }
                        }

                        else if (p_uaSizeMalloc + *p_uaSizeMalloc == p_uaAfterFreeSpace ){

                                p_uaTmp = p_uaSizeMalloc + *p_uaSizeMalloc - lDiffSize;

                                *p_uaTmp = (unitAlloc)lDiffSize + *p_uaAfterFreeSpace;

                                *(p_uaTmp+1) = *(p_uaAfterFreeSpace+1);

                                if (p_uaAfterFreeSpace == p_uaBeforeFreeSpace ){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) p_uaTmp;
                                }
                                else {
                                        *(p_uaBeforeFreeSpace + 1)  = (unitAlloc) p_uaTmp;
                                }
                        }

                        else if (lDiffSize >= (long)C_ucFreeHeaderSize){

                                p_uaTmp = p_uaSizeMalloc + *p_uaSizeMalloc - lDiffSize;

                                *p_uaTmp = (unitAlloc)lDiffSize;
                                *(p_uaTmp+1) = (unitAlloc) p_uaAfterFreeSpace;

                                if (p_uaBeforeFreeSpace == p_uaAfterFreeSpace){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) p_uaTmp;
                                }
                                else {
                                        *(p_uaBeforeFreeSpace + 1)  = (unitAlloc) p_uaTmp;
                                }
                        }
                        else {
                            Mmg_MLeaveCriticalSection();
                            return (p_vMemBlock);
                        }

                        *p_uaSizeMalloc = (unitAlloc)ulSize;
                        p_vMemBlock = (void *)(p_uaSizeMalloc + C_ucMallocHeaderSize);

                        if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem){

                                p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                        }

                        Mmg_MLeaveCriticalSection();
                        return (p_vMemBlock);
                }

                else if (lDiffSize < 0){

                        lDiffSize = -lDiffSize;

                        if ( ( (p_uaBeforeFreeSpace +(*p_uaBeforeFreeSpace)) == p_uaSizeMalloc ) &&
                                 ((uaBeforeFreeSize = *p_uaBeforeFreeSpace) >= (unitAlloc)lDiffSize) )
                        {

                                *p_uaBeforeFreeSpace -= ((unitAlloc) lDiffSize);

                                if (*p_uaBeforeFreeSpace < (unitAlloc) C_ucFreeHeaderSize)
                                {

                                        ulSize += (*p_uaBeforeFreeSpace);
                                        lDiffSize = lDiffSize + (long)(*p_uaBeforeFreeSpace);

                                        if (p_uaBeforeFreeSpace == p_uaBeforeBeforeFreeSpace){
                                                p_stMyBlockInfo->p_cFirstFree = (char *) p_uaAfterFreeSpace;
                                        }
                                        else {

                                                *(p_uaBeforeBeforeFreeSpace + 1) = (unitAlloc) p_uaAfterFreeSpace;
                                        }

                                        memmove (p_uaBeforeFreeSpace, p_uaSizeMalloc, (*p_uaSizeMalloc - C_ucMallocFooterSize)<< C_uwShiftAllocSize );

                                        p_uaSizeMalloc = p_uaBeforeFreeSpace;
                                        p_vMemBlock = (void *) (p_uaBeforeFreeSpace + C_ucMallocHeaderSize);

                                }
                                else {

                                        p_uaTmp = p_uaBeforeFreeSpace + *p_uaSizeMalloc + lDiffSize;

                                        memmove (p_uaBeforeFreeSpace, p_uaSizeMalloc, (*p_uaSizeMalloc - C_ucMallocFooterSize)<< C_uwShiftAllocSize );

                                        *p_uaTmp = (unitAlloc) (uaBeforeFreeSize - (unsigned long)lDiffSize);
                                        *(p_uaTmp +1) = (unitAlloc) p_uaAfterFreeSpace;

                                        if (p_uaBeforeBeforeFreeSpace == p_uaBeforeFreeSpace){
                                                p_stMyBlockInfo->p_cFirstFree = (char *) p_uaTmp;
                                        }
                                        else {
                                                *(p_uaBeforeBeforeFreeSpace +1) = (unitAlloc) p_uaTmp;
                                        }

                                        if ((p_uaTmp + *p_uaTmp)== p_uaAfterFreeSpace){

                                                *p_uaTmp = *p_uaTmp + *p_uaAfterFreeSpace;
                                                *(p_uaTmp+1) = *(p_uaAfterFreeSpace + 1);
                                        }

                                        p_uaSizeMalloc = p_uaBeforeFreeSpace;
                                        p_vMemBlock = (void *) (p_uaBeforeFreeSpace + C_ucMallocHeaderSize);

                                }

                                *p_uaSizeMalloc = (unitAlloc)ulSize;

                                if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem){

                                        p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                                }

                                Mmg_MLeaveCriticalSection();
                                return (p_vMemBlock);
                        }

                else if ( ( p_uaSizeMalloc + *p_uaSizeMalloc == p_uaAfterFreeSpace) &&
                             ((p_uaBeforeFreeSpace +(*p_uaBeforeFreeSpace)) == p_uaSizeMalloc )&&
                             ((uaBeforeFreeSize + (uaAfterFreeSize = *p_uaAfterFreeSpace)) >= (unitAlloc) lDiffSize) )
                {

                        p_uaAfterAfterFreeSpace = (unitAlloc *) (*(p_uaAfterFreeSpace+1));

                        *p_uaBeforeFreeSpace = (unitAlloc) (uaBeforeFreeSize + uaAfterFreeSize - (unitAlloc)lDiffSize);

                        if (*p_uaBeforeFreeSpace < (unitAlloc) C_ucFreeHeaderSize)
                        {

                                ulSize += (*p_uaBeforeFreeSpace);
                                lDiffSize = lDiffSize + (long)(*p_uaBeforeFreeSpace);

                                if (p_uaBeforeBeforeFreeSpace == p_uaBeforeFreeSpace){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) *(p_uaAfterFreeSpace+1);
                                }
                                else {

                                        *(p_uaBeforeBeforeFreeSpace + 1) = *(p_uaAfterFreeSpace+1);
                                }

                                memmove (p_uaBeforeFreeSpace, p_uaSizeMalloc, (*p_uaSizeMalloc - C_ucMallocFooterSize)<< C_uwShiftAllocSize );

                                p_uaSizeMalloc = p_uaBeforeFreeSpace;
                                p_vMemBlock = (void *) (p_uaBeforeFreeSpace + C_ucMallocHeaderSize);

                        }

                        else {

                                p_uaTmp = p_uaBeforeFreeSpace + *p_uaSizeMalloc + lDiffSize;

                                memmove (p_uaBeforeFreeSpace, p_uaSizeMalloc, (*p_uaSizeMalloc - C_ucMallocFooterSize)<< C_uwShiftAllocSize );

                                *p_uaTmp = (unitAlloc) (uaBeforeFreeSize + uaAfterFreeSize - (unitAlloc)lDiffSize);
                                *(p_uaTmp +1) = (unitAlloc) p_uaAfterAfterFreeSpace;

                                if (p_uaBeforeBeforeFreeSpace == p_uaBeforeFreeSpace){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) p_uaTmp;
                                }
                                else {
                                        *(p_uaBeforeBeforeFreeSpace +1) = (unitAlloc) p_uaTmp;
                                }

                                p_uaSizeMalloc = p_uaBeforeFreeSpace;
                                p_vMemBlock = (void *) (p_uaBeforeFreeSpace + C_ucMallocHeaderSize);

                        }

                        *p_uaSizeMalloc = (unitAlloc)ulSize;

                        if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem){

                                p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                        }

                        Mmg_MLeaveCriticalSection();
                        return (p_vMemBlock);
                }

                else if ( ( p_uaSizeMalloc + *p_uaSizeMalloc == p_uaAfterFreeSpace) &&
                             ((uaAfterFreeSize = *p_uaAfterFreeSpace) >= (unitAlloc) lDiffSize) )
                {

                        *p_uaAfterFreeSpace -= ((unitAlloc) lDiffSize);

                        if (*p_uaAfterFreeSpace < (unitAlloc) C_ucFreeHeaderSize)
                        {

                                ulSize += (*p_uaAfterFreeSpace);
                                lDiffSize = lDiffSize + (long)(*p_uaAfterFreeSpace);

                                if (p_uaAfterFreeSpace == p_uaBeforeFreeSpace){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) *(p_uaAfterFreeSpace+1);
                                }
                                else {

                                        *(p_uaBeforeFreeSpace + 1) = *(p_uaAfterFreeSpace + 1);
                                }
                        }
                        else {

                                p_uaTmp = (unitAlloc *) *(p_uaAfterFreeSpace + 1);
                                *(p_uaAfterFreeSpace + lDiffSize) = *p_uaAfterFreeSpace;
                                *(p_uaAfterFreeSpace + lDiffSize + 1) = (unitAlloc) p_uaTmp;

                                if (p_uaBeforeFreeSpace == p_uaAfterFreeSpace){
                                        p_stMyBlockInfo->p_cFirstFree = (char *) (p_uaAfterFreeSpace + lDiffSize);
                                }
                                else {
                                        *(p_uaBeforeFreeSpace+1) = (unitAlloc) (p_uaAfterFreeSpace + lDiffSize);
                                }
                        }

                        *p_uaSizeMalloc = (unitAlloc)ulSize;

                        if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem)
                        {

                                p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                        }

                        Mmg_MLeaveCriticalSection();
                        return (p_vMemBlock);
                }

                else{

                        ulSize -= (C_ucMallocHeaderSize + C_ucMallocFooterSize);
                        ulSize <<= C_uwShiftAllocSize;

                        p_uaTmp = (unitAlloc *) fn_p_vStaAlloc (ulSize, ucChannel);

                        if (p_uaTmp != NULL) {
                                memcpy ((void *) p_uaTmp, p_vMemBlock, (*p_uaSizeMalloc - C_ucMallocFooterSize - C_ucMallocHeaderSize)<< C_uwShiftAllocSize);

                                fn_vStaFree (p_vMemBlock, ucChannel);

                                p_uaSizeMalloc = p_uaTmp - C_ucMallocHeaderSize;
                                if ((char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1>=p_stMyBlockInfo->p_cMaxMem)
                                {

                                        p_stMyBlockInfo->p_cMaxMem=(char*)(p_uaSizeMalloc + *p_uaSizeMalloc)-1;

                                }
                        }

                        Mmg_MLeaveCriticalSection();
                        return ((void *) p_uaTmp);
                }
            }

            Mmg_MLeaveCriticalSection();
            return (p_vMemBlock);
        }
}

void * fn_p_vGenAlloc (unsigned long ulSize, unsigned char ucChannel){

#ifdef 	USE_PROFILER
        MMG_fn_vRegisterMemoryAllocation  (ucChannel , ulSize);
#endif
        if (Mmg_M_ucIsStaticMode(ucChannel))
				{

					return (fn_p_vStaAlloc (ulSize, ucChannel));
				}
        else
				{

				return (fn_p_vDynAlloc (ulSize, ucChannel));
				}

}

void fn_vGenFree (void *p_vMemBlock, unsigned char ucChannel){
        if (Mmg_M_ucIsStaticMode(ucChannel))
                fn_vStaFree (p_vMemBlock, ucChannel);
        else
                fn_vDynFree (p_vMemBlock, ucChannel);
}

/* 0x004431a0 */
void *__cdecl fn_p_vGenRealloc(void *p_vMemBlock, unsigned long ulSize, unsigned char ucChannel)
{

        if (Mmg_M_ucIsStaticMode(ucChannel))

                return (fn_p_vStaRealloc (p_vMemBlock, ulSize, ucChannel));
        else
                return (fn_p_vDynRealloc (p_vMemBlock, ulSize, ucChannel));
}

/* 0x004431E0 */
void Mmg_fn_vWhereIs (void * p_vPtr, unsigned short *p_uwModuleBlockId, void ** pp_vBeginAdr){
	unsigned char ucModuleId, ucBlockId;
    tdstBlockInfoPriv *a_stMyBlockInfo;

	*p_uwModuleBlockId = 0xFFFF;
	for (ucModuleId=0; (ucModuleId<g_ucErmNbOfModule) && (*p_uwModuleBlockId == 0xFFFF); ucModuleId++){
        a_stMyBlockInfo = g_a_p_stMmgModuleBlocksInfo[ucModuleId];
		if (a_stMyBlockInfo != NULL){
			for (ucBlockId=0; (ucBlockId<g_a_ucBlocksNbInModule[ucModuleId]) && (*p_uwModuleBlockId == 0xFFFF); ucBlockId++, a_stMyBlockInfo++){
				if ( (a_stMyBlockInfo != NULL) && (a_stMyBlockInfo->p_cBeginBlock != C_p_cBlockNotValidKey)){
					if ((p_vPtr >= (void *)a_stMyBlockInfo->p_cBeginBlock) && (p_vPtr <= (void *)a_stMyBlockInfo->p_cEndBlock)){
						*p_uwModuleBlockId = (unsigned short)((ucModuleId<<8) | ucBlockId);
						*pp_vBeginAdr = (void *)a_stMyBlockInfo->p_cBeginBlock;
					}
				}
			}
		}
	}
}

/* 0x00443280 */
void *__cdecl Mmg_fn_p_vGiveTheBeginingAddress(unsigned short uwModuleBlockId)
{
	unsigned char ucModuleId = (unsigned char)(uwModuleBlockId>>8);
	unsigned char ucBlockId = (unsigned char)(uwModuleBlockId & 0xFF);

	return ((g_a_p_stMmgModuleBlocksInfo[ucModuleId])[ucBlockId].p_cBeginBlock);

}

/* 0x004432B0 */
unsigned char __cdecl Mmg_fn_ucGiveChannelId(unsigned long ulThreadId,
                                             unsigned char ucGroupId)
{
	unsigned char ucI= 1;
	unsigned char b_ucFound = C_ucFalse;
	tdstChannelInfo * p_stChannelInfo = g_stGeneralChannelInfo.d_stTabChannelInfo+1;

	/* 0x004432B0 */
	Mmg_MEnterCriticalSection();

	while((ucI < g_stGeneralChannelInfo.ucNbchannelUsed) &&
		  (!b_ucFound) &&
		  (p_stChannelInfo->ucGroupId == C_ucMmgDefaultGroup)) {
		if ((p_stChannelInfo->ulThreadId == ulThreadId) && (p_stChannelInfo->ucGroupId == ucGroupId)) {
			b_ucFound = C_ucTrue;
		}
		else {
			 ucI++;
			 p_stChannelInfo++;
		}
	}

	if (b_ucFound) {
		Mmg_MLeaveCriticalSection();
		return ucI;
	}
	else {

		p_stChannelInfo->ulThreadId = ulThreadId;
		p_stChannelInfo->ucGroupId = ucGroupId;

		if (ucI == g_stGeneralChannelInfo.ucNbchannelUsed)
			g_stGeneralChannelInfo.ucNbchannelUsed++;
		Mmg_MLeaveCriticalSection();
		return (ucI);
	}
}

void Mmg_fn_vReleaseChannelId(unsigned char ucChannelId) {

	tdstChannelInfo * p_stChannelInfo = g_stGeneralChannelInfo.d_stTabChannelInfo+ucChannelId;

	p_stChannelInfo->ucGroupId = C_ucMmgInvalidGroup;
}

/* 0x00443360 */
void __cdecl Mmg_fn_v_SetModeAlloc(unsigned char ucModuleId,
                              unsigned char ucNewMode,
                              unsigned char ucChannel)
{
    (g_d_stCurrentModeInfo[ucChannel]).ucMode = (ucNewMode);
    (g_d_stCurrentModeInfo[ucChannel]).ucModuleId = ucModuleId;
    if ((ucNewMode) != E_ucDynamic){
        (g_d_stCurrentModeInfo[ucChannel]).p_vTdstBlockInfoOrTdstDynInfo = (void *) (g_a_p_stMmgModuleBlocksInfo[ucModuleId]+ucNewMode);
    }
}

/* 0x004433C0 */
void __cdecl Mmg_fn_vFirstInitMmgModule(unsigned char ucMaxNbChannel)
{
	unsigned char ucI;

	g_d_stCurrentModeInfo = (struct tdstCurrentModeInfo_ *) CPA_MALLOC (ucMaxNbChannel * sizeof (struct tdstCurrentModeInfo_));

	g_stGeneralChannelInfo.d_stTabChannelInfo = (struct tdstChannelInfo_ *) CPA_MALLOC (ucMaxNbChannel * sizeof (struct tdstChannelInfo_ ));

	g_stGeneralChannelInfo.ucMAxNbChannel = ucMaxNbChannel;
	g_stGeneralChannelInfo.ucNbchannelUsed = 1;

	for (ucI=0; ucI<C_ucNbOfMaxModule; ucI++) {
			g_a_p_stMmgModuleBlocksInfo[ucI] = NULL;
	}
	Mmg_MCreateCriticalSection();
}

/* 0x00443420 */
void __cdecl Mmg_fn_vStopMmgModule(void)
{
    unsigned char ucI;

    for (ucI = 0; ucI < g_ucErmNbOfModule; ucI++) {
        Mmg_fn_v_StopMmg(ucI);
    }

    Mmg_MDeleteCriticalSection();

    CPA_FREE(g_d_stCurrentModeInfo);
    g_d_stCurrentModeInfo = NULL;

    CPA_FREE(g_stGeneralChannelInfo.d_stTabChannelInfo);
    g_stGeneralChannelInfo.d_stTabChannelInfo = NULL;
}

/* 0x00443490 */
void Mmg_fn_v_InitMmg(unsigned char ucModuleId, unsigned char ucMaxBlocksNb, unsigned long ulMaxNbDynamicMalloc)

{
	unsigned char ucI;
	tdstBlockInfoPriv *p_stMyBlockInfo;

		if (ucMaxBlocksNb > 0){
			g_a_p_stMmgModuleBlocksInfo[ucModuleId] = (tdstBlockInfoPriv *) CPA_MALLOC (sizeof (tdstBlockInfoPriv) * ucMaxBlocksNb);

			for (ucI=0, p_stMyBlockInfo = g_a_p_stMmgModuleBlocksInfo[ucModuleId];ucI<ucMaxBlocksNb; ucI++, p_stMyBlockInfo++){
				p_stMyBlockInfo->p_cBeginBlock = C_p_cBlockNotValidKey;
			}
			g_a_ucBlocksNbInModule[ucModuleId] = ucMaxBlocksNb;
		}
}

void __cdecl Mmg_fn_v_StopMmg(unsigned char ucModuleId)
{
    unsigned char ucI;

    if (g_a_p_stMmgModuleBlocksInfo[ucModuleId] != NULL) {

        for (ucI = 0; ucI < g_a_ucBlocksNbInModule[ucModuleId]; ucI++) {
            if (g_a_p_stMmgModuleBlocksInfo[ucModuleId][ucI].p_cBeginBlock != C_p_cBlockNotValidKey) {

                Mmg_fn_vDeleteBlock(ucI, ucModuleId, g_a_p_stMmgModuleBlocksInfo[ucModuleId]);
            }
        }

        CPA_FREE(g_a_p_stMmgModuleBlocksInfo[ucModuleId]);
        g_a_p_stMmgModuleBlocksInfo[ucModuleId] = NULL;
    }
}

/* 0x00443560 */
void Mmg_fn_vGiveInformationBlock(unsigned char ucModuleId, unsigned char ucBlockId, struct tdstBlockInfo_ *p_stMyBlockInfoForOutside){
	struct tdstBlockInfoPriv_ * p_stMyStBlockInfo;

	p_stMyStBlockInfo = g_a_p_stMmgModuleBlocksInfo[ucModuleId]+ucBlockId;
	p_stMyBlockInfoForOutside->p_cBeginBlock = p_stMyStBlockInfo->p_cBeginBlock;
	p_stMyBlockInfoForOutside->p_cEndBlock = p_stMyStBlockInfo->p_cEndBlock;
	p_stMyBlockInfoForOutside->p_cFirstFree = p_stMyStBlockInfo->p_cFirstFree;
	p_stMyBlockInfoForOutside->p_cMaxMem = p_stMyStBlockInfo->p_cMaxMem;
}

/* 0x004435A0 */
void Mmg_fn_vSaveInformationBlock(unsigned char ucModuleId, unsigned char ucBlockId, struct tdstBlockInfo_ *p_stMyBlockInfoFromOutside){
	struct tdstBlockInfoPriv_ * p_stMyStBlockInfo;

	p_stMyStBlockInfo = g_a_p_stMmgModuleBlocksInfo[ucModuleId]+ucBlockId;
	p_stMyStBlockInfo->p_cBeginBlock = p_stMyBlockInfoFromOutside->p_cBeginBlock ;
	p_stMyStBlockInfo->p_cEndBlock = p_stMyBlockInfoFromOutside->p_cEndBlock;
	p_stMyStBlockInfo->p_cFirstFree = p_stMyBlockInfoFromOutside->p_cFirstFree;
	p_stMyStBlockInfo->p_cMaxMem = p_stMyBlockInfoFromOutside->p_cMaxMem;
}

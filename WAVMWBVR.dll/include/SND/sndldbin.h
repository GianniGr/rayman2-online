#ifndef _SND_LOAD_BINARY_H_
#define _SND_LOAD_BINARY_H_

SndBool SND_CALL SND_fn_bStartLoadBanks(void);
SndBool SND_CALL SND_fn_bStartLoadBanks2(int level);

SndBool SND_CALL SND_fn_bInitBank(int _iBankNum);
SndBool SND_CALL SND_fn_bInitBank2(int _iBankNum,int level);

SndBool SND_CALL SND_fn_bEndLoadBanks(void);

SND_tdstBlockEvent* SND_CALL SND_fn_pGetBinEvent(unsigned long _ulBinId);
tdstBlockResourceMem* SND_CALL SND_fn_pGetBinRes(unsigned long _ulBinId);

SndBool SND_CALL SND_fn_bUnLoadBinaryBank(int _iBankNum);

void SND_CALL SND_fn_vInitBankSnd(char *czPathName);

SND_tdstBlockEvent *SND_fn_pGetBinEventFromEditorID(unsigned long _ulEdiId);

void SND_CALL SND_fn_vDesInitBankSnd(void);

SndBool SND_fn_bInitDataLoadSnd(const char *_szFileTitle);

#define BANK_ALL_LEVEL -1

typedef struct _EvtGrpDesc
{
	unsigned long ulId;
	unsigned long ulNbEvents;
	unsigned long ulOffset;
} EvtGrpDesc;

unsigned long SND_fn_ulGetEventGroupCount(void);
EvtGrpDesc *SND_fn_pstGetEventGroupData(void);
void SND_fn_vSetEventGroupData(EvtGrpDesc *_pData);
void SND_fn_vSetEventGroupCount(unsigned long _ulCount);

const char *SND_fn_pszGetSoundEventSectionNameFromPointer(SND_tdstBlockEvent* _pEvent);
unsigned long SND_fn_ulGetEventBinIdFromPointer(SND_tdstBlockEvent *_pEvent);
SND_tdxHandleToSoundEvent SND_fn_hGetSoundEventHandleFromEditorId(unsigned long _ulEvtId);
unsigned long SND_fn_ulGetEventBinIdFromSectionName(const char *szSectioName);

#define SND_INVALID_BINID 0xFFFFFFFF

#endif

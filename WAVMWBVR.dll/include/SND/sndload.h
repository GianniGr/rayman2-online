#ifndef _SND_LOAD_H_
#define _SND_LOAD_H_

SndBool SND_CALL SND_fn_bStartLoadBanks(void);
SndBool SND_CALL SND_fn_bStartLoadBanks2(int level);

SndBool SND_CALL SND_fn_bInitBank(int _iBankNum);
SndBool SND_CALL SND_fn_bInitBank2(int _iBankNum,int level);

SndBool SND_CALL SND_fn_bEndLoadBanks(void);

SND_tdstBlockEvent* SND_CALL SND_fn_pGetBinEvent(unsigned long _ulBinId);
tdstBlockResourceMem* SND_CALL SND_fn_pGetBinRes(unsigned long _ulBinId);

SndBool SND_CALL SND_fn_bUnLoadBinaryBank(int _iBankNum);

void SND_CALL SND_fn_vInitBankSnd(char *czPathName);

void SND_CALL SND_fn_vDesInitBankSnd(void);

SndBool SND_fn_bInitDataLoadSnd(const char *_szFileTitle);

#define BANK_ALL_LEVEL -1
#define SND_INVALID_BINID 0xFFFFFFFF

SndBool SND_fn_bIsResLoaded(tdstBlockResourceMem* _pBRMem);
SndBool SND_fn_bIsEventLoaded(SND_tdstBlockEvent* _pEvent);

unsigned long SND_fn_ulGetEventBinIdFromSectionName(const char *szSectionName);
const char* SND_fn_szGetEventSectionNameFromBinId(unsigned long _ulBinId);
unsigned long SND_fn_ulGetEventBinIdFromPointer(SND_tdstBlockEvent *_pEvent);
const char* SND_fn_szGetEventSectionNameFromPointer(SND_tdstBlockEvent *_pEvent);

unsigned long SND_fn_ulGetEventGroupId(const char *_szFileName);
const char *SND_fn_szGetEventGroupNameFromId(unsigned long _ulId);

unsigned char SND_fn_uc_GetSoundScriptMemLevel(void);
void	SND_fn_v_SetSoundScriptMemLevel(unsigned char);

BOOL SND_fn_bStartLogEventNames(const char *szFilePath,const char *szMapName);
BOOL SND_fn_bEndLogEventNames(void);

int SND_fn_iGetLoadedBankArray(int *paiBankListArray,int iArraySize);
void SND_fn_vLoadSoundMap(const char *_szMapName,SndBool _bSingleMap);

#endif

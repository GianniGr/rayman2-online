#ifndef SND_SNDLDBIN_H_
#define SND_SNDLDBIN_H_

SndBool SND_CALL SND_fn_bStartLoadBanks(void);
SndBool SND_CALL SND_fn_bInitBank(int _iBankNum);
SndBool SND_CALL SND_fn_bEndLoadBanks(void);

#define BANK_ALL_LEVEL -1

struct _SND_tdstBlockEvent;
struct _tdstBlockResourceMem;
SndBool SND_CALL SND_fn_bStartLoadBanks2(int level);
SndBool SND_CALL SND_fn_bInitBank2(int _iBankNum,int level);
struct _SND_tdstBlockEvent* SND_CALL SND_fn_pGetBinEvent(unsigned long _ulBinId);
struct _tdstBlockResourceMem* SND_CALL SND_fn_pGetBinRes(unsigned long _ulBinId);
SndBool SND_CALL SND_fn_bUnLoadBinaryBank(int _iBankNum);

void SND_CALL SND_fn_vInitBankSnd(char *czPathName);

void SND_CALL SND_fn_vDesInitBankSnd(void);

/* 0x00454370 */
SndBool SND_fn_bInitDataLoadSnd(const char *_szFileTitle);

#endif

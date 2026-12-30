#ifndef SND_SOUND3D_H
#define SND_SOUND3D_H

#include "SND/sndtype.h"
#include "SND/snddef.h"
#include "SND/sndreal.h"

extern long SND_fn_lSendRequestSound(SND_tdxHandle indice,long type,SND_tduRefEvt evt,long prio,SND_td_pfn_vSoundCallback proc);
extern void SND_fn_vKillObjectSound(SND_tdxHandle indice);
extern void SND_fn_vKillObjectSound2(SND_tdxHandle indice,long type);
extern void SND_fn_vKillAllObjectTypeSound(long type);
extern void SND_fn_vKillAllObjectSound(void);
extern void SND_fn_vKillAllObjectButTypeSound(SND_tdxHandle indice);

extern SND_tdxHandle SND_fn_lAddVolumeLineSound(void);
#define SND_fn_lAddObjectTypeSound(ptrfn) SND_fn_lAddObjectTypeSound2(ptrfn,SND_C_LINE_FANTOME)
extern long SND_fn_lAddObjectTypeSound2(tdstAllRetObjectSound *ptrfct,SND_tdxHandle lLine);

/* 0x004535D0 */
void __cdecl SND_fn_vSetInfoForTypeSound(long type,td_pfn_vCopyString fct);

/* 0x00453600 */

void __cdecl SND_fn_vSetRollOffFunctionForTypeSound(long type,td_pfn_bRetRollOffFactor fct);

/* 0x00453330 */
void __cdecl SND_fn_vSetRetMicroSound(tdstAllRetMicroSound *ptrfct);
extern long SND_fn_lGetVolumeLineSound(SND_tdxHandle lLine);
extern void SND_fn_vSetVolumeLineSound(SND_tdxHandle lLine,long lNewVolume);

extern void SND_fn_vChangeVolumeSound(SND_tdxHandle indice,long type,long lNewVolume);

extern void SND_fn_vSynchroSound(void);
extern int SND_fn_iInitSound(SND_tdstInitStruct *pInitStruct);
extern int SND_fn_iTestInitSound(void);
extern void SND_fn_vDesInitSound(void);
extern void SND_fn_vSetDopplerFactorSound(SndReal factor);
extern void SND_fn_vPauseSound(void);
extern void SND_fn_vResumeSound(void);

extern SND_tdxHandle SND_fn_lCreateMicroSound(void);
extern void SND_fn_vDestroyMicroSound(SND_tdxHandle indice);
extern void SND_fn_vDestroyAllMicroSound(void);

extern SndBool SND_fn_bReleaseDriverSound(void);
extern SndBool SND_fn_bRestoreDriverSound(void);
extern void SND_fn_vReleaseDriverSound(void);
extern void SND_fn_vRestoreDriverSound(void);

extern void SND_fn_vSetStereoSound(SndBool active);
extern SndBool SND_fn_bGetStereoSound(void);
extern SndBool SND_fn_bIsMusicPlayingSound(void);

/* 0x00451790 */
extern SND_tdstBlockEvent* SND_fn_pstGetLastEventForObjectTypeSound(long type);

#define EVT_FANTOME_PTR NULL
#define SND_C_OBJET_FANTOME -1

#define SND_C_LINE_FANTOME ((SND_tdxHandle)NULL)

#define SND_C_POS_UNKNOWN -1

#define SND_C_POS_ENDED -2

#define SND_C_EVT_CALLBACK_FAILED -1
#define SND_C_EVT_FAILED -2

#define SND_C_NO_DOPPLER (M_IntToRealSnd(0))

/* 0x00453850 */
void __cdecl SND_fn_vSetMusicFadeOut(double dValue);

/* 0x00451FB0 */
SndBool fn_bIsChannelActive(long key,SND_tdxHandle indice,long type);

SndVector __cdecl fn_vComputeRelToAbsCoord(SndVector stBase, SndVector stCoef,
    SndVector stAxisX, SndVector stAxisY, SndVector stAxisZ);

/* 0x00452D50 */
long __cdecl SND_fn_lSendRequestChannelSound(long lPcExtra,SND_tdxHandle indice,long type,SND_tduRefEvt evt,long prio,SND_td_pfn_vSoundCallback proc);

void desinit_object_type(void);                       /* 0x00452950 */

void desinit_volume_lines(void);                           /* 0x00452960 */

void __cdecl fn_vSetDefaultRetChannelSound(long lTypeId);   /* 0x004534A0 */

#endif

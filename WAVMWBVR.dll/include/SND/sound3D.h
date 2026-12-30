#ifndef _SOUND3D_H_
#define _SOUND3D_H_

#include "SND/sndtype.h"

extern long SND_fn_lSendRequestSound(SND_tdxHandle indice,long type,SND_tduRefEvt evt,long prio,SND_td_pfn_vSoundCallback proc);
extern void SND_fn_vKillObjectSound(SND_tdxHandle indice);
extern void SND_fn_vKillObjectSound2(SND_tdxHandle indice,long type);
extern void SND_fn_vKillAllObjectTypeSound(long type);
extern void SND_fn_vKillAllObjectSound(void);
extern void SND_fn_vKillAllObjectButTypeSound(SND_tdxHandle indice);

extern SND_tdxHandle SND_fn_lAddVolumeLineSound(void);
#define SND_fn_lAddObjectTypeSound(ptrfn) SND_fn_lAddObjectTypeSound2(ptrfn,SND_C_LINE_FANTOME)
extern long SND_fn_lAddObjectTypeSound2(tdstAllRetObjectSound *ptrfct,SND_tdxHandle lLine);
extern void SND_fn_vSetRetObjectTypeSound(long type,tdstAllRetObjectSound *ptrfct);
extern void SND_fn_vSetInfoForTypeSound(long type,td_pfn_vCopyString);
extern void SND_fn_vSetRollOffFunctionForTypeSound(long type,td_pfn_bRetRollOffFactor fct);
extern void SND_fn_vSetRetMicroSound(tdstAllRetMicroSound *ptrfct);
extern long SND_fn_lGetVolumeLineSound(SND_tdxHandle lLine);
extern void SND_fn_vSetVolumeLineSound(SND_tdxHandle lLine,long lNewVolume);

extern void SND_fn_vChangeVolumeSound(SND_tdxHandle indice,long type,long lNewVolume);
extern void SND_fn_vResetVolumeSound(SND_tdxHandle indice,long type);
extern long SND_fn_lGetVolumeObjectSound(SND_tdxHandle indice,long type);

extern void SND_fn_vChangeVolumeAllObjectButOneSound(SND_tdxHandle indice,long type,long lNewVolume);
extern void SND_fn_vResetVolumeAllObjectButOneSound(SND_tdxHandle indice,long type);

extern void SND_fn_vChangeVolumeTypeSound(long type,long lNewVolume);
extern void SND_fn_vResetVolumeTypeSound(long type);
extern long SND_fn_lGetVolumeTypeSound(long type);

extern void SND_fn_vChangeVolumeButOneTypeSound(long type,long lNewVolume);
extern void SND_fn_vResetVolumeButOneTypeSound(long type);

extern void SND_fn_vChangeVolumeAllObjectSound(long type,long lNewVolume);
extern void SND_fn_vResetVolumeAllObjectSound(long type);

extern void SND_fn_vChangeVolumeAllTypeSound(long lNewVolume);
extern void SND_fn_vResetVolumeAllTypeSound(void);

extern void SND_fn_vSetEffectSound(long id_effect);

extern void SND_fn_vSynchroSound(void);
extern int SND_fn_iInitSound(SND_tdstInitStruct *pInitStruct);
extern int SND_fn_iTestInitSound(void);
extern void SND_fn_vDesInitSound(void);

extern void SND_fn_vSetDopplerFactorSound(SndReal factor);
extern void SND_fn_vSetDefaultRollOffSound(RollOffParam *rolloff);

extern SndReal SND_fn_rGetPosSound(long handle);
extern SndReal SND_fn_rGetLengthSound(long handle);

extern void SND_fn_vPauseSound(void);
extern void SND_fn_vResumeSound(void);
extern void SND_fn_vPauseObjectSound(SND_tdxHandle indice,long type);
extern void SND_fn_vResumeObjectSound(SND_tdxHandle indice,long type);
extern void SND_fn_vPauseTypeSound(long type);
extern void SND_fn_vResumeTypeSound(long type);
extern void SND_fn_vPauseButOneTypeSound(long type);
extern void SND_fn_vResumeButOneTypeSound(long type);

extern void SND_fn_vKillAllObjectSound2(long _lType);
extern void SND_CALL SND_fn_vFadeOutTheme(void);

extern SND_tdxHandle SND_fn_lCreateMicroSound(void);
extern void SND_fn_vDestroyMicroSound(SND_tdxHandle indice);
extern void SND_fn_vDestroyAllMicroSound(void);

extern SndBool SND_fn_bReleaseDriverSound(void);
extern SndBool SND_fn_bRestoreDriverSound(void);
extern void SND_fn_vReleaseDriverSound(void);
extern void SND_fn_vRestoreDriverSound(void);
extern void SND_fn_vForceReleaseDriverSound(void);
extern void SND_fn_vForceRestoreDriverSound(void);

extern long SND_fn_lGetVolumeSound(void);
extern void SND_fn_vSetVolumeSound(long vol);

extern void SND_fn_vSetStereoSound(SndBool active);
extern SndBool SND_fn_bGetStereoSound(void);
extern SndBool SND_fn_bIsMusicPlayingSound(void);
extern void SND_fn_vSetReverseStereoSound(SndBool active);
extern SndBool SND_fn_bGetReverseStereoSound(void);

extern void SND_fn_vGetTargetLabelSound(char* name,int nb_char);
extern void SND_fn_vSetupTargetSound(void);
extern SndBool SND_fn_bCanSetupTargetSound(void);

extern SND_tdxHandle SND_fn_lCreateNewBufferSound(unsigned long nb_samples,unsigned short uwResolution,unsigned short uwNbChannels,unsigned long ulFreq,SoundParam* par,td_pfn_vRefreshBufferClient callback,SND_tdxHandle user_id);
extern void SND_fn_vDeleteBufferSound(SND_tdxHandle id_buffer);
extern void SND_fn_vPauseBufferSound(SND_tdxHandle id_buffer);
extern void SND_fn_vResumeBufferSound(SND_tdxHandle id_buffer);
extern SndReal SND_fn_rGetPosBufferSound(SND_tdxHandle id_buffer);
extern void SND_fn_vSetParamBufferSound(SND_tdxHandle id_buffer,SoundParam* par);
extern SND_tdxHandle SND_fn_lCreateNewBufferExSound(SND_tdstFormat* pformat,SND_tdstCallback* pCallback,SoundParam* par,SND_tdxHandle user_id);
extern long SND_fn_lGetPosBufferExSound(SND_tdxHandle id_buffer);
extern long SND_fn_lPushBufferExSound(SND_tdxHandle id_buffer,SND_tdstStackBuffer* pStack);

extern SND_tdstBlockEvent* SND_fn_pstGetLastEventForObjectTypeSound(long type);

extern long	SND_fn_lGetNbVoiceOptimumSound(void);
extern long	SND_fn_lGetNbVoiceWishedSound(void);
extern void	SND_fn_vSetNbVoiceWishedSound(long nb);

extern SND_tduRefEvt SND_fn_uGenerateEventPlaySound(void* data,SND_tdstFormat* pformat,SndBool loop);
extern SND_tduRefEvt SND_fn_uGenerateEventStopSound(SND_tduRefEvt event);
extern void SND_fn_vDestroyEventSound(SND_tduRefEvt event);

extern SndBool	SND_fn_bTestFormatRecordSound(SND_tdstFormat* pformat,int flags);
extern SND_tdxHandle		SND_fn_lCreateBufferRecordSound(SND_tdstFormat* pformat,SND_tdstCallback* pCallback);
extern SndBool	SND_fn_bIsBufferFullDuplexRecordSound(SND_tdxHandle id_buffer);
extern SndBool	SND_fn_bStartRecordSound(SND_tdxHandle id_buffer);
extern void		SND_fn_vStopRecordSound(SND_tdxHandle id_buffer);
extern SndBool	SND_fn_bIsWorkingRecordSound(SND_tdxHandle id_buffer);
extern long		SND_fn_lPushBufferToRecordSound(SND_tdxHandle id_buffer,void* ptr,int size_ptr);
extern SndBool	SND_fn_bManageMsgForRecordSound(long p_msg);
extern unsigned char SND_fn_ucGetInstantVuMeterRecordSound(void);
#define FORMATREC_RESOLUTION 1
#define FORMATREC_FREQUENCY 2
#define FORMATREC_NBCHANNEL 4
#define FORMATREC_ZIP 8

#define EVT_FANTOME_ID -1
#define EVT_FANTOME_PTR NULL
#define SND_C_OBJET_FANTOME -1

#define SND_C_TYPE_FANTOME 0

#define SND_C_LINE_FANTOME ((SND_tdxHandle)NULL)

#define SND_C_POS_UNKNOWN -1
#define SND_C_POS_ENDED -2

#define SND_C_LENGTH_UNKNOWN -1

#define C_INITSOUND_FAILED 0
#define C_INITSOUND_OK 1

#define SND_C_EVT_CALLBACK_FAILED -1
#define SND_C_EVT_FAILED -2

#define SND_C_NO_DOPPLER (M_IntToRealSnd(0))
#define SND_C_NORMAL_DOPPLER (M_IntToRealSnd(1))

#define NO_FILTRE 0
#define NO_REVERB 0
#define NO_EFFECT 0

#endif

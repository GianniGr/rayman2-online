#ifndef _SND_PC_H_
#define _SND_PC_H_

SND_tdxHandle	FUN_10006310(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
SndBool	FUN_10006510(SND_tdxHandle voice,SoundParam *par);
SndBool	FUN_100065b0(SND_tdxHandle voice);
void	FUN_100065e0(SND_tdxHandle voice);
void	FUN_10006620(SND_tdxHandle voice);
void	FUN_10006630(SND_tdxHandle voice);
int		FUN_10006640(SND_tdstInitStruct *pInitStruct);
void	FUN_10006680(void);
SndReal	FUN_100066c0(SND_tdxHandle voice);
SndBool	FUN_10006810(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
void	FUN_10006830(tdstBlockResourceMem *mem);
SND_tdxHandle	FUN_10006d30(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam *par);
SndBool	FUN_10006ec0(SND_tdxHandle voice,SoundParam *par);
SndBool	FUN_10006f10(SND_tdxHandle voice,tduRefRes new_res);
SndBool	FUN_10006f40(SND_tdxHandle voice,tduRefRes new_res,SndReal rDuration);
SndBool	FUN_10006fa0(SND_tdxHandle voice,tduRefRes new_res);
void	FUN_10006fc0(SND_tdxHandle voice);
void	FUN_10006ff0(SND_tdxHandle voice);
void	FUN_10007010(SND_tdxHandle voice);
int		SND_pc_fn_iCreateTransitionLock(SND_tdstInitStruct *pInitStruct);

/* 0x1000BEC0 */
typedef struct _SND_pc_tdstVirtualVoiceFunctions {
	SND_tdxHandle	(SND_CALL *pfn_lPlay)(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
	void	(SND_CALL *pfn_vStop)(SND_tdxHandle voice);
	SndBool	(SND_CALL *pfn_bSetParam)(SND_tdxHandle voice,SoundParam *par);
	void	(SND_CALL *pfn_vPause)(SND_tdxHandle voice);
	void	(SND_CALL *pfn_vResume)(SND_tdxHandle voice);
	SndReal	(SND_CALL *pfn_rGetPos)(SND_tdxHandle voice);
	SndReal	(SND_CALL *pfn_rGetLength)(SND_tdxHandle voice);
	void	(SND_CALL *pfn_vRemoveCallback)(SND_tdxHandle voice);
	SndBool	(SND_CALL *pfn_bTestIsPlaying)(SND_tdxHandle voice);
} SND_pc_tdstVirtualVoiceFunctions;

struct _SND_pc_tdstVirtualVoice;
SND_tdxHandle	FUN_10007930(SND_tdhVirtualModule hModule,tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
/* 0x10007930 */
SndBool	FUN_10007af0(SND_tdhVirtualModule hModule,struct _SND_pc_tdstVirtualVoice *pVoice,SoundParam *par);
SndBool	FUN_10007b90(SND_tdhVirtualModule hModule,struct _SND_pc_tdstVirtualVoice *pVoice);
void	FUN_10007c10(SND_tdhVirtualModule hModule,struct _SND_pc_tdstVirtualVoice *pVoice);
void	FUN_10007c80(SND_tdhVirtualModule hModule,struct _SND_pc_tdstVirtualVoice *pVoice);
void	FUN_10007ca0(SND_tdhVirtualModule hModule,struct _SND_pc_tdstVirtualVoice *pVoice);
SndReal	FUN_10007cd0(SND_tdhVirtualModule hModule,struct _SND_pc_tdstVirtualVoice *pVoice);
SND_tdhVirtualModule FUN_10007d10(long lNbVoices,SND_pc_tdstVirtualVoiceFunctions *pFunctions);
void	FUN_10007dd0(SND_tdhVirtualModule hModule);
void	FUN_10007e30(SND_tdhVirtualModule hModule);

#endif

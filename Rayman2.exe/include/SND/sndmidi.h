#ifndef SND_SNDMIDI_H
#define SND_SNDMIDI_H

#include "SND/sndres.h"

SndBool  SND_CALL SND_fn_bLoadResBinaryMidi(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);

SndBool  SND_CALL SND_fn_bSetParamMidi(SND_tdxHandle voice,SoundParam *par);

SndBool  SND_CALL SND_fn_bTestIsPlayingMidi(SND_tdxHandle voice);

int      SND_CALL SND_fn_iInitMidi(SND_tdstInitStruct *pInitStruct);

SND_tdxHandle	    SND_CALL SND_fn_lPlayMidi(tduRefRes res,SoundParam *par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);

void     SND_CALL SND_fn_vDesInitMidi(void);

void		SND_CALL SND_fn_vPauseMidi(SND_tdxHandle voice);

void     SND_CALL SND_fn_vResumeMidi(SND_tdxHandle voice);

void     SND_CALL SND_fn_vStopMidi(SND_tdxHandle voice);

void	    SND_CALL SND_fn_vUnLoadResMidi(tdstBlockResourceMem* mem);

SndReal	SND_CALL SND_fn_rGetPosMidi(SND_tdxHandle voice);

SndBool  SND_CALL SND_fn_bCanFreeDataMidi(void);

void		SND_CALL SND_fn_vReleaseDriverMidi(void);

void		SND_CALL SND_fn_vRestoreDriverMidi(void);

void			SND_CALL SND_fn_vSynchroMidi();

SND_tdxHandle		SND_CALL 	SND_fn_lPlayTransitionMidi(tduRefRes FirstRes,tduRefRes NextRes,SND_td_pfn_vSoundCallback transition_callback,SND_tdxHandle param_callback,SoundParam* par);
SndBool	SND_CALL SND_fn_bSetParamTransitionMidi(SND_tdxHandle voice,SoundParam* par);
SndBool	SND_CALL SND_fn_bSetNextTransitionMidi(SND_tdxHandle voice,tduRefRes new_res);

void			SND_CALL SND_fn_vStopTransitionMidi(SND_tdxHandle voice);

void			SND_CALL SND_fn_vResumeTransitionMidi(SND_tdxHandle voice);

void			SND_CALL SND_fn_vPauseTransitionMidi(SND_tdxHandle voice);

SndBool	SND_CALL  SND_fn_bDoTransitionWithFadeMidi(SND_tdxHandle voice,tduRefRes new_res);
SndBool	SND_CALL  SND_fn_bDoTransitionWithFadeMidi2( SND_tdxHandle voice, tduRefRes new_res, SndReal rDuration );

#endif

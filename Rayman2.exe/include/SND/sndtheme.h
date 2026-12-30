#ifndef SND_SNDTHEME_H
#define SND_SNDTHEME_H

#include "SND/sndres.h"

void SND_fn_vInitTheme(void);
void SND_fn_vDesInitTheme(void);
SND_tdxHandle SND_fn_lPlayTheme(long canal,tduRefRes num_res,SoundParam* par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback,SndBool* active);
SndBool SND_CALL SND_fn_bSetParamTheme(SND_tdxHandle canal,SoundParam* par);
SndBool SND_CALL SND_fn_bTestIsPlayingTheme(SND_tdxHandle canal);
SndBool SND_CALL SND_fn_bAnyPlayingTheme();
void SND_CALL SND_fn_vStopTheme(SND_tdxHandle canal);
void SND_CALL SND_fn_vPauseTheme(SND_tdxHandle canal);
void SND_CALL SND_fn_vResumeTheme(SND_tdxHandle canal);

SndBool SND_fn_bLoadResBinaryTheme(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
void SND_fn_vUnLoadResTheme(tdstBlockResourceMem* mem);
SndReal SND_CALL SND_fn_rGetPosTheme(SND_tdxHandle voice);

#endif

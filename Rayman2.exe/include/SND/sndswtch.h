#ifndef SND_SNDSWTCH_H
#define SND_SNDSWTCH_H

#include "SND/sndres.h"

SND_tdxHandle SND_fn_lPlaySwitch(tduRefRes num_res,SoundParam* par,long prio,SND_td_pfn_vSoundCallback fn_callback,SND_tdxHandle par_callback);
SndBool SND_CALL SND_fn_bSetParamSwitch(SND_tdxHandle voice,SoundParam* par);
SndBool SND_CALL SND_fn_bTestIsPlayingSwitch(SND_tdxHandle voice);
void SND_CALL SND_fn_vStopSwitch(SND_tdxHandle voice);
void SND_CALL SND_fn_vPauseSwitch(SND_tdxHandle voice);
void SND_CALL SND_fn_vResumeSwitch(SND_tdxHandle voice);

SndBool SND_fn_bLoadResBinarySwitch(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);
/* 0x0045A9A0 */
SndBool SND_fn_bLoadResBinarySwitchOld(tdstBlockResourceDisk *disk,tdstBlockResourceMem *mem,char *pDataBloc);

SndReal SND_CALL SND_fn_rGetPosSwitch(SND_tdxHandle voice);

tduRefRes SND_fn_tduGetLowestResourceSwitch(tduRefRes uHighRes,SoundParam* par,SndBool eval);
/* 0x004537E0 */
long SND_fn_lGetSwitchIndice(long objecttype,SND_tdxHandle objectid,tduRefRes uRes);

#endif

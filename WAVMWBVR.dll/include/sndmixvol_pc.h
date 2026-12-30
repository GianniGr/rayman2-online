#ifndef _SNDMIXVOL_PC_H_
#define _SNDMIXVOL_PC_H_

#include <SDL3/SDL_audio.h>

long			SND_pc_fn_lOpenMixerVolume(SDL_AudioStream *hWaveOut);
long			SND_pc_fn_lCloseMixerVolume(void);

#endif

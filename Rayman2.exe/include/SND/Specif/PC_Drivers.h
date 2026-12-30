#ifndef SND_SPECIF_PC_DRIVERS_H
#define SND_SPECIF_PC_DRIVERS_H

void __cdecl SND_PC_fn_vLoadSxdDistances(RollOffParam *p_stRollOff);   /* 0x00458B60 */

void __cdecl SND_PC_fn_vLoadDriversFromIni(long *plAppInfo);   /* 0x00458CB0 */

/* whether Snd_Cpa.ini leaves the sample driver (WAVMWBVR) and the ADPCM driver (APMmxBVR) on */
SndBool __cdecl SND_PC_fn_bIsWavOn(void);
SndBool __cdecl SND_PC_fn_bIsAdpcmOn(void);

#endif

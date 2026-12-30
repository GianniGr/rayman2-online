#ifndef SND_SNDSPACE_H
#define SND_SNDSPACE_H

unsigned char SND_CALL SND_fn_ucDistanceToVolume(SndReal dist);

unsigned char SND_CALL SND_fn_ucDistanceToVolumeEx(SndReal dist,RollOffParam* rolloff);

SndReal SND_CALL SND_fn_rDopplerPitch(SndVector *src_pos,SndVector *src_vit,SndVector *mic_pos,SndVector *mic_vit);

void			 SND_CALL SND_fn_vSetDopplerFactor(SndReal factor);

unsigned char SND_CALL SND_fn_ucPositionToPan(SndVector *src, SndVector *mic,
                                               SndVector *mic_nor, SndVector *mic_tan);

unsigned char SND_CALL SND_fn_ucPositionToDolby(SndVector *src, SndVector *mic,
                                                 SndVector *mic_nor);

void SND_CALL SND_fn_vSetDefaultRollOff(RollOffParam* rolloff);

void SND_CALL SND_fn_vGetDefaultRollOff(RollOffParam* rolloff);

#endif

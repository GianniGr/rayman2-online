#ifndef _SDL_SNDAHEAD_H_
#define _SDL_SNDAHEAD_H_

#include "sndres.h"

/* The streams of the ADPCM driver, read ahead of time by a thread of their own (sdl_sndahead.c).
   A handle is OPENFILESND_FAILED or a stream of this module, never a file of SND/sndfile.h. */
void			SND_pc_fn_vInitStreamAhead(void);
void			SND_pc_fn_vDesInitStreamAhead(void);
void			SND_pc_fn_vAskStreamAhead(tdstBlockResourceMem *p_stRes);
tdhSndFile		SND_pc_fn_hOpenStreamAhead(char *szFileName,char *szPath);
unsigned long	SND_pc_fn_ulReadStreamAhead(tdhSndFile hStream,unsigned long ulNbBytes,void *p_vDest);
void			SND_pc_fn_vSeekStreamAhead(tdhSndFile hStream,unsigned long ulOffset,unsigned long ulOrigin);
void			SND_pc_fn_vCloseStreamAhead(tdhSndFile hStream);

#endif /* _SDL_SNDAHEAD_H_ */

#ifndef __SND_PC_SNDFILE_H__
#define __SND_PC_SNDFILE_H__

#define SND_PC_C_iMaxDataDirectory  0x10
#define SND_PC_C_iMaxPathLength     0x100

#include "SND/sndtype.h"
tdhSndFile		SND_fn_hOpenFileSnd(const char *szName,unsigned long ulAccess);
int				SND_fn_bReadFileSnd(tdhSndFile hFile,void *pvDst,unsigned long ulNb,unsigned long *p_ulRead);
unsigned long	SND_fn_ulSeekFileSnd(tdhSndFile hFile,unsigned long ulOffset,unsigned long ulOrigin);
int				SND_fn_bCloseFileSnd(tdhSndFile hFile);

#endif

/*
 =======================================================================================
  Name        : sdl_sndahead.c
  Description : Streams of the ADPCM driver read ahead of time (docs/DEVIATIONS.md 110)

  The driver opens and reads its streams inside its critical section, which every sound call
  of the engine takes too: on a slow disk the picture waited for the next piece of the music.
  - The piece that plays next is known while the current one plays: a thread reads the whole
    file into memory (SND_pc_fn_vAskStreamAhead), outside the critical section.
  - A stream takes its bytes from that memory. Without it (a sound that starts at once, a disk
    slower than the piece is long) it reads the file as the original does, and changes to the
    memory when that is there. The bytes are the same either way.
  - Lock order: the driver's critical section, then gs_p_stAheadLock; no file is read, opened
    or closed under gs_p_stAheadLock.
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include "SNDinc.h"
#include "sndres.h"
#include "SND/sndfile.h"
#include "sdl_sndahead.h"

/* files kept: the pieces that play, the ones that follow, and a few that come back */
#define C_lNbAhead			8
#define C_lMaxNameAhead		256
#define C_ulBlockAhead		0x40000UL		/* most files need one */
/* longer files (the title music, 4 MB) are read from the disk as they play: C_lNbAhead times this is the most
   memory taken; a target with little memory lowers both */
#define C_ulMaxAhead		0x80000UL

typedef enum tdeAheadState_
{
	AHEAD_FREE,
	AHEAD_ASKED,
	AHEAD_READING,
	AHEAD_READY
} tdeAheadState;

typedef struct tdstAhead_
{
	tdeAheadState	eState;
	char			szFileName[C_lMaxNameAhead];	/* as the resource names it */
	char			*d_cData;
	unsigned long	ulSize;
	long			lNbUsers;						/* streams that read d_cData */
	unsigned long	ulLastUse;
} tdstAhead;

typedef struct tdstStreamAhead_
{
	char			szFileName[C_lMaxNameAhead];
	tdstAhead		*p_stAhead;						/* NULL: from hFile */
	tdhSndFile		hFile;
	unsigned long	ulPos;
} tdstStreamAhead;

static tdstAhead		gs_a_stAhead[C_lNbAhead];
static unsigned long	gs_ulUseCount = 0;
static SDL_Mutex		*gs_p_stAheadLock = NULL;
static SDL_Condition	*gs_p_stAheadAsked = NULL;
static SDL_Thread		*gs_p_stAheadThread = NULL;
static SndBool			gs_bAheadStop = FALSE;

#define M_pstStream(hStream)		((tdstStreamAhead *)(hStream))
#define M_bIsNoStream(hStream)		((hStream) == NULL || (hStream) == OPENFILESND_FAILED)

/* under gs_p_stAheadLock */
static tdstAhead *fn_p_stFindAhead(const char *szFileName)
{
	long i;

	for (i = 0; i < C_lNbAhead; i++)
	{
		if (gs_a_stAhead[i].eState != AHEAD_FREE && SDL_strcasecmp(gs_a_stAhead[i].szFileName,szFileName) == 0)
			return &gs_a_stAhead[i];
	}
	return NULL;
}

/* the whole file szFileName in memory; NULL if it is too long or cannot be read (the stream's own open reports it) */
static char *fn_d_cReadFile(char *szFileName,unsigned long *p_ulSize)
{
	char			szPath[C_lMaxNameAhead];
	char			*d_cData = NULL;
	char			*d_cNew;
	tdhSndFile		hFile;
	unsigned long	ulSize = 0;
	unsigned long	ulRead;

	hFile = SND_fn_hFindAndOpenFile(szFileName,szPath);
	if (hFile == OPENFILESND_FAILED)
		return NULL;
	do
	{
		d_cNew = ulSize < C_ulMaxAhead ? (char *)SDL_realloc(d_cData,ulSize + C_ulBlockAhead) : NULL;
		if (d_cNew == NULL)
		{
			SDL_free(d_cData);
			d_cData = NULL;
			break;
		}
		d_cData = d_cNew;
		ulRead = SND_fn_dwReadFileSnd(hFile,C_ulBlockAhead,d_cData + ulSize);
		ulSize += ulRead;
	} while (ulRead == C_ulBlockAhead);
	SND_fn_vCloseFileSnd(hFile);
	if (d_cData != NULL && (d_cNew = (char *)SDL_realloc(d_cData,ulSize + 1)) != NULL)	/* give back the rest */
		d_cData = d_cNew;
	*p_ulSize = ulSize;
	return d_cData;
}

static int SDLCALL fn_iReadAheadThread(void *p_vData)
{
	char			szFileName[C_lMaxNameAhead];
	tdstAhead		*p_stAhead;
	char			*d_cData;
	unsigned long	ulSize;
	long			i;

	(void)p_vData;
	SDL_LockMutex(gs_p_stAheadLock);
	while (!gs_bAheadStop)
	{
		p_stAhead = NULL;
		for (i = 0; i < C_lNbAhead; i++)	/* the one asked first */
		{
			if (gs_a_stAhead[i].eState == AHEAD_ASKED
				&& (p_stAhead == NULL || gs_a_stAhead[i].ulLastUse < p_stAhead->ulLastUse))
				p_stAhead = &gs_a_stAhead[i];
		}
		if (p_stAhead == NULL)
		{
			SDL_WaitCondition(gs_p_stAheadAsked,gs_p_stAheadLock);
			continue;
		}
		p_stAhead->eState = AHEAD_READING;
		SDL_strlcpy(szFileName,p_stAhead->szFileName,sizeof(szFileName));
		SDL_UnlockMutex(gs_p_stAheadLock);
		ulSize = 0;
		d_cData = fn_d_cReadFile(szFileName,&ulSize);
		SDL_LockMutex(gs_p_stAheadLock);
		p_stAhead->d_cData = d_cData;
		p_stAhead->ulSize = ulSize;
		p_stAhead->eState = d_cData != NULL ? AHEAD_READY : AHEAD_FREE;
	}
	SDL_UnlockMutex(gs_p_stAheadLock);
	return 0;
}

/* without the thread every stream reads its file as the original does */
void SND_pc_fn_vInitStreamAhead(void)
{
	if (gs_p_stAheadThread != NULL)
		return;
	gs_bAheadStop = FALSE;
	if (gs_p_stAheadLock == NULL)
		gs_p_stAheadLock = SDL_CreateMutex();
	if (gs_p_stAheadAsked == NULL)
		gs_p_stAheadAsked = SDL_CreateCondition();
	if (gs_p_stAheadLock != NULL && gs_p_stAheadAsked != NULL)
		gs_p_stAheadThread = SDL_CreateThread(fn_iReadAheadThread,"SndStreamAhead",NULL);
}

/* the driver's buffers are gone: nothing reads a stream any more */
void SND_pc_fn_vDesInitStreamAhead(void)
{
	long i;

	if (gs_p_stAheadThread == NULL)
		return;
	SDL_LockMutex(gs_p_stAheadLock);
	gs_bAheadStop = TRUE;
	SDL_SignalCondition(gs_p_stAheadAsked);
	SDL_UnlockMutex(gs_p_stAheadLock);
	SDL_WaitThread(gs_p_stAheadThread,NULL);
	gs_p_stAheadThread = NULL;
	for (i = 0; i < C_lNbAhead; i++)
	{
		if (gs_a_stAhead[i].lNbUsers == 0)
		{
			SDL_free(gs_a_stAhead[i].d_cData);
			SDL_memset(&gs_a_stAhead[i],0,sizeof(gs_a_stAhead[i]));
		}
	}
}

static void fn_vAskFile(const char *szFileName)
{
	tdstAhead	*p_stAhead;
	char		*d_cOld = NULL;
	long		i;

	if (gs_p_stAheadThread == NULL || SDL_strlen(szFileName) >= C_lMaxNameAhead)
		return;
	SDL_LockMutex(gs_p_stAheadLock);
	p_stAhead = fn_p_stFindAhead(szFileName);
	if (p_stAhead == NULL)
	{
		for (i = 0; i < C_lNbAhead; i++)	/* a free place, else the file unused for longest */
		{
			if (gs_a_stAhead[i].eState == AHEAD_FREE)
			{
				p_stAhead = &gs_a_stAhead[i];
				break;
			}
			if (gs_a_stAhead[i].eState == AHEAD_READY && gs_a_stAhead[i].lNbUsers == 0
				&& (p_stAhead == NULL || gs_a_stAhead[i].ulLastUse < p_stAhead->ulLastUse))
				p_stAhead = &gs_a_stAhead[i];
		}
		if (p_stAhead != NULL)
		{
			d_cOld = p_stAhead->d_cData;
			p_stAhead->d_cData = NULL;
			p_stAhead->ulSize = 0;
			SDL_strlcpy(p_stAhead->szFileName,szFileName,sizeof(p_stAhead->szFileName));
			p_stAhead->eState = AHEAD_ASKED;
			SDL_SignalCondition(gs_p_stAheadAsked);
		}
	}
	if (p_stAhead != NULL)
		p_stAhead->ulLastUse = ++gs_ulUseCount;
	SDL_UnlockMutex(gs_p_stAheadLock);
	SDL_free(d_cOld);
}

/* p_stRes plays next */
void SND_pc_fn_vAskStreamAhead(tdstBlockResourceMem *p_stRes)
{
	if (p_stRes != NULL && p_stRes->uRes.stSample.bStream)
		fn_vAskFile(p_stRes->uRes.stSample.uData.stStream.szFileName);
}

/* the stream reads from memory from now on, if its file is there */
static SndBool fn_bTakeAhead(tdstStreamAhead *p_stStream)
{
	tdstAhead *p_stAhead;

	if (gs_p_stAheadThread == NULL)
		return FALSE;
	SDL_LockMutex(gs_p_stAheadLock);
	p_stAhead = fn_p_stFindAhead(p_stStream->szFileName);
	if (p_stAhead != NULL && p_stAhead->eState == AHEAD_READY)
	{
		p_stAhead->lNbUsers++;
		p_stAhead->ulLastUse = ++gs_ulUseCount;
		p_stStream->p_stAhead = p_stAhead;
	}
	SDL_UnlockMutex(gs_p_stAheadLock);
	return p_stStream->p_stAhead != NULL;
}

/* szPath (256): the file's path when it is opened here, else its name, for the caller's message */
tdhSndFile SND_pc_fn_hOpenStreamAhead(char *szFileName,char *szPath)
{
	tdstStreamAhead *d_stStream = (tdstStreamAhead *)SDL_calloc(1,sizeof(tdstStreamAhead));

	SDL_strlcpy(szPath,szFileName,C_lMaxNameAhead);
	if (d_stStream == NULL)
		return OPENFILESND_FAILED;
	SDL_strlcpy(d_stStream->szFileName,szFileName,sizeof(d_stStream->szFileName));
	d_stStream->hFile = OPENFILESND_FAILED;
	if (!fn_bTakeAhead(d_stStream))
	{
		d_stStream->hFile = SND_fn_hResolveAndOpenFile(szFileName,szPath);
		if (d_stStream->hFile == OPENFILESND_FAILED)
		{
			SDL_free(d_stStream);
			return OPENFILESND_FAILED;
		}
		fn_vAskFile(szFileName);
	}
	return (tdhSndFile)d_stStream;
}

unsigned long SND_pc_fn_ulReadStreamAhead(tdhSndFile hStream,unsigned long ulNbBytes,void *p_vDest)
{
	tdstStreamAhead	*p_stStream = M_pstStream(hStream);
	unsigned long	ulRead;

	if (M_bIsNoStream(hStream))
		return 0;
	if (p_stStream->p_stAhead == NULL && fn_bTakeAhead(p_stStream))
	{
		SND_fn_vCloseFileSnd(p_stStream->hFile);
		p_stStream->hFile = OPENFILESND_FAILED;
	}
	if (p_stStream->p_stAhead != NULL)
	{
		ulRead = 0;
		if (p_stStream->ulPos < p_stStream->p_stAhead->ulSize)
			ulRead = SDL_min(ulNbBytes,p_stStream->p_stAhead->ulSize - p_stStream->ulPos);
		SDL_memcpy(p_vDest,p_stStream->p_stAhead->d_cData + p_stStream->ulPos,ulRead);
	}
	else
		ulRead = SND_fn_dwReadFileSnd(p_stStream->hFile,ulNbBytes,p_vDest);
	p_stStream->ulPos += ulRead;
	return ulRead;
}

/* a distance is a signed 32-bit value, as SND_fn_ulSeekFileSnd's; a place before the file fails there too */
void SND_pc_fn_vSeekStreamAhead(tdhSndFile hStream,unsigned long ulOffset,unsigned long ulOrigin)
{
	tdstStreamAhead	*p_stStream = M_pstStream(hStream);
	long			lPos;

	if (M_bIsNoStream(hStream))
		return;
	lPos = (long)(int)ulOffset + (ulOrigin == SEEKFILESND_CURRENT ? (long)p_stStream->ulPos : 0);
	if (lPos < 0)
		return;
	p_stStream->ulPos = (unsigned long)lPos;
	if (p_stStream->p_stAhead == NULL)
		SND_fn_dwSeekFileSnd(p_stStream->hFile,p_stStream->ulPos,SEEKFILESND_BEGIN);
}

void SND_pc_fn_vCloseStreamAhead(tdhSndFile hStream)
{
	tdstStreamAhead *p_stStream = M_pstStream(hStream);

	if (M_bIsNoStream(hStream))
		return;
	if (p_stStream->p_stAhead != NULL)
	{
		SDL_LockMutex(gs_p_stAheadLock);
		p_stStream->p_stAhead->lNbUsers--;
		SDL_UnlockMutex(gs_p_stAheadLock);
	}
	else
		SND_fn_vCloseFileSnd(p_stStream->hFile);
	SDL_free(p_stStream);
}

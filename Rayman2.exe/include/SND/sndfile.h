#ifndef _SNDFILE_H_
#define _SNDFILE_H_

#include "SND/snddef.h"
#include "SND/Specif/PC_Win32.h"
#include "SND/sndtype.h"

		/* a handle is a stream of the C runtime (SND/SND_file.c) */
		#define OPENFILESND_READ		0x80000000UL
		#define OPENFILESND_WRITE		0x40000000UL
		#define OPENFILESND_FAILED		((tdhSndFile)(long)-1)
		#define SEEKFILESND_BEGIN		0
		#define SEEKFILESND_CURRENT		1

typedef struct {
	unsigned char day;
	unsigned char	month;
	unsigned char	year;
}tdstDate;

typedef struct {
	unsigned char hour;
	unsigned char	minute;
	unsigned char	second;
}tdstTime;

SndBool		SND_CALL SND_fn_bLoadDataInMem(void* adr,unsigned long ulNbBytes,char* czFileName,unsigned long ulOffset);
SndBool		SND_CALL SND_fn_bLoadDataInMemAndSwap(void* adr,unsigned long ulNbBytes,char* czFileName,unsigned long ulOffset,SndBool bSwap);

void      SND_CALL SND_fn_vAddDataDirectory(const char* czDir);
int       SND_CALL SND_fn_iGetIdDataDirectory(const char* szDir);
SndBool   SND_CALL SND_fn_bIsDataDirectory(const char* szDir);
void      SND_CALL SND_fn_vResolveFileName(char* RelativeName,char* AbsoluteName);
tdhSndFile SND_CALL SND_fn_hFindAndOpenFile(char* RelativeName,char* AbsoluteName);
tdhSndFile SND_CALL SND_fn_hResolveAndOpenFile(char* RelativeName,char* AbsoluteName);

void      SND_CALL SND_fn_vSetSoftDirectory(char* czDir);
char*		SND_CALL SND_fn_szGetSoftDirectory(void);

tdhSndFile	SND_CALL SND_fn_hOpenFileReadSnd(char * czFileName);
unsigned long	SND_CALL SND_fn_dwReadFileSnd(tdhSndFile hSndFile,unsigned long dwNbBytes,void * ptr);
unsigned long	SND_CALL SND_fn_dwSeekFileSnd(tdhSndFile hSndFile,unsigned long dwOffset,unsigned long dwOrigin);
void			SND_CALL SND_fn_vCloseFileSnd(tdhSndFile hSndFile);
unsigned long SND_fn_dwGetSizeFileSnd(tdhSndFile hSndFile);

tdhSndFileAsync	SND_CALL SND_fn_hOpenFileReadAsyncSnd(char * czFileName);
unsigned long		SND_CALL SND_fn_dwReadFileAsyncSnd(tdhSndFileAsync hSndFile,unsigned long dwNbBytes,unsigned long dwOffset,void * ptr);
void				SND_CALL SND_fn_vCloseFileAsyncSnd(tdhSndFileAsync hSndFile);
SndBool			SND_CALL SND_fn_bTestLastAsyncReadSnd(tdhSndFileAsync hSndFile);
void				SND_CALL SND_fn_vAbortLastAsyncReadSnd(tdhSndFileAsync hSndFile);

#endif

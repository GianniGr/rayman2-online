/*
 =======================================================================================
  Name        : SND_file.c
  Description : Sound files in C-ANSI file mode

  The file calls of SND/sndfile.c on the C runtime's streams.
  A handle is the FILE pointer. The banks (sndldbin.c), the streams and transitions of the
  sample driver and APM's ADPCM streams reach the files only through sndfile.c's API, so a
  handle never leaves this module's functions. Each function gives what the Win32 call of
  the original gives for the arguments sndfile.c passes: read or create-for-write opens,
  32-bit signed seeks from the start or the current position, plain reads, writes and
  closes, the working directory.
 =======================================================================================
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SND/snddef.h"

#include "cpa_std.h"
/* LINUX: LDR/Specif/u_script.h (a Windows path) */
#define M_iChangeDir(szDir)				_chdir(szDir)
#define M_szGetDir(szDir,iMax)			_getcwd((szDir),(iMax))

#include "SND/sndtype.h"
#include "SND/sndfile.h"

/* A failed seek or size (the original gives INVALID_SET_FILE_POINTER / INVALID_FILE_SIZE) */
#define C_ulFileFailed					0xFFFFFFFFUL

/* A handle that is no open file (NULL, failed open): the Win32 calls fail on it and do nothing,
   while the C runtime would stop the process. The drivers seek and read a failed open. */
#define SND_M_bIsNoFile(hFile)			((hFile) == NULL || (hFile) == OPENFILESND_FAILED)

/*
 ----------------------------------------------------------------------------------------
  Description   : Write access opens for update ("r+b", the Win32 branch opens existing files
                  only), else for reading ("rb")
 ----------------------------------------------------------------------------------------
 */
tdhSndFile SND_fn_hOpenFileSnd(const char *szName,unsigned long ulAccess)
{
	FILE *p_stFile = fopen(szName,(ulAccess & OPENFILESND_WRITE) ? "r+b" : "rb");

	return p_stFile != NULL ? (tdhSndFile)p_stFile : OPENFILESND_FAILED;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Synchronous read: the bytes read go to *p_ulRead; end of file is not an
                  error
 ----------------------------------------------------------------------------------------
 */
int SND_fn_bReadFileSnd(tdhSndFile hFile,void *pvDst,unsigned long ulNb,unsigned long *p_ulRead)
{
	size_t ulRead;

	if (SND_M_bIsNoFile(hFile))
	{
		*p_ulRead = 0;
		errno = EBADF;
		return 0;
	}
	ulRead = fread(pvDst,1,ulNb,(FILE *)hFile);
	*p_ulRead = (unsigned long)ulRead;
	return ferror((FILE *)hFile) ? 0 : 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Seek by a 32-bit signed distance (SetFilePointer's: the callers pass
                  negative distances as unsigned long, SndAdpcm.c -8) from the start (0) or
                  the current position (1); the new position, or C_ulFileFailed
 ----------------------------------------------------------------------------------------
 */
unsigned long SND_fn_ulSeekFileSnd(tdhSndFile hFile,unsigned long ulOffset,unsigned long ulOrigin)
{
	long lPosition;

	if (SND_M_bIsNoFile(hFile) || (ulOrigin != SEEKFILESND_BEGIN && ulOrigin != SEEKFILESND_CURRENT))
	{
		errno = EBADF;
		return C_ulFileFailed;
	}
	if (fseek((FILE *)hFile,(long)(int)ulOffset,ulOrigin == SEEKFILESND_BEGIN ? SEEK_SET : SEEK_CUR) != 0)
		return C_ulFileFailed;
	lPosition = ftell((FILE *)hFile);
	return lPosition < 0 ? C_ulFileFailed : (unsigned long)lPosition;
}

/* closing no file fails and does nothing, as CloseHandle on an invalid handle */
int SND_fn_bCloseFileSnd(tdhSndFile hFile)
{
	if (SND_M_bIsNoFile(hFile))
	{
		errno = EBADF;
		return 0;
	}
	return fclose((FILE *)hFile) == 0;
}


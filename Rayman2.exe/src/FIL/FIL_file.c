/*
 =======================================================================================
  Name        : FIL_file.c
  Description : The save code's file copy and current folder in C-ANSI file mode

  CopyFileA and GetCurrentDirectoryA on the C runtime, behind FIL_fn_bCopyFile and
  FIL_fn_ulGetCurrentDirectory (FIL/File.h). The save slots copy their files with it
  (GAM_PC_fn_bCopyDirectoryTree) and later sort the slots by the write time of their
  General.sav, so the copy keeps the source's write time and read-only state, as
  CopyFileA does.
 =======================================================================================
 */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "SND/snddef.h"


#include "FIL/Specif/PC_File.h"
#include "cpa_std.h"

#define C_ulCopyBlock   0x4000

/*
 ----------------------------------------------------------------------------------------
  Description   : Copy szSrc to szDst (replaced unless bFailIfExists). The copy gets the
                  source's access and write times and its read-only state.
  Returns       : nonzero on success, as CopyFileA
 ----------------------------------------------------------------------------------------
 */
int __cdecl FIL_fn_bCopyFile(const char *szSrc, const char *szDst, int bFailIfExists)
{
    static char     a_cBlock[C_ulCopyBlock];
    FILE           *p_stSrc;
    FILE           *p_stDst;
    size_t          ulRead;
    int             bOk = 1;
    struct stat     stStat;
    struct utimbuf stTimes;
    /* stat and utime take the target's paths (LDR/Specif/u_files.h) */
    char            szSrcSystem[LDR_C_lMaxPath];
    char            szDstSystem[LDR_C_lMaxPath];

    szSrc = LDR_fn_szSystemPath(szSrc, szSrcSystem);
    szDst = LDR_fn_szSystemPath(szDst, szDstSystem);

    if ( stat(szSrc, &stStat) != 0 )
        return 0;
    if ( bFailIfExists && _access(szDst, 0) == 0 )
        return 0;

    p_stSrc = fopen(szSrc, "rb");
    if ( p_stSrc == NULL )
        return 0;
    /* a read-only target does not open: the copy fails, as CopyFileA */
    p_stDst = fopen(szDst, "wb");
    if ( p_stDst == NULL )
    {
        fclose(p_stSrc);
        return 0;
    }
    while ( (ulRead = fread(a_cBlock, 1, sizeof(a_cBlock), p_stSrc)) > 0 )
    {
        if ( fwrite(a_cBlock, 1, ulRead, p_stDst) != ulRead )
        {
            bOk = 0;
            break;
        }
    }
    if ( ferror(p_stSrc) )
        bOk = 0;
    fclose(p_stSrc);
    if ( fclose(p_stDst) != 0 )
        bOk = 0;
    if ( !bOk )
    {
        remove(szDst);
        return 0;
    }

    stTimes.actime = stStat.st_atime;
    stTimes.modtime = stStat.st_mtime;
    (void)utime(szDst, &stTimes);   /* the copy stands without its times */
    if ( (stStat.st_mode & _S_IWRITE) == 0 )
        _chmod(szDst, _S_IREAD);
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The current folder into szOut (ulSize characters with the zero).
  Returns       : as GetCurrentDirectoryA: the length without the zero; if szOut is too
                  small, the size it needs (szOut left as it is); 0 on error
 ----------------------------------------------------------------------------------------
 */
unsigned long __cdecl FIL_fn_ulGetCurrentDirectory(unsigned long ulSize, char *szOut)
{
    char szFolder[1024];
    unsigned long ulLen;

    if ( _getcwd(szFolder, (int)sizeof(szFolder)) == NULL )
        return 0;
    ulLen = (unsigned long)strlen(szFolder);
    if ( ulLen + 1 > ulSize )
        return ulLen + 1;
    memcpy(szOut, szFolder, ulLen + 1);
    return ulLen;
}

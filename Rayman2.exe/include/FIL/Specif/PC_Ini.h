#ifndef __FIL_SPECIF_PC_INI_H__
#define __FIL_SPECIF_PC_INI_H__

#include "SND/snddef.h"
/* Ini files on the C runtime (FIL/FIL_ini.c), same results as the Win32 profile string API */
unsigned long __cdecl FIL_fn_ulGetProfileString(const char *szSection, const char *szKey,
                                                    const char *szDefault, char *szReturn,
                                                    unsigned long ulSize, const char *szFileName);
int __cdecl FIL_fn_bWriteProfileString(const char *szSection, const char *szKey,
                                           const char *szValue, const char *szFileName);
/* The temp folder on the C runtime (FIL/FIL_path.c) */
unsigned long __cdecl FIL_fn_ulGetTempPath(unsigned long ulSize, char *szOut);
#include <stdint.h>
#include <stdio.h>
/* The save code's file calls on the C runtime: search through _findfirst & co (io.h; the
   LINUX target declares them in LDR/Specif/u_script.h), copy and current folder in
   FIL/FIL_file.c. Results as the Win32 calls: nonzero on success. */
#include "cpa_std.h"
#define FIL_PC_tdhFind                              intptr_t
#define FIL_PC_tdstFindData                         struct _finddata_t
#define FIL_PC_C_hInvalidFind                       ((intptr_t)-1)
#define FIL_PC_M_bFindNextFile(hFind, p_stData)     (_findnext((hFind), (p_stData)) == 0)
#define FIL_PC_M_bFindClose(hFind)                  (_findclose(hFind) == 0)
#define FIL_PC_M_bFindIsDirectory(p_stData)         (((p_stData)->attrib & _A_SUBDIR) != 0)
#define FIL_PC_M_szFindName(p_stData)               ((p_stData)->name)
#define FIL_PC_M_bDeleteFile(szPath)                (remove(szPath) == 0)
#define FIL_PC_M_bRemoveDirectory(szPath)           (_rmdir(szPath) == 0)
#define FIL_PC_M_bSetCurrentDirectory(szPath)       (_chdir(szPath) == 0)
int __cdecl FIL_fn_bCopyFile(const char *szSrc, const char *szDst, int bFailIfExists);
unsigned long __cdecl FIL_fn_ulGetCurrentDirectory(unsigned long ulSize, char *szOut);

#endif

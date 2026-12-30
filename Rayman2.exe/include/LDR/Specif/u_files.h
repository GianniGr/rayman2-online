/****************************************
 * u_files.h
 * File names of the targets whose file system is not the engine's: the
 * shared code spells Windows paths ('\', any case), the target's own files
 * are reached here. Reached through cpa_std.h, as the original engine's
 * console headers reach theirs: the shared code's C runtime file calls are
 * the target's (LDR/Specif/U_files.c), "Windows compatible".
 ****************************************/

#ifndef __U_FILES_H__
#define __U_FILES_H__

/* the C library's declarations first: the names below take their place */
#include <stdio.h>

/* longest path the target's file calls take */
#define LDR_C_lMaxPath              1024

/* a Windows path as the target knows it: '\' becomes '/', each name takes the
 * case it has on disk (the first match); a name not found and what follows it
 * stay as written. szSystem holds LDR_C_lMaxPath characters; returns it. */
extern char *LDR_fn_szSystemPath( const char *szPath, char *szSystem );

extern FILE *LDR_fn_p_stOpenFile( const char *szName, const char *szMode );
extern int LDR_fn_iRemoveFile( const char *szName );

#define fopen( a, b )               LDR_fn_p_stOpenFile( a, b )
#define remove( a )                 LDR_fn_iRemoveFile( a )

/* message box styles of Erm_fn_iMessageBox, in the Windows encoding that its SDL body
 * decodes (ERM/sdl_erm.c) */
#define MB_OK                       0x00000000
#define MB_RETRYCANCEL              0x00000005
#define MB_ICONERROR                0x00000010
#define MB_ICONSTOP                 0x00000010
#define MB_ICONEXCLAMATION          0x00000030
#define MB_TOPMOST                  0x00040000

#endif /*__U_FILES_H__*/

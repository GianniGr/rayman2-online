/****************************************
 * u_script.h
 * C runtime names of the targets without the Microsoft C runtime: the
 * names the shared code spells, one branch per target. Reached through
 * cpa_std.h. As the original engine's console headers: a name the target's
 * C library has is mapped to it (macro), a name it lacks is declared here
 * and implemented in LDR/Specif/U_script.c.
 ****************************************/

#ifndef _U_SCRIPT_H_
#define _U_SCRIPT_H_

/* the C library's declarations first: names below take the place of some */
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include <alloca.h>
#include <stdint.h>
#include <time.h>
#include <utime.h>

/* path size of the shared structures (GAM/GamOpt.h); the Microsoft C
 * runtime's _MAX_PATH, so the structures keep the Windows layout */
#define CPA_MAX_PATH                260
/* the Windows path size, as the original's console branches define it here */
#define MAX_PATH                    260
/* the Microsoft C runtime's name of it (GAM/Initeng.c) */
#define _MAX_PATH                   260

/*----------------------------------------------------------------------------
 * names the C library has, same arguments and result
 *--------------------------------------------------------------------------*/
#define _stricmp( a, b )            strcasecmp( a, b )
#define _strnicmp( a, b, c )        strncasecmp( a, b, c )
#define _getcwd( a, b )             getcwd( a, b )
#define _close( a )                 close( a )
/* object-like: the shared code also declares it (extern void *_alloca(unsigned int)) */
#define _alloca                     __builtin_alloca

/* the Windows headers' macro (windef.h; IPT/IPT_Hist.c) */
#ifndef min
#define min( a, b )                  ( ( ( a ) < ( b ) ) ? ( a ) : ( b ) )
#endif /* min */

/*----------------------------------------------------------------------------
 * names the C library has with another behaviour than the Microsoft C
 * runtime's, which the shared code relies on (U_script.c)
 *--------------------------------------------------------------------------*/
/* stdlib.h: the Microsoft generator, 15-bit results (the shared code scales
 * them by 1/32767) and the same sequence for a seed */
#undef RAND_MAX
#define RAND_MAX                    0x7fff
extern int LDR_fn_iRand( void );
extern void LDR_fn_vSeedRand( unsigned int uiSeed );
#define rand                        LDR_fn_iRand
#define srand                       LDR_fn_vSeedRand

/* stdlib.h: elements that compare equal end in the order the Microsoft C
 * runtime leaves them in. The camera sorts its candidate positions by rounded
 * weights (AI/CAM_Vis.c), many of them equal, and takes the first that fits */
extern void LDR_fn_vQuickSort( void *p_vBase, size_t ulNb, size_t ulSize, int (*pfn_iCompare)( const void *, const void * ) );
#define qsort                       LDR_fn_vQuickSort

/* stdio.h: the arguments are read before the buffer is written, so the
 * buffer may also be an argument (sprintf( p, "%s%02d", p, i ): undefined in
 * C, appends with the Microsoft C runtime) */
extern int LDR_fn_iSprintf( char *szBuffer, const char *szFormat, ... );
#define sprintf                     LDR_fn_iSprintf

/*----------------------------------------------------------------------------
 * names the C library lacks (U_script.c); a path is a Windows path
 * (LDR/Specif/u_files.h)
 *--------------------------------------------------------------------------*/
extern int _access( const char *szPath, int iMode );
extern int _chdir( const char *szPath );
extern int _rmdir( const char *szPath );
extern int _unlink( const char *szPath );

/* sys/stat.h: the structure and the call share the name. The C library's
 * time members are macros (st_atime), so this one has none: no caller reads them */
struct _stat
{
    unsigned int    st_dev;
    unsigned short  st_ino;
    unsigned short  st_mode;
    short           st_nlink;
    short           st_uid;
    short           st_gid;
    unsigned int    st_rdev;
    long            st_size;
};
extern int _stat( const char *szPath, struct _stat *p_stStat );

extern char *_itoa( int iValue, char *szString, int iRadix );
/* the Microsoft C runtime's old name of it (AI/Procedur.c) */
#define itoa( a, b, c )             _itoa( a, b, c )
extern char *_strupr( char *szString );
extern int _mkdir( const char *szPath );
extern int _snprintf( char *szBuffer, size_t ulCount, const char *szFormat, ... );

/* io.h / fcntl.h: low-level files with the Microsoft flag values (U_script.c maps them) */
#define _O_RDONLY                   0x0000
#define _O_WRONLY                   0x0001
#define _O_RDWR                     0x0002
#define _O_APPEND                   0x0008
#define _O_CREAT                    0x0100
#define _O_TRUNC                    0x0200
#define _O_EXCL                     0x0400
#define _O_TEXT                     0x4000
#define _O_BINARY                   0x8000

extern int _open( const char *szPath, int iFlags, ... );
extern long _filelength( int iHandle );

/* io.h: file search and the read-only attribute */
#define _A_NORMAL                   0x00
#define _A_RDONLY                   0x01
#define _A_SUBDIR                   0x10
#define _S_IREAD                    0x0100
#define _S_IWRITE                   0x0080

struct _finddata_t
{
    unsigned        attrib;
    time_t          time_create;
    time_t          time_access;
    time_t          time_write;
    unsigned long   size;
    char            name[260];
};

extern intptr_t _findfirst( const char *szPattern, struct _finddata_t *p_stFind );
extern int _findnext( intptr_t hFind, struct _finddata_t *p_stFind );
extern int _findclose( intptr_t hFind );

/* the 32-bit layout (4-byte times and size), as the Microsoft C runtime's _finddata32_t */
struct _finddata32_t
{
    unsigned        attrib;
    int             time_create;
    int             time_access;
    int             time_write;
    unsigned int    size;
    char            name[260];
};

extern int _chmod( const char *szPath, int iMode );

#endif /*_U_SCRIPT_H_*/

/****************************************
 * U_script.c
 * The C runtime names of LDR/Specif/u_script.h the target's C library
 * lacks, with the Microsoft C runtime's behaviour.
 ****************************************/

#define _GNU_SOURCE     /* fnmatch's FNM_CASEFOLD */
#include "cpa_std.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <fnmatch.h>
#include <fcntl.h>
#include "LDR/Specif/u_script.h"
#include "LDR/Specif/u_files.h"

/* the C library's own calls (u_script.h puts the target's in their place) */
#undef rand
#undef srand
#undef qsort
#undef sprintf

#define C_lMaxPath  260

/* state of the generator of rand (the Microsoft C runtime starts at 1) */
static unsigned int gs_uiRandSeed = 1;

/* A search of _findfirst: the directory, its matching names in order, the next one */
typedef struct tdstFind_
{
    char  szDir[C_lMaxPath];
    char  **d_szName;
    long  lNbNames;
    long  lNext;
} tdstFind;

/********************************************************************************************
 * Name: LDR_fn_iRand, LDR_fn_vSeedRand
 * Goal: rand and srand of the Microsoft C runtime: a linear congruential generator, the
 *       high 15 bits of each step (0 .. 0x7fff)
 ********************************************************************************************/
int LDR_fn_iRand( void )
{
    gs_uiRandSeed = gs_uiRandSeed * 214013u + 2531011u;
    return (int)( ( gs_uiRandSeed >> 16 ) & 0x7fff );
}

void LDR_fn_vSeedRand( unsigned int uiSeed )
{
    gs_uiRandSeed = uiSeed;
}

/********************************************************************************************
 * Name: LDR_fn_vQuickSort
 * Goal: qsort with the Microsoft C runtime's order of equal elements: up to eight elements by
 *       bringing the last of the greatest to the end, more by a partition around the median of
 *       the first, middle and last one
 ********************************************************************************************/
typedef int (*tdfn_iCompare)( const void *, const void * );

static void fn_vSwapElements( char *p_cA, char *p_cB, size_t ulSize )
{
    char cTmp;

    if ( p_cA == p_cB )
        return;
    while ( ulSize-- )
    {
        cTmp = *p_cA;
        *p_cA++ = *p_cB;
        *p_cB++ = cTmp;
    }
}

static void fn_vSortRange( char *p_cLow, char *p_cHigh, size_t ulSize, tdfn_iCompare pfn_iCompare )
{
    char *p_cMiddle, *p_cUp, *p_cDown, *p_cMax;
    size_t ulNb;

    while ( p_cLow < p_cHigh )
    {
        ulNb = (size_t)( p_cHigh - p_cLow ) / ulSize + 1;
        if ( ulNb <= 8 )
        {
            for ( ; p_cHigh > p_cLow; p_cHigh -= ulSize )
            {
                p_cMax = p_cLow;
                for ( p_cUp = p_cLow + ulSize; p_cUp <= p_cHigh; p_cUp += ulSize )
                    if ( pfn_iCompare( p_cUp, p_cMax ) > 0 )
                        p_cMax = p_cUp;
                fn_vSwapElements( p_cMax, p_cHigh, ulSize );
            }
            return;
        }

        p_cMiddle = p_cLow + ( ulNb / 2 ) * ulSize;
        if ( pfn_iCompare( p_cLow, p_cMiddle ) > 0 )
            fn_vSwapElements( p_cLow, p_cMiddle, ulSize );
        if ( pfn_iCompare( p_cLow, p_cHigh ) > 0 )
            fn_vSwapElements( p_cLow, p_cHigh, ulSize );
        if ( pfn_iCompare( p_cMiddle, p_cHigh ) > 0 )
            fn_vSwapElements( p_cMiddle, p_cHigh, ulSize );

        p_cUp = p_cLow;
        p_cDown = p_cHigh;
        for ( ;; )
        {
            if ( p_cMiddle > p_cUp )
                do
                    p_cUp += ulSize;
                while ( p_cUp < p_cMiddle && pfn_iCompare( p_cUp, p_cMiddle ) <= 0 );
            if ( p_cMiddle <= p_cUp )
                do
                    p_cUp += ulSize;
                while ( p_cUp <= p_cHigh && pfn_iCompare( p_cUp, p_cMiddle ) <= 0 );
            do
                p_cDown -= ulSize;
            while ( p_cDown > p_cMiddle && pfn_iCompare( p_cDown, p_cMiddle ) > 0 );
            if ( p_cDown < p_cUp )
                break;
            fn_vSwapElements( p_cUp, p_cDown, ulSize );
            if ( p_cMiddle == p_cDown )     /* the median itself has moved */
                p_cMiddle = p_cUp;
        }

        /* the elements equal to the median beside it are in place */
        p_cDown += ulSize;
        if ( p_cMiddle < p_cDown )
            do
                p_cDown -= ulSize;
            while ( p_cDown > p_cMiddle && pfn_iCompare( p_cDown, p_cMiddle ) == 0 );
        if ( p_cMiddle >= p_cDown )
            do
                p_cDown -= ulSize;
            while ( p_cDown > p_cLow && pfn_iCompare( p_cDown, p_cMiddle ) == 0 );

        /* the shorter part apart, the longer one here: the depth stays small */
        if ( p_cDown - p_cLow < p_cHigh - p_cUp )
        {
            fn_vSortRange( p_cLow, p_cDown, ulSize, pfn_iCompare );
            p_cLow = p_cUp;
        }
        else
        {
            fn_vSortRange( p_cUp, p_cHigh, ulSize, pfn_iCompare );
            p_cHigh = p_cDown;
        }
    }
}

void LDR_fn_vQuickSort( void *p_vBase, size_t ulNb, size_t ulSize, tdfn_iCompare pfn_iCompare )
{
    if ( ulNb > 1 )
        fn_vSortRange( p_vBase, (char *)p_vBase + ( ulNb - 1 ) * ulSize, ulSize, pfn_iCompare );
}

/********************************************************************************************
 * Name: LDR_fn_iSprintf
 * Goal: sprintf with the arguments read before the buffer is written (u_script.h): the
 *       text is formatted apart, then copied; its length, or a negative value on error
 ********************************************************************************************/
int LDR_fn_iSprintf( char *szBuffer, const char *szFormat, ... )
{
    va_list stArgs;
    int iLen;
    char *szText;

    va_start( stArgs, szFormat );
    iLen = vsnprintf( NULL, 0, szFormat, stArgs );
    va_end( stArgs );
    if ( iLen < 0 )
        return iLen;
    szText = (char *)malloc( (size_t)iLen + 1 );
    if ( szText == NULL )
        return -1;
    va_start( stArgs, szFormat );
    vsnprintf( szText, (size_t)iLen + 1, szFormat, stArgs );
    va_end( stArgs );
    memcpy( szBuffer, szText, (size_t)iLen + 1 );
    free( szText );
    return iLen;
}

/********************************************************************************************
 * Name: _itoa
 * Goal: integer to text in base iRadix (2..36); a sign only in base 10, other bases
 *       write the value's bits (unsigned), as the Microsoft C runtime
 ********************************************************************************************/
char *_itoa( int iValue, char *szString, int iRadix )
{
    char a_cDigits[33];
    char *pcDigit = a_cDigits;
    char *pcOut = szString;
    unsigned int uiValue;

    if ( iRadix == 10 && iValue < 0 )
    {
        *pcOut++ = '-';
        uiValue = 0u - (unsigned int)iValue;
    }
    else
        uiValue = (unsigned int)iValue;

    do
    {
        unsigned int uiDigit = uiValue % (unsigned int)iRadix;
        *pcDigit++ = (char)(uiDigit < 10 ? '0' + uiDigit : 'a' + uiDigit - 10);
        uiValue /= (unsigned int)iRadix;
    } while ( uiValue );

    while ( pcDigit != a_cDigits )
        *pcOut++ = *--pcDigit;
    *pcOut = '\0';
    return szString;
}

/********************************************************************************************
 * Name: _strupr
 * Goal: upper case in place, returns its argument
 ********************************************************************************************/
char *_strupr( char *szString )
{
    char *pcChar;

    for ( pcChar = szString; *pcChar; pcChar++ )
        *pcChar = (char)toupper( (unsigned char)*pcChar );
    return szString;
}

/********************************************************************************************
 * Name: _mkdir
 * Goal: create a directory (the system's mode mask applies, as the Microsoft C runtime
 *       creates a writable one)
 ********************************************************************************************/
int _mkdir( const char *szPath )
{
    char szSystem[LDR_C_lMaxPath];

    return mkdir( LDR_fn_szSystemPath( szPath, szSystem ), 0777 );
}

/********************************************************************************************
 * Name: _snprintf
 * Goal: formatted print into at most ulCount characters; -1 when the text does not fit,
 *       as the Microsoft C runtime (the C library's snprintf returns the full length).
 *       Deviation: the cut text keeps its terminator.
 ********************************************************************************************/
int _snprintf( char *szBuffer, size_t ulCount, const char *szFormat, ... )
{
    va_list stArgs;
    int iLen;

    va_start( stArgs, szFormat );
    iLen = vsnprintf( szBuffer, ulCount, szFormat, stArgs );
    va_end( stArgs );
    return ( iLen < 0 || (size_t)iLen >= ulCount ) ? -1 : iLen;
}

/********************************************************************************************
 * Name: _open
 * Goal: open a file with the Microsoft flag values (_O_*); text and binary are the same
 *       here; a created file is read-only without _S_IWRITE in the optional mode, as the
 *       Microsoft C runtime. The descriptor, or -1.
 ********************************************************************************************/
int _open( const char *szPath, int iFlags, ... )
{
    char szSystem[LDR_C_lMaxPath];
    int iSysFlags;
    mode_t xMode = 0666;

    switch ( iFlags & ( _O_WRONLY | _O_RDWR ) )
    {
        case _O_WRONLY: iSysFlags = O_WRONLY; break;
        case _O_RDWR:   iSysFlags = O_RDWR; break;
        default:        iSysFlags = O_RDONLY; break;
    }
    if ( iFlags & _O_APPEND ) iSysFlags |= O_APPEND;
    if ( iFlags & _O_TRUNC )  iSysFlags |= O_TRUNC;
    if ( iFlags & _O_EXCL )   iSysFlags |= O_EXCL;
    if ( iFlags & _O_CREAT )
    {
        va_list stArgs;

        va_start( stArgs, iFlags );
        if ( ( va_arg( stArgs, int ) & _S_IWRITE ) == 0 )
            xMode = 0444;
        va_end( stArgs );
        iSysFlags |= O_CREAT;
    }
    return open( LDR_fn_szSystemPath( szPath, szSystem ), iSysFlags, xMode );
}

/********************************************************************************************
 * Name: _filelength
 * Goal: the size of an open file in bytes, -1 on error
 ********************************************************************************************/
long _filelength( int iHandle )
{
    struct stat stStat;

    if ( fstat( iHandle, &stStat ) != 0 )
        return -1L;
    return (long)stStat.st_size;
}

/********************************************************************************************
 * Name: fn_bFillFindData
 * Goal: the _finddata_t of one directory entry; 0 if it cannot be read
 ********************************************************************************************/
static int fn_bFillFindData( tdstFind *p_stFind, const char *szName, struct _finddata_t *p_stData )
{
    char szPath[C_lMaxPath * 2];
    struct stat stStat;

    snprintf( szPath, sizeof(szPath), "%s/%s", p_stFind->szDir, szName );
    if ( stat( szPath, &stStat ) != 0 )
        return 0;
    p_stData->attrib = _A_NORMAL;
    if ( S_ISDIR( stStat.st_mode ) )
        p_stData->attrib |= _A_SUBDIR;
    if ( ( stStat.st_mode & S_IWUSR ) == 0 )
        p_stData->attrib |= _A_RDONLY;
    p_stData->time_create = stStat.st_ctime;
    p_stData->time_access = stStat.st_atime;
    p_stData->time_write = stStat.st_mtime;
    p_stData->size = (unsigned long)stStat.st_size;
    strncpy( p_stData->name, szName, sizeof(p_stData->name) - 1 );
    p_stData->name[sizeof(p_stData->name) - 1] = '\0';
    return 1;
}

/********************************************************************************************
 * Name: fn_iCompareNames
 * Goal: the order NTFS lists a folder in: names compared upper case, character by character
 *       (on a case-sensitive file system, names equal but for case follow in byte order)
 ********************************************************************************************/
static int fn_iCompareNames( const void *p_vA, const void *p_vB )
{
    const unsigned char *pucA = *(const unsigned char * const *)p_vA;
    const unsigned char *pucB = *(const unsigned char * const *)p_vB;
    const unsigned char *pucCaseA = pucA;
    const unsigned char *pucCaseB = pucB;

    while ( *pucA != '\0' && toupper( *pucA ) == toupper( *pucB ) )
    {
        pucA++;
        pucB++;
    }
    if ( toupper( *pucA ) != toupper( *pucB ) )
        return toupper( *pucA ) - toupper( *pucB );
    return strcmp( (const char *)pucCaseA, (const char *)pucCaseB );
}

/********************************************************************************************
 * Name: _findnext
 * Goal: the next entry matching the search's pattern; 0, or -1 when there is none
 ********************************************************************************************/
int _findnext( intptr_t hFind, struct _finddata_t *p_stData )
{
    tdstFind *p_stFind = (tdstFind *)hFind;

    while ( p_stFind->lNext < p_stFind->lNbNames )
    {
        if ( fn_bFillFindData( p_stFind, p_stFind->d_szName[p_stFind->lNext++], p_stData ) )
            return 0;
    }
    return -1;
}

/********************************************************************************************
 * Name: _findfirst
 * Goal: start a search for the names matching the last part of szPattern (wildcards * and
 *       ?, no case, "*.*" also matches names without a dot, as the Microsoft C runtime) in
 *       its directory, in the order NTFS lists them (the engine's save slots depend on it;
 *       the order of the target's file system varies, tmpfs gives the newest first);
 *       the search handle, or -1 when nothing matches.
 *       szPattern is a Windows path (LDR/Specif/u_files.h).
 ********************************************************************************************/
intptr_t _findfirst( const char *szWindowsPattern, struct _finddata_t *p_stData )
{
    char szPattern[LDR_C_lMaxPath];
    tdstFind *p_stFind;
    const char *szName = strrchr( LDR_fn_szSystemPath( szWindowsPattern, szPattern ), '/' );
    DIR *p_stDir;
    struct dirent *p_stEntry;
    long lCapacity = 0;

    p_stFind = (tdstFind *)calloc( 1, sizeof(tdstFind) );
    if ( p_stFind == NULL )
        return -1;
    if ( szName == NULL )
    {
        strcpy( p_stFind->szDir, "." );
        szName = szPattern;
    }
    else
    {
        size_t ulLen = (size_t)( szName - szPattern );

        if ( ulLen >= sizeof(p_stFind->szDir) )
            ulLen = sizeof(p_stFind->szDir) - 1;
        memcpy( p_stFind->szDir, szPattern, ulLen );
        p_stFind->szDir[ulLen] = '\0';
        if ( ulLen == 0 )
            strcpy( p_stFind->szDir, "/" );
        szName++;
    }
    if ( strcmp( szName, "*.*" ) == 0 )
        szName = "*";

    p_stDir = opendir( p_stFind->szDir );
    while ( p_stDir != NULL && ( p_stEntry = readdir( p_stDir ) ) != NULL )
    {
        if ( fnmatch( szName, p_stEntry->d_name, FNM_CASEFOLD ) != 0 )
            continue;
        if ( p_stFind->lNbNames == lCapacity )
        {
            char **d_szGrown;

            lCapacity = lCapacity ? lCapacity * 2 : 16;
            d_szGrown = (char **)realloc( p_stFind->d_szName, (size_t)lCapacity * sizeof(char *) );
            if ( d_szGrown == NULL )
                break;
            p_stFind->d_szName = d_szGrown;
        }
        p_stFind->d_szName[p_stFind->lNbNames] = strdup( p_stEntry->d_name );
        if ( p_stFind->d_szName[p_stFind->lNbNames] != NULL )
            p_stFind->lNbNames++;
    }
    if ( p_stDir != NULL )
        closedir( p_stDir );
    if ( p_stFind->lNbNames > 1 )
        qsort( p_stFind->d_szName, (size_t)p_stFind->lNbNames, sizeof(char *), fn_iCompareNames );

    if ( _findnext( (intptr_t)p_stFind, p_stData ) != 0 )
    {
        _findclose( (intptr_t)p_stFind );
        return -1;
    }
    return (intptr_t)p_stFind;
}

/********************************************************************************************
 * Name: _findclose
 * Goal: end a search; 0
 ********************************************************************************************/
int _findclose( intptr_t hFind )
{
    tdstFind *p_stFind = (tdstFind *)hFind;
    long lName;

    for ( lName = 0; lName < p_stFind->lNbNames; lName++ )
        free( p_stFind->d_szName[lName] );
    free( p_stFind->d_szName );
    free( p_stFind );
    return 0;
}

/********************************************************************************************
 * Name: _chmod
 * Goal: the read-only attribute only, as the Microsoft C runtime: _S_IWRITE in iMode makes
 *       the file writable for its owner, without it read-only; other permission bits stay
 ********************************************************************************************/
int _chmod( const char *szPath, int iMode )
{
    char szSystem[LDR_C_lMaxPath];
    struct stat stStat;
    mode_t xMode;

    if ( stat( LDR_fn_szSystemPath( szPath, szSystem ), &stStat ) != 0 )
        return -1;
    xMode = stStat.st_mode & 07777;
    if ( iMode & _S_IWRITE )
        xMode |= S_IWUSR;
    else
        xMode &= ~(mode_t)( S_IWUSR | S_IWGRP | S_IWOTH );
    return chmod( szSystem, xMode );
}

/********************************************************************************************
 * Name: _access, _chdir, _rmdir, _unlink
 * Goal: the C library's calls on a Windows path
 ********************************************************************************************/
int _access( const char *szPath, int iMode )
{
    char szSystem[LDR_C_lMaxPath];

    return access( LDR_fn_szSystemPath( szPath, szSystem ), iMode );
}

int _chdir( const char *szPath )
{
    char szSystem[LDR_C_lMaxPath];

    return chdir( LDR_fn_szSystemPath( szPath, szSystem ) );
}

int _rmdir( const char *szPath )
{
    char szSystem[LDR_C_lMaxPath];

    return rmdir( LDR_fn_szSystemPath( szPath, szSystem ) );
}

int _unlink( const char *szPath )
{
    char szSystem[LDR_C_lMaxPath];

    return unlink( LDR_fn_szSystemPath( szPath, szSystem ) );
}

/********************************************************************************************
 * Name: _stat
 * Goal: the state of a file on a Windows path, in the Microsoft structure; 0, or -1
 ********************************************************************************************/
int _stat( const char *szPath, struct _stat *p_stStat )
{
    char szSystem[LDR_C_lMaxPath];
    struct stat stStat;

    if ( stat( LDR_fn_szSystemPath( szPath, szSystem ), &stStat ) != 0 )
        return -1;
    p_stStat->st_dev = (unsigned int)stStat.st_dev;
    p_stStat->st_ino = (unsigned short)stStat.st_ino;
    p_stStat->st_mode = (unsigned short)stStat.st_mode;
    p_stStat->st_nlink = (short)stStat.st_nlink;
    p_stStat->st_uid = (short)stStat.st_uid;
    p_stStat->st_gid = (short)stStat.st_gid;
    p_stStat->st_rdev = (unsigned int)stStat.st_rdev;
    p_stStat->st_size = (long)stStat.st_size;
    return 0;
}

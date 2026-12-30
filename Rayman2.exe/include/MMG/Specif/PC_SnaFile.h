#ifndef __MMG_SPECIF_PC_SNAFILE_H__
#define __MMG_SPECIF_PC_SNAFILE_H__

#include "SND/snddef.h"
/* Level data files on the C runtime's streams (MMG/SNA_file.c). The seek origins keep
   End = Current + 1: SNA.c relies on it. */
typedef void *SNA_PC_tdhFile;

#define SNA_PC_C_hInvalidFile           ((SNA_PC_tdhFile)(long)-1)
#define SNA_PC_C_ulAccessRead           0x80000000UL
#define SNA_PC_C_ulAccessWrite          0x40000000UL
#define SNA_PC_C_ulAttributeReadOnly    0x01UL
#define SNA_PC_C_ulSeekBegin            0UL
#define SNA_PC_C_ulSeekCurrent          1UL
#define SNA_PC_C_ulSeekEnd              2UL

SNA_PC_tdhFile __cdecl SNA_fn_hOpenFile(const char *szPath, unsigned long ulAccess);
int __cdecl SNA_fn_bReadFile(SNA_PC_tdhFile hFile, void *p_vBuffer, unsigned long ulBytes,
                                 unsigned long *p_ulRead);
unsigned long __cdecl SNA_fn_ulSeekFile(SNA_PC_tdhFile hFile, long lDistance,
                                            unsigned long ulOrigin);
int __cdecl SNA_fn_bCloseFile(SNA_PC_tdhFile hFile);
unsigned long __cdecl SNA_fn_ulGetFileAttributes(const char *szPath);
int __cdecl SNA_fn_bSetFileAttributes(const char *szPath, unsigned long ulAttributes);
#endif

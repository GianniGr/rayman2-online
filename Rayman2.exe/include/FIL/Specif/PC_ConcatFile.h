#ifndef FIL_SPECIF_PC_CONCATFILE_H
#define FIL_SPECIF_PC_CONCATFILE_H

#include <stdio.h>

/* 0x00492fc0 */
long __cdecl fn_lCheckForFileinAVI(FILE *pFile,
                              const char *szSectionName,
                              const char *szExtension);

/* 0x00493820 */
struct FIL_tdstFileInConcatFile_;
unsigned long __cdecl FIL_fn_ulReadFromFileToCacheinConcatFile(struct FIL_tdstFileInConcatFile_ *hHandleToFile);

#endif

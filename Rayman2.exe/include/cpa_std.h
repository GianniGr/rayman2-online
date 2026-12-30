#ifndef __CPA_STD_H__
#define __CPA_STD_H__

/* The types and calls the engine expects of its system: the Windows headers on WIN32, the same
   names from LDR/Specif and TMR/Specif elsewhere. No other header of the engine includes
   windows.h. */
#if defined(WIN32)
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <sys/utime.h>
/* the file calls take the engine's paths as they are (LDR/Specif/u_files.h) */
/* path size of the shared structures */
#define CPA_MAX_PATH                               _MAX_PATH
#define LDR_C_lMaxPath                             1
#define LDR_fn_szSystemPath( szPath, szSystem )    ( (void)(szSystem), (szPath) )
#else /* WIN32 */
#include "TMR/Specif/u_define.h"
#include "LDR/Specif/u_types.h"
#include "LDR/Specif/u_script.h"
/* milliseconds since the start (GAM/Specif/LNX_System.c) */
unsigned long GetTickCount(void);
#endif /* WIN32 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#if !defined(WIN32)
#include "LDR/Specif/u_files.h"
#endif /* !WIN32 */

#endif /* __CPA_STD_H__ */

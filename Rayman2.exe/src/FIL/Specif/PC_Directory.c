#include "ERM/CpaError.h"
#include "GLI/Memory.h"

#include "cpa_std.h"
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "FIL/FIL_Pub.h"

#include "FIL/Specif/PC_Directory.h"

/* 0x00493cc0 */
unsigned char __cdecl FIL_PC_fn_bDestroyFileOrDirectory(char *szPath)
{
    intptr_t           _FindHandle;
    struct _finddata_t finddata;
    char               szSubPath[260];

    _FindHandle = _findfirst(szPath, &finddata);
    if (_FindHandle != -1)
    {

        if (finddata.attrib & _A_SUBDIR)
        {
            if (strcmp(finddata.name, ".") && strcmp(finddata.name, ".."))
            {

                strcpy(szSubPath, szPath);
                if (strrchr(szSubPath, '*'))
                    *strrchr(szSubPath, '/') = '\0';
                strcat(szSubPath, "/*");
                FIL_PC_fn_bDestroyFileOrDirectory(szSubPath);
                _rmdir(szPath);
            }
        }
        else
            _unlink(szPath);

        while (_findnext(_FindHandle, &finddata) != -1)
        {
            if (finddata.attrib & _A_SUBDIR)
            {
                if (strcmp(finddata.name, ".") && strcmp(finddata.name, ".."))
                {
                    strcpy(szSubPath, szPath);
                    if (strrchr(szSubPath, '*'))
                        *strrchr(szSubPath, '/') = '\0';
                    strcat(szSubPath, "/");
                    strcat(szSubPath, finddata.name);
                    FIL_PC_fn_bDestroyFileOrDirectory(szSubPath);
                }
            }
            else
            {
                strcpy(szSubPath, szPath);
                if (strrchr(szSubPath, '*'))
                    *strrchr(szSubPath, '/') = '\0';
                strcat(szSubPath, "/");
                strcat(szSubPath, finddata.name);
                _unlink(szSubPath);
            }
        }
        _findclose(_FindHandle);
    }
    return 1;
}

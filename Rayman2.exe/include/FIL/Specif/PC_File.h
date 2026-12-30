#ifndef FIL_SPECIF_PC_FILE_H
#define FIL_SPECIF_PC_FILE_H

#define FIL_PATH_BUFFER_SIZE  0x104

#define FIL_PATH_BUFFER_COUNT 11

extern char FIL_g_aaszPathRegistry[FIL_PATH_BUFFER_COUNT][FIL_PATH_BUFFER_SIZE];

#define FIL_PATH_BUFFER(i) (FIL_g_aaszPathRegistry[i])

char *__cdecl FIL_PC_fn_szGetDirectoryOfSaveGame(void);  /* 0x4face8 */
char *__cdecl FIL_PC_fn_szGetDirectoryOfOptions(void);   /* 0x4fb404 */
char *__cdecl FIL_PC_fn_szGetTempPath(void);             /* 0x4fb508 */

void  __cdecl fn_vSetOptionsDataPath(char *szDirectory);                                                  /* 0x4fb404 */

 char *__cdecl fn_szGetVignettesDataPath(void); /* 0x4fb300 */

void  __cdecl fn_vSetVignettesDataPath(char *szDirectory);

void  __cdecl fn_vSetGraphicsClassesDataPath(char *szDirectory);                                                            /* 0x4fb0f8 */

void  __cdecl fn_vSetSoundDataPath(char *szDirectory);                                                    /* 0x4faff4 */

    char *__cdecl fn_szGetLevelsDataPath(void);    /* 0x4faef0 */

void  __cdecl fn_vSetLevelsDataPath(char *szDirectory);

void  __cdecl fn_vSetWorldDataPath(char *szDirectory);                                                    /* 0x4fadec */

void  __cdecl fn_vSetSaveGameDataPath(char *szDirectory);                                                 /* 0x4face8 */

char *__cdecl fn_szGetGameDataPath(void);            /* 0x004926c0 */

void  __cdecl fn_vSetGameDataPath(char *szDirectory);    /* 0x00492690 */

char *__cdecl fn_szGetEngineDLLPath(void);           /* 0x00492680 */

void  __cdecl fn_vSetEngineDLLPath(char *szDirectory);   /* 0x00492650 */

/* 0x00492860 */
void fn_vComputeTempDataPath(void);

/* 0x004A68EC */
extern unsigned char g_ucFILModuleId;

#endif

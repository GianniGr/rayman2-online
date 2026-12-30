#if !defined(__GamOpt_h__)
#define __GamOpt_h__

#include <stdlib.h>

#define C_ucNbSaveGameSlots 3
#define C_ucSaveGameSlotNameLength 8

typedef struct tdstGameOptions_
{

char szDefaultFileName[CPA_MAX_PATH];
char szCurrentFileName[CPA_MAX_PATH];

 char a_szSlotNames[C_ucNbSaveGameSlots][C_ucSaveGameSlotNameLength + 1];
 unsigned long ulCurrentSlot;

 unsigned long ulDetails;
 unsigned long ulScreenSize;

 unsigned long ulFxVolume;
 unsigned long ulMusicVolume;
 unsigned long ulVoiceVolume;
} tdstGameOptions;

extern tdstGameOptions g_stGameOptions;

/* 0x00408290 */
extern long fn_lGetNbAvailableSlots();

extern void fn_vSetDefaultGameOptionsFileName(char *_szFileName);
extern void fn_vSetCurrentGameOptionsFileName(char *_szFileName);

/* 0x00407B80 */
extern unsigned char fn_bSaveCurrentGameOptions(void);

/* 0x00407DD0 */
extern unsigned char fn_bLoadCurrentGameOptions(void);
extern unsigned char fn_bLoadDefaultGameOptions(void);
extern unsigned char fn_bLoadGameOptions(char *_szFileName);

extern void fn_vValidateAllOption(void);
extern void fn_vChangeDetailsValue(unsigned long _ulValue);
extern void fn_vChangeMusicVolumeValue(unsigned long _ulValue);
extern void fn_vChangeFxVolumeValue(unsigned long _ulValue);

/* 0x00408580 */
unsigned long __cdecl fn_ulGetTrameNumber(void);

#endif

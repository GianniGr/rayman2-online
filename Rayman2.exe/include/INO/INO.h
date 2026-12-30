#pragma once

#include "cpa_std.h"

#include "INO/inomain.h"

#define INO_C_wMaxKeyDown        8
#define INO_C_wStringMaxLength  32

typedef struct INO_tdstKeyboardCaps_ {
    unsigned char  m_ucNbButtons;
    unsigned long  m_ulCapsFlags;
    unsigned short wIsAzerty;
} INO_tdstKeyboardCaps;

typedef struct INO_tdstKeyboardState_ {
    unsigned char  m_ucStatus;
    unsigned char  a_ucTabKey[2][256];
    short          wCurrentTab;
    unsigned short wLastKey;
    unsigned short wLastASCII;
    unsigned short wStateHasChanged;
    char           szCurrentString[INO_C_wStringMaxLength];
    short          wCurrentStringLength;
} INO_tdstKeyboardState;

#define INO_PC_M_pKeyboardCaps(hDev)   ((INO_tdstKeyboardCaps *)(hDev)->m_p_stCaps)

typedef struct INO_tdstKeyboardRecord_ {
    unsigned short wNbKeyDown;
    unsigned short a_wKeyDown[INO_C_wMaxKeyDown];
    unsigned int   ulDate;
} INO_tdstKeyboardRecord;

/* 0x495890 */
struct stDevice;

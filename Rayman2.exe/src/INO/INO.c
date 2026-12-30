#include <stdint.h>
#include "INO/INO.h"
#include "GEO.h"
#include "GLI.h"
#include "INO/Specif/PC_INO.h"
#include "INO/Keyboard.h"
#include "GLI/Memory.h"
#include "INO/sdl_ino.h"
/* the device layer; the devices are read in INO/sdl_ino.c */

INO_tdhDevice INO_PC_g_a_hDevices[INO_C_wNbMaxDevice];   /* 0x00509DE0 */

#include <stdlib.h>
#include <string.h>
#include <time.h>

short __cdecl INO_PC_wRefreshDeviceCaps(INO_tdstDevice *pDevice);   /* 0x004957C0 */
short __cdecl INO_PC_ReadMouse(INO_tdstDevice *pDevice);
short __cdecl INO_PC_ReadKeyboard(INO_tdstDevice *pDevice);
short __cdecl INO_PC_ReadJoystick(INO_tdstDevice *pDevice);
short __cdecl INO_PC_wReadMouseDemo(INO_tdstDevice *pDevice);
short __cdecl INO_PC_wReadJoystickDemo(INO_tdstDevice *pDevice);

#define INO_PC_C_wMaxActiveKey    0x80

unsigned short INO_g_a_wActiveKey[INO_PC_C_wMaxActiveKey];   /* 0x00506C80 */

#include "INO/Joystick.h"

float __cdecl INO_PC_xGetMouseAxis(INO_tdstDevice *pDevice);
#define INO_PC_MOUSE_STATE_BYTES  sizeof(INO_PC_tdstMouseState)

#include "GLI/GLD.h"
#include "GLD/GLD_Pub.h"

/* 0x00494F90 */
short __cdecl INO_PC_wReleaseDeviceSlot(INO_tdstDevice *pDevice);

int __cdecl INO_PC_lGetStoredValue(void);

#include "IPT/IPT.h"
#include "IPT/Specif/PC_Anal.h"

short INO_PC_g_bInited;
unsigned short INO_PC_g_uwActiveKeyCount;

short INO_PC_g_wDeviceCount = 0;
int INO_PC_g_lStoredValue = 0;
int INO_PC_g_bInputProduced = 0;
int IPT_PC_g_bMouseEnabled = 0;

/* 0x00494CB0 */
int __cdecl INO_PC_lGetInputProduced(void)
{
    return INO_PC_g_bInputProduced;
}

/* 0x00494CC0 */
void __cdecl INO_PC_vSetStoredValue(int lValue)
{
    INO_PC_g_lStoredValue = lValue;
}

/* 0x00494CD0 */
int __cdecl INO_PC_lGetStoredValue(void)
{
    return INO_PC_g_lStoredValue;
}

/* 0x00494CE0 */
short __cdecl INO_PC_bIsInited(void)
{
    return (short)(INO_PC_g_bInited != 0);
}

/* 0x00494CF0 */
short __cdecl INO_fn_wInit(HINSTANCE hInstance, HWND hWindow)
{
    int i;

    if (INO_PC_g_bInited == 0) {
        for (i = 0; i < INO_C_wNbMaxDevice; i++) {
            INO_PC_g_a_hDevices[i] = (INO_tdhDevice)0;
        }
        if (INO_fn_bInitSDLInput(hInstance, hWindow) == 0) {
            return 0;
        }
        INO_PC_g_bInited = 1;
        srand((unsigned int)time(NULL));
        INO_PC_g_bInputProduced = 0;
    }
    return 1;
}

/* 0x00494D50 */
void __cdecl INO_fn_vRelease(void)
{
    int i;

    if (INO_PC_g_bInited != 0) {
        for (i = 0; i < INO_C_wNbMaxDevice; i++) {
            if (INO_PC_g_a_hDevices[i] != (INO_tdhDevice)0) {
                INO_fn_wReleaseDevice(INO_PC_g_a_hDevices[i]);
            }
        }
        INO_fn_vReleaseSDLInput();
    }
    INO_PC_g_bInited = 0;
}

/* 0x00494D90 */
INO_tdhDevice __cdecl INO_fn_hCreateDevice(unsigned short uwType, short wHistoricSize)
{
    INO_tdstDevice *pDevice;
    unsigned int    uCapsSize, uStateSize;
    int             iHistStride;
    long            lSlot;

    if (INO_PC_bIsInited() && INO_PC_g_wDeviceCount != INO_C_wNbMaxDevice)
    {
        pDevice = (INO_tdstDevice *)TMP_fnp_vMalloc(sizeof(INO_tdstDevice));
        if (pDevice != (INO_tdstDevice *)0)
        {
            pDevice->m_uwType = uwType;
            switch (uwType) {
            case INO_C_uwMouse:
                uCapsSize = sizeof(INO_PC_tdstAxisDeviceCaps); uStateSize = sizeof(INO_PC_tdstMouseState); iHistStride = sizeof(INO_PC_tdstMouseRecord);
                break;
            case INO_C_uwKeyboard:
                uCapsSize = sizeof(INO_tdstKeyboardCaps); uStateSize = sizeof(INO_tdstKeyboardState); iHistStride = sizeof(INO_tdstKeyboardRecord);
                break;
            case INO_C_uwJoystick:
                uCapsSize = sizeof(INO_PC_tdstAxisDeviceCaps); uStateSize = sizeof(INO_PC_tdstJoyState); iHistStride = sizeof(INO_PC_tdstJoyRecord);
                break;
            default:
                return (INO_tdhDevice)0;
            }

            pDevice->m_p_stCaps = (INO_tdstDevCaps *)TMP_fnp_vMalloc(uCapsSize);
            if (pDevice->m_p_stCaps == (INO_tdstDevCaps *)0) {
                TMP_fn_vFree((void **)&pDevice);
                return (INO_tdhDevice)0;
            }
            memset(pDevice->m_p_stCaps, 0, uCapsSize);

            pDevice->m_p_stState = (INO_tdstDevState *)TMP_fnp_vMalloc(uStateSize);
            if (pDevice->m_p_stState == (INO_tdstDevState *)0) {
                TMP_fn_vFree((void **)&pDevice->m_p_stCaps);
                TMP_fn_vFree((void **)&pDevice);
                return (INO_tdhDevice)0;
            }
            memset(pDevice->m_p_stState, 0, uStateSize);

            pDevice->m_pvHistoric = TMP_fnp_vMalloc(iHistStride * wHistoricSize);
            if (pDevice->m_pvHistoric == (void *)0) {
                TMP_fn_vFree((void **)&pDevice->m_p_stState);
                TMP_fn_vFree((void **)&pDevice->m_p_stCaps);
                TMP_fn_vFree((void **)&pDevice);
                return (INO_tdhDevice)0;
            }
            pDevice->m_wHistoricSize = wHistoricSize;
            pDevice->m_wHistoricHead = 0;
            pDevice->m_wRecordNumber = 0;
            memset(pDevice->m_pvHistoric, 0, iHistStride * wHistoricSize);
            pDevice->m_ulLastTimeCount = 0;

            lSlot = INO_PC_wAssignDeviceSlot(pDevice);
            if (lSlot != -1) {
                INO_PC_g_a_hDevices[lSlot] = pDevice;
                INO_PC_g_wDeviceCount++;
                if (uwType & (INO_C_uwMouse | INO_C_uwKeyboard))
                    INO_fn_wActivateDevice(pDevice);
                return pDevice;
            }
            TMP_fn_vFree((void **)&pDevice->m_p_stState);
            TMP_fn_vFree((void **)&pDevice->m_p_stCaps);
            TMP_fn_vFree((void **)&pDevice);
        }
    }
    return (INO_tdhDevice)0;
}

short __cdecl INO_fn_wReleaseDevice(INO_tdhDevice hDevice)
{
    int i;
    INO_tdhDevice *pSlot;

    if (!INO_PC_bIsInited()) {
        return 0;
    }

    for (i = 0, pSlot = INO_PC_g_a_hDevices;
         (intptr_t)pSlot < (intptr_t)(INO_PC_g_a_hDevices + INO_C_wNbMaxDevice);
         i++, pSlot++) {
        if (*pSlot == hDevice) {
            INO_PC_g_a_hDevices[i] = (INO_tdhDevice)0;
            break;
        }
    }

    if (i == INO_C_wNbMaxDevice) {
        return 0;
    }
    INO_PC_wReleaseDeviceSlot(hDevice);
    INO_PC_g_a_hDevices[i] = (INO_tdhDevice)0;
    TMP_fn_vFree((void **)&hDevice->m_p_stState);
    TMP_fn_vFree((void **)&hDevice->m_p_stCaps);
    TMP_fn_vFree((void **)&hDevice->m_pvHistoric);
    TMP_fn_vFree((void **)&hDevice);
    INO_PC_g_wDeviceCount--;
    return 1;
}

/* 0x00495030 */
short __cdecl INO_fn_wIsHandleValid(INO_tdhDevice hDev)
{
    int i;

    if (INO_PC_bIsInited() && hDev != (INO_tdhDevice)0) {
        for (i = 0; i < INO_C_wNbMaxDevice; i++) {
            if (INO_PC_g_a_hDevices[i] == hDev) {
                return 1;
            }
        }
    }
    return 0;
}

/* 0x00495070 */
short INO_fn_wInvalidateHandle(INO_tdhDevice *hDev)
{
    INO_PC_bIsInited();
    return 0;
}

/* 0x00495080 */
short __cdecl INO_fn_wReadAllDevices(unsigned short uwType, short wMode)
{
    short          sResult;
    int            i;
    INO_tdstDevice *pDevice;

    sResult = 1;
    if (!INO_PC_bIsInited()) {
        return 0;
    }

    for (i = 0; i < INO_C_wNbMaxDevice; i++) {
        pDevice = INO_PC_g_a_hDevices[i];
        if (pDevice != (INO_tdstDevice *)0 &&
            ((unsigned char)pDevice->m_uwType & (unsigned char)uwType) != 0 &&
            (pDevice->m_p_stState->m_ucStatus & INO_C_ucActivated) != 0) {
            switch (wMode) {
            case 1:
                INO_PC_wRefreshDeviceCaps(pDevice);
                break;
            }
            pDevice = INO_PC_g_a_hDevices[i];
            if ((pDevice->m_p_stState->m_ucStatus & INO_C_ucConnected) != 0) {
                sResult = (short)(sResult & pDevice->m_pfnRead(pDevice));
            }
        }
    }
    return sResult;
}

/* 0x004950F0 */
short __cdecl INO_fn_wActivateDevice(INO_tdhDevice hDev)
{
    if (INO_PC_bIsInited() && INO_fn_wIsHandleValid(hDev)) {
        hDev->m_p_stState->m_ucStatus |= INO_C_ucActivated;
        return 1;
    }
    return 0;
}

/* 0x00495130 */
short __cdecl INO_fn_wDeactivateDevice(INO_tdhDevice hDev)
{
    if (INO_PC_bIsInited() && INO_fn_wIsHandleValid(hDev)) {
        hDev->m_p_stState->m_ucStatus &= (unsigned char)~INO_C_ucActivated;
        return 1;
    }
    return 0;
}

/* 0x00495870 */
INO_tdhDevice __cdecl INO_PC_hCreateMouseDevice(unsigned short uwHistoricSize)
{
    if (IPT_PC_g_bMouseEnabled != 0)
        return INO_fn_hCreateDevice(INO_C_uwMouse, (short)uwHistoricSize);
    return (INO_tdhDevice)0;
}

/* 0x00495890 */
short __cdecl INO_PC_wInitMouseState(INO_tdstDevice *pDevice, short hDev)
{
    INO_PC_tdstMouseState *pstMouse;
    GLD_tdstDeviceAttributes stDevAttrib;

    pstMouse = (INO_PC_tdstMouseState *)pDevice->m_p_stState;
    if (GLD_bIsDeviceHandleValid(hDev) != 0) {
        if (GLD_bGetDeviceAttributes(hDev, &stDevAttrib) != 0) {
            pDevice->m_p_stState->m_ucStatus |= INO_C_ucGLDLink;
            pstMouse->hGLDDevice = hDev;
            pstMouse->fScale = 1.0f;
            pstMouse->fPosX = 0.5f;
            pstMouse->fPosY = 0.5f;
            pstMouse->fAxis = 1.0f;
            return 1;
        }
    }
    return 0;
}

void __cdecl INO_PC_fn_vAccumulateMouseAxes(INO_tdstDevice *pDevice);
void __cdecl INO_PC_fn_vPushSampleRecord(INO_tdstDevice *pDevice);

/* 0x00495A80 */
short __cdecl INO_PC_ReadMouse(INO_tdstDevice *pDevice)
{
    short sRead;

    if (INO_PC_lGetStoredValue() != 0 && INO_PC_lGetStoredValue() != 1) {
        INO_fn_wReadMouseSDL(pDevice);
        if (((INO_PC_tdstMouseState *)pDevice->m_p_stState)->ulButtons != 0UL) {
            INO_PC_vSetStoredValue(1);
        }
    }

    if ((INO_PC_lGetStoredValue() & 0x3) == 0x3) {
        sRead = INO_PC_wReadMouseDemo(pDevice);
    } else {
        sRead = INO_fn_wReadMouseSDL(pDevice);
    }
    if (sRead != 0) {
        INO_PC_fn_vAccumulateMouseAxes(pDevice);
        INO_PC_fn_vPushSampleRecord(pDevice);
    }
    return sRead;
}

#define INO_PC_M_xRangedRandom(lMin, lMax)                                                  \
    ((lMin) + ((float)rand() / (float)RAND_MAX) * ((float)((lMax) - (lMin))))

#define INO_PC_M_vDemoInput(lInput, lMin, lMax)                                             \
    ucDraw = (unsigned char)INO_PC_M_xRangedRandom(0, 130);                                 \
    if (ucDraw > 125)                                                                       \
        (lInput) = (long)INO_PC_M_xRangedRandom(lMin, lMax);                                \
    else if (ucDraw > 122)                                                                  \
        (lInput) = 0;

short __cdecl INO_PC_wReadMouseDemo(INO_tdstDevice *pDevice)
{
    INO_PC_tdstMouseState *pstMouse;
    unsigned char          ucDraw;

    pstMouse = (INO_PC_tdstMouseState *)pDevice->m_p_stState;
    (void)INO_PC_lGetInputProduced();
    pstMouse->m_ucStatus = (unsigned char)((pstMouse->m_ucStatus & (unsigned char)~INO_C_ucAccessError) | INO_C_ucAcquired);

    INO_PC_M_vDemoInput(pstMouse->lRawX, -63, 63)
    INO_PC_M_vDemoInput(pstMouse->lRawY, -63, 63)
    INO_PC_M_vDemoInput(pstMouse->lRawZ, -63, 63)
    INO_PC_M_vDemoInput(pstMouse->ulButtons, 0, 255)

    return 1;
}

/* 0x00495F70 */
void __cdecl INO_PC_fn_vAccumulateMouseAxes(INO_tdstDevice *pDevice)
{
    INO_PC_tdstMouseState *pstMouse;
    GLD_tdstDeviceAttributes stDevAttrib;
    float          fValue;

    pstMouse = (INO_PC_tdstMouseState *)pDevice->m_p_stState;
    if ((pstMouse->m_ucStatus & INO_C_ucGLDLink) != 0) {
        if (GLD_bGetDeviceAttributes(pstMouse->hGLDDevice, &stDevAttrib) != 0) {
            fValue = ((float)pstMouse->lRawX * pstMouse->fScale)
                     / (float)(stDevAttrib.dwWidth - 1) + pstMouse->fPosX;
            pstMouse->fPosX = fValue;
            if (fValue < 0.0f) {
                pstMouse->fPosX = 0.0f;
            }
            if (pstMouse->fPosX > 1.0f) {
                pstMouse->fPosX = 1.0f;
            }
            fValue = ((float)pstMouse->lRawY * pstMouse->fScale)
                     / (float)(stDevAttrib.dwHeight - 1) + pstMouse->fPosY;
            pstMouse->fPosY = fValue;
            if (fValue < 0.0f) {
                pstMouse->fPosY = 0.0f;
            }
            if (pstMouse->fPosY > 1.0f) {
                pstMouse->fPosY = 1.0f;
            }
        }
    }
}

/* 0x00496030 */
void __cdecl INO_PC_fn_vPushSampleRecord(INO_tdstDevice *pDevice)
{
    short                   wState;
    INO_PC_tdstMouseRecord *p_stDest;
    INO_PC_tdstMouseState  *pstMouse;

    wState = pDevice->m_wRecordNumber;
    pstMouse = (INO_PC_tdstMouseState *)pDevice->m_p_stState;
    p_stDest = (INO_PC_tdstMouseRecord *)pDevice->m_pvHistoric;
    if (wState == 0)
    {
        p_stDest[0].ulTimeCount = pDevice->m_ulLastTimeCount;
        p_stDest[0].ulButtons = pstMouse->ulButtons;
        pDevice->m_wRecordNumber = 1;
        return;
    }
    pDevice->m_wHistoricHead = (short)(pDevice->m_wHistoricHead + 1);
    if (pDevice->m_wHistoricHead == pDevice->m_wHistoricSize)
        pDevice->m_wHistoricHead = 0;
    if (wState != pDevice->m_wHistoricSize)
        pDevice->m_wRecordNumber = (short)(wState + 1);
    p_stDest[pDevice->m_wHistoricHead].ulTimeCount = pDevice->m_ulLastTimeCount;
    p_stDest[pDevice->m_wHistoricHead].ulButtons = pstMouse->ulButtons;
}

/* 0x004960A0 */
float __cdecl INO_PC_xGetMouseAxis(INO_tdstDevice *pDevice)
{
    return ((INO_PC_tdstMouseState *)pDevice->m_p_stState)->fAxis;
}

unsigned short __cdecl INO_PC_uwGetHistoricRecordSecondWord(INO_tdstDevice *pDevice, short wHistoryNum)
{
    return ((INO_PC_tdstJoyRecord *)pDevice->m_pvHistoric)
        [((pDevice->m_wHistoricHead - wHistoryNum) + pDevice->m_wHistoricSize) % pDevice->m_wHistoricSize].uwDirection;
}

unsigned long __cdecl INO_PC_ulGetHistoricRecordFirstDword(INO_tdstDevice *pDevice, short wHistoryNum)
{
    return ((INO_PC_tdstJoyRecord *)pDevice->m_pvHistoric)
        [((pDevice->m_wHistoricHead - wHistoryNum) + pDevice->m_wHistoricSize) % pDevice->m_wHistoricSize].ulButtons;
}

/* 0x00496270 */
short __cdecl INO_fn_wAddActiveKey(short wKey)
{
    int uCount;
    short i;

    if (INO_PC_g_uwActiveKeyCount <= (INO_PC_C_wMaxActiveKey - 1)) {
        uCount = (int)INO_PC_g_uwActiveKeyCount;
        for (i = 0; i < uCount; i++) {
            if ((unsigned int)INO_g_a_wActiveKey[i] == (unsigned int)(int)wKey) {
                return 0;
            }
        }
        INO_PC_g_uwActiveKeyCount = (unsigned short)(INO_PC_g_uwActiveKeyCount + 1);
        INO_g_a_wActiveKey[uCount] = (unsigned short)wKey;
    }
    return 0;
}

short __cdecl INO_PC_fn_wReadKeyboardFrame(INO_tdstDevice *pDevice);
short __cdecl INO_PC_wFlipBufferIndex(INO_tdstDevice *pDevice);

/* 0x00496510 */
short __cdecl INO_PC_ReadKeyboard(INO_tdstDevice *pDevice)
{
    short sRead;

    if ((INO_PC_lGetStoredValue() & 0x9) == 0x9) {
        sRead = INO_PC_wFlipBufferIndex(pDevice);
    } else {
        sRead = INO_fn_wReadKeyboard(pDevice);
    }
    if (sRead != 0) {
        INO_PC_fn_wReadKeyboardFrame(pDevice);
    }
    return sRead;
}

/* 0x00496550 */
short __cdecl INO_PC_wFlipBufferIndex(INO_tdstDevice *pDevice)
{
    INO_tdstKeyboardState *pstKbd;

    pstKbd = INO_PC_M_pKeyboardState(pDevice);
    pDevice->m_p_stState->m_ucStatus |= INO_C_ucAcquired;
    pDevice->m_p_stState->m_ucStatus &= ~INO_C_ucAccessError;
    pDevice->m_ulLastTimeCount++;
    pstKbd->wCurrentTab = 1 - pstKbd->wCurrentTab;
    return 1;
}

/* 0x00496710 */
short __cdecl INO_PC_fn_wReadKeyboardFrame(INO_tdstDevice *pDevice)
{
    INO_tdstKeyboardState  *pState;
    INO_tdstKeyboardRecord *pRec;
    unsigned char          *pbCur;
    unsigned char          *pbOther;
    unsigned short          auPressed[INO_C_wMaxKeyDown];
    unsigned short          uwKey;
    unsigned short          uwIndex;
    short                   sChanged;
    short                   sPressed;
    short                   sCount;
    short                   sRecord;

    pState = INO_PC_M_pKeyboardState(pDevice);
    pRec = (INO_tdstKeyboardRecord *)pDevice->m_pvHistoric;
    pbCur = pState->a_ucTabKey[pState->wCurrentTab];
    pbOther = pState->a_ucTabKey[1 - pState->wCurrentTab];

    sChanged = 0;
    sPressed = 0;
    sCount = 0;
    for (uwIndex = 0; uwIndex < INO_PC_g_uwActiveKeyCount; uwIndex++) {
        uwKey = INO_g_a_wActiveKey[uwIndex];
        if (pbCur[uwKey] != pbOther[uwKey]) {
            sChanged = 1;
            if (pbCur[uwKey] != 0) {
                sPressed = 1;
                pState->wLastKey = uwKey;
            }
        }
        if (sCount < INO_C_wMaxKeyDown && pbCur[uwKey] != 0) {
            auPressed[sCount++] = uwKey;
        }
    }

    if (sPressed) {
        pState->wLastASCII = INO_PC_wTranslateScanCodeToAscii(pState->wLastKey, pDevice);
        if (pState->wLastASCII != 0) {
            if (pState->wCurrentStringLength == INO_C_wStringMaxLength) {
                for (uwIndex = 0; uwIndex < INO_C_wStringMaxLength - 1; uwIndex++) {
                    pState->szCurrentString[uwIndex] = pState->szCurrentString[uwIndex + 1];
                }
                pState->szCurrentString[INO_C_wStringMaxLength - 1] = (char)pState->wLastASCII;
            } else {
                pState->szCurrentString[pState->wCurrentStringLength] = (char)pState->wLastASCII;
                pState->wCurrentStringLength++;
            }
        }
    } else {
        pState->wLastASCII = 0;
    }

    sRecord = pDevice->m_wRecordNumber;
    if (sRecord == 0) {
        pRec[0].ulDate = pDevice->m_ulLastTimeCount;
        pRec[0].wNbKeyDown = 0;
        pDevice->m_wRecordNumber = 1;
        sChanged = 0;
    } else if (sChanged) {
        pDevice->m_wHistoricHead++;
        if (pDevice->m_wHistoricHead == pDevice->m_wHistoricSize) {
            pDevice->m_wHistoricHead = 0;
        }
        if (sRecord != pDevice->m_wHistoricSize) {
            pDevice->m_wRecordNumber = sRecord + 1;
        }
        pRec[pDevice->m_wHistoricHead].ulDate = pDevice->m_ulLastTimeCount;
        pRec[pDevice->m_wHistoricHead].wNbKeyDown = 0;
        for (uwIndex = 0; uwIndex < sCount; uwIndex++) {
            pRec[pDevice->m_wHistoricHead].a_wKeyDown[uwIndex] = auPressed[uwIndex];
        }
        pRec[pDevice->m_wHistoricHead].wNbKeyDown = sCount;
    }
    pState->wStateHasChanged = sChanged;
    return 1;
}

void __cdecl INO_PC_fn_vUpdateAxisFlags(INO_tdstDevice *pDevice);
void __cdecl INO_PC_fn_vPushTripleRecord(INO_tdstDevice *pDevice);

/* 0x00496AB0 */
short __cdecl INO_PC_ReadJoystick(INO_tdstDevice *pDevice)
{
    short sRead;

    if ((INO_PC_lGetStoredValue() & 0x5) == 0x5) {
        sRead = INO_PC_wReadJoystickDemo(pDevice);
    } else {
        sRead = INO_fn_wReadJoystickSDL(pDevice);
    }
    if (sRead != 0) {
        INO_PC_fn_vUpdateAxisFlags(pDevice);
        INO_PC_fn_vPushTripleRecord(pDevice);
    }
    return sRead;
}

/* 0x00496B00 */
short __cdecl INO_PC_wReadJoystickDemo(INO_tdstDevice *pDevice)
{
    INO_PC_tdstJoyState *pstJoy;
    INO_tdstAxisCaps *pstAxis;
    unsigned char  ucDraw;

    (void)INO_PC_lGetInputProduced();
    pstJoy = (INO_PC_tdstJoyState *)pDevice->m_p_stState;
    pstAxis = ((INO_PC_tdstAxisDeviceCaps *)pDevice->m_p_stCaps)->a_stAxis;
    pstJoy->m_ucStatus = (unsigned char)((pstJoy->m_ucStatus & (unsigned char)~INO_C_ucAccessError) | INO_C_ucAcquired);

    INO_PC_M_vDemoInput(pstJoy->a_lAxis[0], -pstAxis->m_lRange, pstAxis->m_lRange)
    INO_PC_M_vDemoInput(pstJoy->a_lAxis[1], -pstAxis->m_lRange, pstAxis->m_lRange)
    INO_PC_M_vDemoInput(pstJoy->a_lAxis[2], -pstAxis->m_lRange, pstAxis->m_lRange)
    INO_PC_M_vDemoInput(pstJoy->a_lAxis[3], -pstAxis->m_lRange, pstAxis->m_lRange)
    INO_PC_M_vDemoInput(pstJoy->a_lAxis[4], -pstAxis->m_lRange, pstAxis->m_lRange)
    INO_PC_M_vDemoInput(pstJoy->a_lAxis[5], -pstAxis->m_lRange, pstAxis->m_lRange)
    INO_PC_M_vDemoInput(pstJoy->ulButtons, 0, 255)

    return 1;
}

/* 0x00497050 */
void __cdecl INO_PC_fn_vUpdateAxisFlags(INO_tdstDevice *pDevice)
{
    INO_tdstAxisCaps    *pstAxis;
    INO_PC_tdstJoyState *pstJoy;

    pstJoy = (INO_PC_tdstJoyState *)pDevice->m_p_stState;

    pstAxis = ((INO_PC_tdstAxisDeviceCaps *)pDevice->m_p_stCaps)->a_stAxis;
    pstJoy->uwDirection = 0;
    if (pstJoy->a_lAxis[0] < -pstAxis[0].m_lThreshold)
    {
        pstJoy->uwDirection = C_ulJoyLeft;
    }
    else if (pstJoy->a_lAxis[0] > pstAxis[0].m_lThreshold)
    {
        pstJoy->uwDirection = C_ulJoyRight;
    }

    if (pstJoy->a_lAxis[1] > pstAxis[1].m_lThreshold)
    {
        pstJoy->uwDirection |= C_ulJoyDown;
    }
    else if (pstJoy->a_lAxis[1] < -pstAxis[1].m_lThreshold)
    {
        pstJoy->uwDirection |= C_ulJoyUp;
    }
    if (pstJoy->a_lAxis[2] < -pstAxis[2].m_lThreshold)
    {
        pstJoy->uwDirection |= C_ulJoyZDown;
        return;
    }
    if (pstJoy->a_lAxis[2] > pstAxis[2].m_lThreshold)
    {
        pstJoy->uwDirection |= C_ulJoyZUp;
    }
}

/* 0x004970C0 */
void __cdecl INO_PC_fn_vPushTripleRecord(INO_tdstDevice *pDevice)
{
    short                 wState;
    INO_PC_tdstJoyRecord *p_stDest;
    INO_PC_tdstJoyState  *pstJoy;

    wState = pDevice->m_wRecordNumber;
    pstJoy = (INO_PC_tdstJoyState *)pDevice->m_p_stState;
    p_stDest = (INO_PC_tdstJoyRecord *)pDevice->m_pvHistoric;
    if (wState == 0)
    {
        p_stDest[0].ulTimeCount = pDevice->m_ulLastTimeCount;
        p_stDest[0].ulButtons = pstJoy->ulButtons;
        p_stDest[0].uwDirection = pstJoy->uwDirection;
        pDevice->m_wRecordNumber = 1;
        return;
    }
    pDevice->m_wHistoricHead = (short)(pDevice->m_wHistoricHead + 1);
    if (pDevice->m_wHistoricHead == pDevice->m_wHistoricSize)
        pDevice->m_wHistoricHead = 0;
    if (wState != pDevice->m_wHistoricSize)
        pDevice->m_wRecordNumber = (short)(wState + 1);
    p_stDest[pDevice->m_wHistoricHead].ulTimeCount = pDevice->m_ulLastTimeCount;
    p_stDest[pDevice->m_wHistoricHead].ulButtons = pstJoy->ulButtons;
    p_stDest[pDevice->m_wHistoricHead].uwDirection = pstJoy->uwDirection;
}

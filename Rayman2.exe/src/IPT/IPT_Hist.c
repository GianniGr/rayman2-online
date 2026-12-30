#include <limits.h>
#include <string.h>
#include "IPT/IPT.h"
#include "IPT/IPT_Hist.h"
#include "INO/INO.h"
#include "INO/Specif/PC_INO.h"

#include "IPT/IPT_KDef.h"
#include "INO/Joystick.h"

/* 0x00430DE0 */
static short IPT_PC_fn_wConvertKey(short swKey)
{
    long i = 0;

    while (IPT_g_ConvertAZERTYtoQWERTY[i].swAZERTYKeyValue != -1
        && IPT_g_ConvertAZERTYtoQWERTY[i].swAZERTYKeyValue != swKey)
    {
        i++;
    }
    if (IPT_g_ConvertAZERTYtoQWERTY[i].swAZERTYKeyValue != -1)
        return IPT_g_ConvertAZERTYtoQWERTY[i].swQWERTYKeyValue;

    return swKey;
}

void __cdecl IPT_fn_vActualizeHistoric(void)
{
    long            i,j;
    long            lPadNumber;
    long            lFound = 0;
    INO_tdstDevice *hDevice;
    INO_tdstDevice *hKeyboardDevice;
    short           swKey;
    unsigned short  uwJustReleased;
    unsigned short  uwJustPressed;
    struct IPT_tdstHistoricElement_ hHistoricElement = { 0 };

    hKeyboardDevice = IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];

    for (i=0;(swKey = IPT_g_hScriptKeyValue[i].swKeyValue)!=-1;i++)
    {
        if (INO_PC_M_bKeyJustPressed(INO_PC_M_pKeyboardState(hKeyboardDevice), swKey))
        {
            lFound = 1;
            hHistoricElement.bf2State      = IPT_E_InProgress;
            hHistoricElement.bf6DeviceType = IPT_E_KeyboardDeviceEvent;
            if (IPT_g_hInputStructure.ucKeyboardType == IPT_C_AZERTYKeyBoardType)
                hHistoricElement.swDeviceValue = swKey;
            else
                hHistoricElement.swDeviceValue = IPT_PC_fn_wConvertKey(swKey);
            hHistoricElement.ucCounter     = 0;
            IPT_g_hInputStructure.p_ucKeyboardCounter[swKey] = 0;
        }
        else if (INO_PC_M_bKeyJustReleased(INO_PC_M_pKeyboardState(hKeyboardDevice), swKey))
            IPT_g_hInputStructure.p_ucKeyboardCounter[swKey] = 0;
        IPT_g_hInputStructure.p_ucKeyboardCounter[swKey] =
            min(UCHAR_MAX, IPT_g_hInputStructure.p_ucKeyboardCounter[swKey] + 1);
    }

    if (!lFound&&IPT_g_hInputStructure.ucOnePadActivate == IPT_C_ActivateDevice)
    {
        for (i=IPT_E_Pad00DeviceEvent;!lFound&&i<IPT_E_NumberOfDeviceEvent;i++)
        {
            lPadNumber = i-IPT_E_Pad00DeviceEvent;
            if (  IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]==IPT_C_ActivateJoystickDevice
                ||IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]==IPT_C_ActivatePadDevice)
            {
                hDevice = IPT_g_hInputStructure.a_hINODevice[i];
                uwJustReleased = INO_PC_uwGetHistoricRecordSecondWord(hDevice, 1) & ~INO_PC_M_pJoyState(hDevice)->uwDirection;
                uwJustPressed  = ~INO_PC_uwGetHistoricRecordSecondWord(hDevice, 1) & INO_PC_M_pJoyState(hDevice)->uwDirection;

                if (uwJustPressed & C_ulJoyUp)
                {
                    lFound = 1;
                    hHistoricElement.bf2State      = IPT_E_InProgress;
                    hHistoricElement.bf6DeviceType = (unsigned char)i;
                    hHistoricElement.swDeviceValue = IPT_E_PadUp;
                    hHistoricElement.ucCounter     = 0;
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadUp] = 0;
                }
                else if (uwJustReleased & C_ulJoyUp)
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadUp] = 0;
                IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadUp] =
                    min(UCHAR_MAX, IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadUp] + 1);

                if (uwJustPressed & C_ulJoyDown)
                {
                    lFound = 1;
                    hHistoricElement.bf2State      = IPT_E_InProgress;
                    hHistoricElement.bf6DeviceType = (unsigned char)i;
                    hHistoricElement.swDeviceValue = IPT_E_PadDown;
                    hHistoricElement.ucCounter     = 0;
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadDown] = 0;
                }
                else if (uwJustReleased & C_ulJoyDown)
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadDown] = 0;
                IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadDown] =
                    min(UCHAR_MAX, IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadDown] + 1);

                if (uwJustPressed & C_ulJoyLeft)
                {
                    lFound = 1;
                    hHistoricElement.bf2State      = IPT_E_InProgress;
                    hHistoricElement.bf6DeviceType = (unsigned char)i;
                    hHistoricElement.swDeviceValue = IPT_E_PadLeft;
                    hHistoricElement.ucCounter     = 0;
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadLeft] = 0;
                }
                else if (uwJustReleased & C_ulJoyLeft)
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadLeft] = 0;
                IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadLeft] =
                    min(UCHAR_MAX, IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadLeft] + 1);

                if (uwJustPressed & C_ulJoyRight)
                {
                    lFound = 1;
                    hHistoricElement.bf2State      = IPT_E_InProgress;
                    hHistoricElement.bf6DeviceType = (unsigned char)i;
                    hHistoricElement.swDeviceValue = IPT_E_PadRight;
                    hHistoricElement.ucCounter     = 0;
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadRight] = 0;
                }
                else if (uwJustReleased & C_ulJoyRight)
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadRight] = 0;
                IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadRight] =
                    min(UCHAR_MAX, IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_E_PadRight] + 1);

                for (j=IPT_E_PadFirstButton;!lFound&&j<IPT_E_JoyLastButton;j++)
                {
                    /* FIX(BUGS.md#16) */
                    /* the flag table holds the 32 pad buttons; past it (the joystick
                       buttons) a zero flag: never pressed or released, as the table's
                       neighbour reads with a real pad, and the counters still count */
                    unsigned long ulFlag = j <= IPT_E_PadLastButton ? IPT_g_ulPadAndJoyButtonFlag[j-IPT_E_PadFirstButton] : 0;
                    if (INO_PC_M_bJoystickButtonJustPressed(hDevice, ulFlag))
                    {
                        lFound = 1;
                        hHistoricElement.bf2State      = IPT_E_InProgress;
                        hHistoricElement.bf6DeviceType = (unsigned char)i;
                        hHistoricElement.swDeviceValue = IPT_g_hScriptPadValue[j].swKeyValue;
                        hHistoricElement.ucCounter     = 0;
                        IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_g_hScriptPadValue[j].swKeyValue] = 0;
                    }
                    else if (INO_PC_M_bJoystickButtonJustReleased(hDevice, ulFlag))
                        IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_g_hScriptPadValue[j].swKeyValue] = 0;
                    IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_g_hScriptPadValue[j].swKeyValue] =
                        min(UCHAR_MAX, IPT_g_hInputStructure.p_ucPadAndJoyCounter[lPadNumber][IPT_g_hScriptPadValue[j].swKeyValue] + 1);
                }
            }
        }
    }

    if (lFound)
    {
        memmove(&IPT_g_hInputStructure.hEventHistoric[1], &IPT_g_hInputStructure.hEventHistoric[0],
                (IPT_g_hInputStructure.sEventHistoricSize - 1) * sizeof(IPT_tdstHistoricElement));
        IPT_g_hInputStructure.hEventHistoric[0] = hHistoricElement;
    }

    for (i = 0; i < IPT_g_hInputStructure.sEventHistoricSize; i++)
    {

        if (  IPT_g_hInputStructure.hEventHistoric[i].bf6DeviceType==IPT_E_KeyboardDeviceEvent
            &&IPT_g_hInputStructure.hEventHistoric[i].bf2State==IPT_E_InProgress
            &&INO_PC_M_pKeyboardState(hKeyboardDevice)->a_ucTabKey[INO_PC_M_pKeyboardState(hKeyboardDevice)->wCurrentTab][IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue] != 0)
        {
            IPT_g_hInputStructure.hEventHistoric[i].ucCounter=min(UCHAR_MAX,IPT_g_hInputStructure.hEventHistoric[i].ucCounter+1);
        }
        else if (  IPT_g_hInputStructure.hEventHistoric[i].bf6DeviceType>=IPT_E_Pad00DeviceEvent
                 &&IPT_g_hInputStructure.hEventHistoric[i].bf6DeviceType<=IPT_E_Pad15DeviceEvent
                 &&IPT_g_hInputStructure.hEventHistoric[i].bf2State==IPT_E_InProgress)
        {
            hDevice = IPT_g_hInputStructure.a_hINODevice[IPT_g_hInputStructure.hEventHistoric[i].bf6DeviceType];
            if (  (  IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue==IPT_E_PadUp
                   &&(INO_PC_M_pJoyState(hDevice)->uwDirection & C_ulJoyUp))
                ||(  IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue==IPT_E_PadDown
                   &&(INO_PC_M_pJoyState(hDevice)->uwDirection & C_ulJoyDown))
                ||(  IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue==IPT_E_PadLeft
                   &&(INO_PC_M_pJoyState(hDevice)->uwDirection & C_ulJoyLeft))
                ||(  IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue==IPT_E_PadRight
                   &&(INO_PC_M_pJoyState(hDevice)->uwDirection & C_ulJoyRight))
                ||(  IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue>=IPT_E_PadFirstButton
                   &&IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue<=IPT_E_PadLastButton
                   &&(INO_PC_M_pJoyState(hDevice)->ulButtons & IPT_g_ulPadAndJoyButtonFlag[IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue-IPT_E_PadFirstButton])
                     ==IPT_g_ulPadAndJoyButtonFlag[IPT_g_hInputStructure.hEventHistoric[i].swDeviceValue-IPT_E_PadFirstButton])
               )
            {
                IPT_g_hInputStructure.hEventHistoric[i].ucCounter=min(UCHAR_MAX,IPT_g_hInputStructure.hEventHistoric[i].ucCounter+1);
            }
            else
            {
                if (IPT_g_hInputStructure.hEventHistoric[i].bf2State==IPT_E_InProgress)
                    IPT_g_hInputStructure.hEventHistoric[i].bf2State = IPT_E_Stopping;
                else if (IPT_g_hInputStructure.hEventHistoric[i].bf2State==IPT_E_Stopping)
                    IPT_g_hInputStructure.hEventHistoric[i].bf2State = IPT_E_Stopped;
            }
        }
        else
        {
            if (IPT_g_hInputStructure.hEventHistoric[i].bf2State==IPT_E_InProgress)
                IPT_g_hInputStructure.hEventHistoric[i].bf2State = IPT_E_Stopping;
            else if (IPT_g_hInputStructure.hEventHistoric[i].bf2State==IPT_E_Stopping)
                IPT_g_hInputStructure.hEventHistoric[i].bf2State = IPT_E_Stopped;
        }
    }
}

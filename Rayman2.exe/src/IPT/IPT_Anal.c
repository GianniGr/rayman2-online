#include "IPT/IPT.h"
#include "IPT/Specif/PC_Kwan.h"
#include "IPT/IPT_Anal.h"
#include "IPT/Specif/PC_Anal.h"
#include "IPT/IPT_Hist.h"
#include "GAM.h"
#include "ERM/CpaError.h"

#include "INO/INO.h"

#define IPT_PC_wPollDevice(hDevice) INO_M_wReadDevice((INO_tdstDevice *)(hDevice))

#include <stdio.h>
#include <stdlib.h>
#include "GLI/GLD.h"
#include "FIL/FIL_Pub.h"

#include "GAM/STRUCTUR/Engmode.h"
#include <limits.h>
#include "IPT/Specif/sdl_ipt.h"

unsigned char __cdecl IPT_fn_bIsEntryActionValid(IPT_tdxHandleToEntryElement _hEntryElement);

void __cdecl IPT_fn_vReadInput(void)
{
    unsigned long          i;
    IPT_tdstEntryElement  *hEntryElement;
    unsigned char          ucIsActionValid;
    unsigned char          ucAnyDeviceHasInput = IPT_C_FALSE;
    long                   lState;

    if (IPT_g_hInputStructure.ucOnePadActivate == IPT_C_ActivateDevice)
    {
        if ((short)INO_fn_wReadAllDevices(INO_C_uwJoystick, INO_C_wConnectedDevices) != 0)
            ucAnyDeviceHasInput = IPT_C_TRUE;
    }

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_KeyboardDeviceEvent] == IPT_C_ActivateDevice)
    {
        if (IPT_PC_wPollDevice(IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent]) != 0)
            ucAnyDeviceHasInput = IPT_C_TRUE;
    }

    if (IPT_PC_g_bMouseEnabled != 0 &&
        IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] == IPT_C_ActivateMouseDevice)
    {
        if (IPT_PC_wPollDevice(IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent]) != 0)
            ucAnyDeviceHasInput = IPT_C_TRUE;
    }

    if (ucAnyDeviceHasInput == IPT_C_TRUE)
    {

        IPT_fn_vActualizeHistoric();
        IPT_g_ulAnyDeviceInputFlag = 0;

        for (i = 0; i < IPT_g_hInputStructure.ulNumberOfEntryElement; i++)
        {
            hEntryElement = &IPT_g_hInputStructure.d_stEntryElementArray[i];
            if (hEntryElement->bIsActivate == IPT_C_TRUE)
            {
                ucIsActionValid = IPT_fn_bIsEntryActionValid(hEntryElement);

                if (ucIsActionValid == IPT_C_TRUE && IPT_fn_bIsValidated(hEntryElement))
                {
                    lState = hEntryElement->lState + 1;
                    if (lState > LONG_MAX)
                        lState = LONG_MAX;
                    hEntryElement->lState = lState;
                }
                else if (ucIsActionValid == IPT_C_FALSE && IPT_fn_bIsInvalidated(hEntryElement))
                {
                    lState = hEntryElement->lState - 1;
                    /* the 4-byte minimum (long has 8 bytes on x86_64 Linux: 0x80000000L is positive there) */
                    if (lState < -0x7fffffffL - 1)
                        lState = -0x7fffffffL - 1;
                    hEntryElement->lState = lState;
                }
                else if (ucIsActionValid == IPT_C_FALSE && IPT_fn_bIsValidated(hEntryElement))
                    hEntryElement->lState = -1;
                else if (ucIsActionValid == IPT_C_TRUE && IPT_fn_bIsInvalidated(hEntryElement))
                    hEntryElement->lState = 1;
            }
        }
    }
    IPT_fn_vPollPadBindWait();
}

/* 0x0042E850 */
unsigned char __cdecl IPT_fn_bIsJustValidated(IPT_tdxHandleToEntryElement _hEntryElement)
{
    return(((_hEntryElement != NULL) && (_hEntryElement->lState == 1)) ? IPT_C_TRUE : IPT_C_FALSE);
}

unsigned char __cdecl IPT_fn_bIsValidated(IPT_tdxHandleToEntryElement _hEntryElement)
{
    return (((_hEntryElement != NULL) && (_hEntryElement->lState > 0)) ? IPT_C_TRUE : IPT_C_FALSE);
}

unsigned char __cdecl IPT_fn_bIsJustInvalidated(IPT_tdxHandleToEntryElement _hEntryElement)
{
    return (((_hEntryElement != NULL) && (_hEntryElement->lState == -1)) ? IPT_C_TRUE : IPT_C_FALSE);
}

unsigned char __cdecl IPT_fn_bIsInvalidated(IPT_tdxHandleToEntryElement _hEntryElement)
{
    return (((_hEntryElement == NULL) || (_hEntryElement->lState < 0)) ? IPT_C_TRUE : IPT_C_FALSE);
}

float __cdecl IPT_fn_lGetAnalogicValue(IPT_tdxHandleToEntryElement _hEntryElement)
{

    if (_hEntryElement != NULL)
        return _hEntryElement->xAnalogicValue;
    return MTH_C_ZERO;
}

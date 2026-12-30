#include <math.h>
#include <stddef.h>
#include "IPT/IPT.h"
#include "IPT/Specif/PC_Kwan.h"
#include "IPT/Specif/PC_Main.h"
#include "IPT/IPT_Anal.h"
#include "IPT/Specif/PC_Anal.h"
#include "IPT/ErrIPT.h"
#include "IPT/IPT_KDef.h"
#include "INO/INO.h"
#include "INO/Specif/PC_INO.h"

#define IPT_PC_M_pKbState(hDev)       ((INO_tdstKeyboardState *)(hDev)->m_p_stState)
#define IPT_PC_M_wKbTab(hDev)         (IPT_PC_M_pKbState(hDev)->wCurrentTab)
#define IPT_PC_M_ucKbKey(hDev, wTab)  \
    (IPT_PC_M_pKbState(hDev)->a_ucTabKey[wTab][IPT_g_hNextParameter->u_ElementUnion.swKey])
#define IPT_PC_M_ucKbKeyNow(hDev)     IPT_PC_M_ucKbKey(hDev, IPT_PC_M_wKbTab(hDev))
#define IPT_PC_M_ucKbKeyBefore(hDev)  IPT_PC_M_ucKbKey(hDev, 1 - IPT_PC_M_wKbTab(hDev))

#define IPT_PC_pfnPadReadDirs(pDev, n) \
    INO_PC_uwGetHistoricRecordSecondWord((pDev), (short)(n))

#define IPT_PC_pfnPadReadButtons(pDev, n) \
    INO_PC_ulGetHistoricRecordFirstDword((pDev), (short)(n))

#define IPT_PC_M_swAction()             (IPT_g_hNextParameter->u_ElementUnion.swPadAction)
#define IPT_PC_M_ulButtonFlag()         (IPT_g_ulPadAndJoyButtonFlag[IPT_PC_M_swAction() - IPT_E_PadFirstButton])
#define IPT_PC_M_bButtonOn(ulButtons)   (((ulButtons) & IPT_PC_M_ulButtonFlag()) == IPT_PC_M_ulButtonFlag())
#define IPT_PC_M_bButtonOff(ulButtons)  (((ulButtons) & IPT_PC_M_ulButtonFlag()) != IPT_PC_M_ulButtonFlag())
#define IPT_PC_M_bIsButtonAction()      \
    (IPT_PC_M_swAction() >= IPT_E_PadFirstButton && IPT_PC_M_swAction() <= IPT_E_PadLastButton)
#define IPT_PC_M_ucPadCounter(ulPad)    \
    (IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPad][IPT_PC_M_swAction()])
#define IPT_PC_M_bPadCounterInRange(ulPad)                                   \
    (IPT_PC_M_ucPadCounter(ulPad) >= IPT_g_hNextParameter->ucMinCounterInput  \
     && IPT_PC_M_ucPadCounter(ulPad) <= IPT_g_hNextParameter->ucMaxCounterInput)

#define IPT_PC_M_uwPadDirs(pState)      ((pState)->uwDirection)
#define IPT_PC_M_ulPadButtons(pState)   ((pState)->ulButtons)

#define IPT_KW_xJoyAxisScale  (100.0f)

#define IPT_PC_M_lJoyPos(hDev, n)    (((INO_PC_tdstJoyState *)(hDev)->m_p_stState)->a_lAxis[n])
#define IPT_PC_M_lJoyRange(hDev, n)  (((INO_PC_tdstAxisDeviceCaps *)(hDev)->m_p_stCaps)->a_stAxis[n].m_lRange)

#define IPT_M_JoyOrPadActive(n) \
    (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+(n)] == IPT_C_JoyKeywordDeviceActive || \
     IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+(n)] == IPT_C_ActivatePadDevice)

#define IPT_PC_M_ulJoyButtonFlag()        (IPT_g_ulPadAndJoyButtonFlag[IPT_g_hNextParameter->u_ElementUnion.swPadAction - IPT_E_JoyFirstButton])
#define IPT_PC_M_bJoyButtonOn(ulButtons)  (((ulButtons) & IPT_PC_M_ulJoyButtonFlag()) == IPT_PC_M_ulJoyButtonFlag())
#define IPT_PC_M_bJoyButtonOff(ulButtons) (((ulButtons) & IPT_PC_M_ulJoyButtonFlag()) != IPT_PC_M_ulJoyButtonFlag())
#define IPT_PC_M_bIsJoyButtonAction()     \
    (IPT_g_hNextParameter->u_ElementUnion.swJoyAction >= IPT_E_JoyFirstButton \
     && IPT_g_hNextParameter->u_ElementUnion.swJoyAction <= IPT_E_JoyLastButton)

#define IPT_PC_M_uwDevDirs(hDev)     IPT_PC_M_uwPadDirs((INO_PC_tdstJoyState *)(hDev)->m_p_stState)
#define IPT_PC_M_ulDevButtons(hDev)  IPT_PC_M_ulPadButtons((INO_PC_tdstJoyState *)(hDev)->m_p_stState)

/* 0x0045FEB0 */
extern long __cdecl _ftol(void);

float IPT_KW_a_xCorrectionTable[46] = {
    1.0f, 1.000247f, 1.000987f, 1.00222f, 1.003943f, 1.006154f, 1.00885f, 1.012026f,
    1.01568f, 1.019804f, 1.024394f, 1.029443f, 1.034945f, 1.040892f, 1.047277f, 1.054093f,
    1.061329f, 1.068979f, 1.077033f, 1.085482f, 1.094318f, 1.10353f, 1.113109f, 1.123047f,
    1.133333f, 1.143959f, 1.154914f, 1.16619f, 1.177778f, 1.189667f, 1.20185f, 1.214318f,
    1.227061f, 1.240072f, 1.253341f, 1.266862f, 1.280625f, 1.294623f, 1.308849f, 1.323296f,
    1.337955f, 1.352821f, 1.367886f, 1.383144f, 1.398588f, 1.414214f
};

IPT_tdxHandleToEntryElement g_h_ActualEntryInput;		/* 0x00509E34 */
IPT_tdxHandleToKeyWordElement IPT_g_hNextParameter;		/* 0x00509E38 */
unsigned long IPT_g_ulSequenceAnalyseNumber;

/* 0x509E60 */
unsigned long IPT_g_ulAnyDeviceInputFlag;

#define IPT_C_KeyWordElementSize 8

enum { IPT_C_lAxisCapsRangeOffset = offsetof(INO_PC_tdstAxisDeviceCaps, a_stAxis)
                                  + offsetof(INO_tdstAxisCaps, m_lRange) };

/* 0x0042EAC0 */
unsigned char __cdecl IPT_fn_bIsEntryActionValid(IPT_tdxHandleToEntryElement _hEntryElement)
{
	unsigned char ucIsValid = IPT_C_FALSE;

	g_h_ActualEntryInput = _hEntryElement;
	g_h_ActualEntryInput->xAnalogicValue = MTH_C_ZERO;

	IPT_g_hNextParameter = &_hEntryElement->d_stKeyWordElementArray[0];
	if (IPT_g_hNextParameter != NULL)
		ucIsValid = IPT_fn_bIsKeyWordValid( IPT_g_hNextParameter );
	return (ucIsValid);
}
#include "ERM/CpaError.h"

unsigned char __cdecl IPT_fn_bIsKeyWordValid(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{

    unsigned char ucReturn = IPT_C_FALSE;
    unsigned char (* p_fn_bFunction) (IPT_tdxHandleToKeyWordElement);

    if ((p_fn_bFunction = IPT_p_fn_bIsKeyWordValid[(_hKeyWordElement->u_ElementUnion.swKeyWord)&0x00ff]) != NULL)
        ucReturn = p_fn_bFunction(_hKeyWordElement);
    else
    {

        Erm_fn_ClearLastError(C_ucErmDefaultChannel);
        Erm_fn_v_UpdateLastError(0x0E, (unsigned char)g_ucIPTModuleId,
                                C_ucErmDefaultChannel, 0x0C,
                                C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, NULL);
    }
    return ucReturn;
}

/* 0x0042EAF0 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_And(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;

	IPT_g_hNextParameter = _hKeyWordElement+1;
	ucReturn = ( (IPT_fn_bIsKeyWordValid(IPT_g_hNextParameter)==IPT_C_TRUE)
			 &(IPT_fn_bIsKeyWordValid(IPT_g_hNextParameter)==IPT_C_TRUE))
			?IPT_C_TRUE:IPT_C_FALSE;

 return(ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_Or(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;

	IPT_g_hNextParameter = _hKeyWordElement+1;
	ucReturn = ( (IPT_fn_bIsKeyWordValid(IPT_g_hNextParameter)==IPT_C_TRUE)
			 |(IPT_fn_bIsKeyWordValid(IPT_g_hNextParameter)==IPT_C_TRUE))
			?IPT_C_TRUE:IPT_C_FALSE;

 return(ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_Not(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ucReturn = (IPT_fn_bIsKeyWordValid(IPT_g_hNextParameter) == IPT_C_FALSE) ? IPT_C_TRUE : IPT_C_FALSE;

    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_KeyJustPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    INO_tdstDevice *hDev = (INO_tdstDevice *)IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];
    unsigned char   ucReturn;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    if (IPT_PC_M_ucKbKeyNow(hDev) && !IPT_PC_M_ucKbKeyBefore(hDev))
        ucReturn = IPT_C_TRUE;
    else
        ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_KeyJustReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    INO_tdstDevice *hDev = (INO_tdstDevice *)IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];
    unsigned char   ucReturn;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    if (!IPT_PC_M_ucKbKeyNow(hDev) && IPT_PC_M_ucKbKeyBefore(hDev))
        ucReturn = IPT_C_TRUE;
    else
        ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_KeyPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    INO_tdstDevice *hDev = (INO_tdstDevice *)IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];
    unsigned char   ucReturn;
    unsigned char   ucCounter;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    if (IPT_PC_M_ucKbKeyNow(hDev)
        && (ucCounter = IPT_g_hInputStructure.p_ucKeyboardCounter[IPT_g_hNextParameter->u_ElementUnion.swKey])
           >= IPT_g_hNextParameter->ucMinCounterInput
        && ucCounter <= IPT_g_hNextParameter->ucMaxCounterInput)
        ucReturn = IPT_C_TRUE;
    else
        ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_KeyReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    INO_tdstDevice *hDev = (INO_tdstDevice *)IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];
    unsigned char   ucReturn;
    unsigned char   ucCounter;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    if (!IPT_PC_M_ucKbKeyNow(hDev)
        && (ucCounter = IPT_g_hInputStructure.p_ucKeyboardCounter[IPT_g_hNextParameter->u_ElementUnion.swKey])
           >= IPT_g_hNextParameter->ucMinCounterInput
        && ucCounter <= IPT_g_hNextParameter->ucMaxCounterInput)
        ucReturn = IPT_C_TRUE;
    else
        ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_PadJustPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;
    INO_PC_tdstJoyState *pState;
    unsigned short uwDirs;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulPadNumber] == IPT_C_ActivatePadDevice)
    {
        pState = (INO_PC_tdstJoyState *)hDev->m_p_stState;
        uwDirs = ~IPT_PC_pfnPadReadDirs(hDev, 1) & IPT_PC_M_uwPadDirs(pState);
        switch (IPT_PC_M_swAction())
        {
            case IPT_E_PadUp:    ucReturn = (uwDirs >> 2) & 1; break;
            case IPT_E_PadDown:  ucReturn = (uwDirs >> 3) & 1; break;
            case IPT_E_PadLeft:  ucReturn = uwDirs & 1; break;
            case IPT_E_PadRight: ucReturn = (uwDirs >> 1) & 1; break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOn(IPT_PC_M_ulPadButtons(pState))
                                && IPT_PC_M_bButtonOff(IPT_PC_pfnPadReadButtons(hDev, 1)))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_PadJustReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;
    INO_PC_tdstJoyState *pState;
    unsigned short uwDirs;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulPadNumber] == IPT_C_ActivatePadDevice)
    {
        pState = (INO_PC_tdstJoyState *)hDev->m_p_stState;
        uwDirs = IPT_PC_pfnPadReadDirs(hDev, 1) & ~IPT_PC_M_uwPadDirs(pState);
        switch (IPT_PC_M_swAction())
        {
            case IPT_E_PadUp:    ucReturn = (uwDirs >> 2) & 1; break;
            case IPT_E_PadDown:  ucReturn = (uwDirs >> 3) & 1; break;
            case IPT_E_PadLeft:  ucReturn = uwDirs & 1; break;
            case IPT_E_PadRight: ucReturn = (uwDirs >> 1) & 1; break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOff(IPT_PC_M_ulPadButtons(pState))
                                && IPT_PC_M_bButtonOn(IPT_PC_pfnPadReadButtons(hDev, 1)))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_PadPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;
    INO_PC_tdstJoyState *pState;
    unsigned short uwDirs;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulPadNumber] == IPT_C_ActivatePadDevice)
    {
        pState = (INO_PC_tdstJoyState *)hDev->m_p_stState;
        uwDirs = IPT_PC_M_uwPadDirs(pState);
        switch (IPT_g_hNextParameter->u_ElementUnion.swPadAction)
        {
            case IPT_E_PadUp:
                ucReturn = ((uwDirs & 4)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]>=IPT_g_hNextParameter->ucMinCounterInput)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]<=IPT_g_hNextParameter->ucMaxCounterInput)
                 )?IPT_C_TRUE:IPT_C_FALSE;
                break;
            case IPT_E_PadDown:
                ucReturn = ((uwDirs & 8)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]>=IPT_g_hNextParameter->ucMinCounterInput)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]<=IPT_g_hNextParameter->ucMaxCounterInput)
                 )?IPT_C_TRUE:IPT_C_FALSE;
                break;
            case IPT_E_PadLeft:
                ucReturn = ((uwDirs & 1)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]>=IPT_g_hNextParameter->ucMinCounterInput)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]<=IPT_g_hNextParameter->ucMaxCounterInput)
                 )?IPT_C_TRUE:IPT_C_FALSE;
                break;
            case IPT_E_PadRight:
                ucReturn = ((uwDirs & 2)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]>=IPT_g_hNextParameter->ucMinCounterInput)
                  &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]<=IPT_g_hNextParameter->ucMaxCounterInput)
                 )?IPT_C_TRUE:IPT_C_FALSE;
                break;
            default:
                if (IPT_g_hNextParameter->u_ElementUnion.swPadAction>=IPT_E_PadFirstButton&&IPT_g_hNextParameter->u_ElementUnion.swPadAction<=IPT_E_PadLastButton)
                    ucReturn = (IPT_PC_M_bButtonOn(IPT_PC_M_ulPadButtons(pState))
                                &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]>=IPT_g_hNextParameter->ucMinCounterInput)
                                &&(IPT_g_hInputStructure.p_ucPadAndJoyCounter[ulPadNumber][IPT_g_hNextParameter->u_ElementUnion.swPadAction]<=IPT_g_hNextParameter->ucMaxCounterInput))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_PadReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;
    INO_PC_tdstJoyState *pState;
    unsigned short uwDirs;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulPadNumber] == IPT_C_ActivatePadDevice)
    {
        pState = (INO_PC_tdstJoyState *)hDev->m_p_stState;
        uwDirs = ~IPT_PC_M_uwPadDirs(pState);
        switch (IPT_PC_M_swAction())
        {
            case IPT_E_PadUp:
                ucReturn = ((uwDirs & 4) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadDown:
                ucReturn = ((uwDirs & 8) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadLeft:
                ucReturn = ((uwDirs & 1) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadRight:
                ucReturn = ((uwDirs & 2) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOff(IPT_PC_M_ulPadButtons(pState))
                                && IPT_PC_M_bPadCounterInRange(ulPadNumber))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickAxeValue(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulJoyNumber;
    unsigned long  ulActionNumber;
    long           lMinValue, lMaxValue;
    MTH_tdxReal dfPosition = 0.0f, dfTest;   /* FIX(BUGS.md#42) */
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    IPT_g_hNextParameter++;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    ulActionNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    lMinValue = MTH_M_xLongToReal(IPT_g_hNextParameter->u_ElementUnion.swJoyValueMin);

    IPT_g_hNextParameter ++;
    lMaxValue = MTH_M_xLongToReal(IPT_g_hNextParameter->u_ElementUnion.swJoyValueMax);

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {
        switch (ulActionNumber)
        {
            case IPT_E_JoyXValue: dfPosition = (float)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: dfPosition = (float)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: dfPosition = (float)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: dfPosition = (float)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: dfPosition = (float)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: dfPosition = (float)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }

        dfTest = dfPosition * IPT_KW_xJoyAxisScale;
        ucReturn = ((long)dfTest >= lMinValue && (long)dfTest <= lMaxValue) ? IPT_C_TRUE : IPT_C_FALSE;
        if (ucReturn == IPT_C_TRUE)
            g_h_ActualEntryInput->xAnalogicValue = dfTest;
    }

    IPT_g_hNextParameter++;
    return (ucReturn);
}

/* 0x0042F390 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickAngularValue(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    unsigned char   ucReturn = IPT_C_FALSE;
    unsigned long   ulJoyNumber;
    unsigned long   ulActionNumberX;
    unsigned long   ulActionNumberY;
    long            lMinValue, lMaxValue;
    float           fAxisA = 0.0f;   /* FIX(BUGS.md#42) */
    float           fAxisB = 0.0f;
    float           fAngle;
    long            lAngle;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    IPT_g_hNextParameter++;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    ulActionNumberX = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    ulActionNumberY = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    lMinValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMin;
    IPT_g_hNextParameter++;
    lMaxValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMax;

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {

        switch (ulActionNumberX)
        {
            case IPT_E_JoyXValue: fAxisA = (float)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: fAxisA = (float)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: fAxisA = (float)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: fAxisA = (float)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: fAxisA = (float)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: fAxisA = (float)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }
        switch (ulActionNumberY)
        {
            case IPT_E_JoyXValue: fAxisB = (float)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: fAxisB = (float)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: fAxisB = (float)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: fAxisB = (float)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: fAxisB = (float)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: fAxisB = (float)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }

        if (fAxisB > -0.001 && fAxisB < 0.001 && fAxisA > -0.001 && fAxisA < 0.001)
            fAngle = MTH_C_ZERO;
        else
        {
            fAngle = atan2(fAxisB, fAxisA);
            fAngle *= MTH_C_180ByPi;
        }

        lAngle = (long)fAngle;
        ucReturn = (lAngle >= lMinValue && lAngle <= lMaxValue) ? IPT_C_TRUE : IPT_C_FALSE;
        if (ucReturn == IPT_C_TRUE)
            g_h_ActualEntryInput->xAnalogicValue = fAngle;
    }

    IPT_g_hNextParameter++;
    return ucReturn;
}

/* 0x0042F590 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickTrueNormValue(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    unsigned char   ucReturn = IPT_C_FALSE;
    unsigned long   ulJoyNumber;
    unsigned long   ulActionNumberX;
    unsigned long   ulActionNumberY;
    long            lMinValue, lMaxValue;
    MTH_tdxReal     xAxisA = 0.0f;   /* FIX(BUGS.md#42) */
    MTH_tdxReal     xAxisB = 0.0f;
    double          dNorm;
    long            lNorm;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    IPT_g_hNextParameter++;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    ulActionNumberX = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    ulActionNumberY = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    lMinValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMin;
    IPT_g_hNextParameter++;
    lMaxValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMax;

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {

        switch (ulActionNumberX)
        {
            case IPT_E_JoyXValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }
        switch (ulActionNumberY)
        {
            case IPT_E_JoyXValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }

        dNorm = sqrt(xAxisA * xAxisA + xAxisB * xAxisB) * 100.0;
        lNorm = (long)dNorm;
        ucReturn = (lNorm >= lMinValue && lNorm <= lMaxValue) ? IPT_C_TRUE : IPT_C_FALSE;
        if (ucReturn == IPT_C_TRUE)
            g_h_ActualEntryInput->xAnalogicValue = (float)dNorm;
    }

    IPT_g_hNextParameter++;
    return ucReturn;
}

/* 0x0042F750 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    unsigned char   ucReturn = IPT_C_FALSE;
    unsigned long   ulJoyNumber;
    unsigned long   ulActionNumberX;
    unsigned long   ulActionNumberY;
    long            lMinValue, lMaxValue;
    MTH_tdxReal     xAxisA = 0.0f;   /* FIX(BUGS.md#42) */
    MTH_tdxReal     xAxisB = 0.0f;
    double          dAngle;
    MTH_tdxReal     xNorm;
    MTH_tdxReal     xAngle;
    long            lIndex;
    MTH_tdxReal     xValue;
    long            lValue;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    IPT_g_hNextParameter++;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    ulActionNumberX = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    ulActionNumberY = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;
    IPT_g_hNextParameter++;
    lMinValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMin;
    IPT_g_hNextParameter++;
    lMaxValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMax;

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {

        switch (ulActionNumberX)
        {
            case IPT_E_JoyXValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: xAxisA = (double)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }
        switch (ulActionNumberY)
        {
            case IPT_E_JoyXValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 0) / IPT_PC_M_lJoyRange(hDev, 0); break;
            case IPT_E_JoyYValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 1) / IPT_PC_M_lJoyRange(hDev, 1); break;
            case IPT_E_JoyZValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 2) / IPT_PC_M_lJoyRange(hDev, 2); break;
            case IPT_E_JoyRValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 3) / IPT_PC_M_lJoyRange(hDev, 3); break;
            case IPT_E_JoyUValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 4) / IPT_PC_M_lJoyRange(hDev, 4); break;
            case IPT_E_JoyVValue: xAxisB = (double)IPT_PC_M_lJoyPos(hDev, 5) / IPT_PC_M_lJoyRange(hDev, 5); break;
        }

        dAngle = atan2(fabs(xAxisB), fabs(xAxisA));
        xNorm = sqrt(xAxisA * xAxisA + xAxisB * xAxisB) * 100.0;

        /* 0x49C6C0 */
        xAngle = 7.853981633974482E-1 - fabs(dAngle - 7.853981633974482E-1);
        lIndex = (long)(xAngle * -MTH_C_180ByPi);
        xValue = xNorm / IPT_KW_a_xCorrectionTable[-lIndex];

        xValue = min(100.0f, max(MTH_C_ZERO, xValue));

        lValue = (long)xValue;
        ucReturn = (lValue >= lMinValue && lValue <= lMaxValue) ? IPT_C_TRUE : IPT_C_FALSE;
        if (ucReturn == IPT_C_TRUE)
            g_h_ActualEntryInput->xAnalogicValue = xValue;
    }

    IPT_g_hNextParameter++;
    return ucReturn;
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickJustPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulJoyNumber;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {
        if (IPT_PC_M_bIsJoyButtonAction())
            ucReturn = (IPT_PC_M_bJoyButtonOn(IPT_PC_M_ulPadButtons((INO_PC_tdstJoyState *)hDev->m_p_stState))
                        && IPT_PC_M_bJoyButtonOff(IPT_PC_pfnPadReadButtons(hDev, 1)))
                       ? IPT_C_TRUE : IPT_C_FALSE;
    }
    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickJustReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulJoyNumber;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {
        if (IPT_PC_M_bIsJoyButtonAction())
            ucReturn = (IPT_PC_M_bJoyButtonOff(IPT_PC_M_ulPadButtons((INO_PC_tdstJoyState *)hDev->m_p_stState))
                        && IPT_PC_M_bJoyButtonOn(IPT_PC_pfnPadReadButtons(hDev, 1)))
                       ? IPT_C_TRUE : IPT_C_FALSE;
    }
    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulJoyNumber;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {
        if (IPT_PC_M_bIsJoyButtonAction())
            ucReturn = (IPT_PC_M_bJoyButtonOn(IPT_PC_M_ulPadButtons((INO_PC_tdstJoyState *)hDev->m_p_stState))
                        && IPT_PC_M_bPadCounterInRange(ulJoyNumber))
                       ? IPT_C_TRUE : IPT_C_FALSE;
    }
    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulJoyNumber;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulJoyNumber = IPT_g_hNextParameter->u_ElementUnion.swJoyNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulJoyNumber];
    IPT_g_hNextParameter++;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulJoyNumber] == IPT_C_ActivateJoystickDevice)
    {
        if (IPT_PC_M_bIsJoyButtonAction())
            ucReturn = (IPT_PC_M_bJoyButtonOff(IPT_PC_M_ulPadButtons((INO_PC_tdstJoyState *)hDev->m_p_stState))
                        && IPT_PC_M_bPadCounterInRange(ulJoyNumber))
                       ? IPT_C_TRUE : IPT_C_FALSE;
    }
    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;
    INO_PC_tdstJoyState *pState;
    unsigned short uwDirs;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_M_JoyOrPadActive(ulPadNumber))
    {
        pState = (INO_PC_tdstJoyState *)hDev->m_p_stState;
        uwDirs = ~IPT_PC_pfnPadReadDirs(hDev, 1) & IPT_PC_M_uwPadDirs(pState);
        switch (IPT_PC_M_swAction())
        {
            case IPT_E_PadUp:    ucReturn = (uwDirs >> 2) & 1; break;
            case IPT_E_PadDown:  ucReturn = (uwDirs >> 3) & 1; break;
            case IPT_E_PadLeft:  ucReturn = uwDirs & 1; break;
            case IPT_E_PadRight: ucReturn = (uwDirs >> 1) & 1; break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOn(IPT_PC_M_ulPadButtons(pState))
                                && IPT_PC_M_bButtonOff(IPT_PC_pfnPadReadButtons(hDev, 1)))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;
    INO_PC_tdstJoyState *pState;
    unsigned short uwDirs;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (  IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulPadNumber]==IPT_C_ActivateJoystickDevice
        ||IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent+ulPadNumber]==IPT_C_ActivatePadDevice)
    {
        pState = (INO_PC_tdstJoyState *)hDev->m_p_stState;
        uwDirs = IPT_PC_pfnPadReadDirs(hDev, 1) & ~IPT_PC_M_uwPadDirs(pState);
        switch (IPT_g_hNextParameter->u_ElementUnion.swPadAction)
        {
            case IPT_E_PadUp:    ucReturn = (uwDirs >> 2) & 1; break;
            case IPT_E_PadDown:  ucReturn = (uwDirs >> 3) & 1; break;
            case IPT_E_PadLeft:  ucReturn = uwDirs & 1; break;
            case IPT_E_PadRight: ucReturn = (uwDirs >> 1) & 1; break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOff(IPT_PC_M_ulPadButtons(pState))
                                && IPT_PC_M_bButtonOn(IPT_PC_pfnPadReadButtons(hDev, 1)))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickOrPadPressed(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_M_JoyOrPadActive(ulPadNumber))
    {
        switch (IPT_PC_M_swAction())
        {
            case IPT_E_PadUp:
                ucReturn = ((IPT_PC_M_uwDevDirs(hDev) & 4) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadDown:
                ucReturn = ((IPT_PC_M_uwDevDirs(hDev) & 8) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadLeft:
                ucReturn = ((IPT_PC_M_uwDevDirs(hDev) & 1) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadRight:
                ucReturn = ((IPT_PC_M_uwDevDirs(hDev) & 2) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOn(IPT_PC_M_ulDevButtons(hDev))
                                && IPT_PC_M_bPadCounterInRange(ulPadNumber))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    IPT_g_ulAnyDeviceInputFlag |= ucReturn;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_JoystickOrPadReleased(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char  ucReturn = IPT_C_FALSE;
    unsigned long  ulPadNumber;
    INO_tdstDevice *hDev;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+ulPadNumber];
    IPT_g_hNextParameter++;
    if (IPT_M_JoyOrPadActive(ulPadNumber))
    {
        switch (IPT_PC_M_swAction())
        {
            case IPT_E_PadUp:
                ucReturn = (!(IPT_PC_M_uwDevDirs(hDev) & 4) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadDown:
                ucReturn = (!(IPT_PC_M_uwDevDirs(hDev) & 8) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadLeft:
                ucReturn = (!(IPT_PC_M_uwDevDirs(hDev) & 1) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            case IPT_E_PadRight:
                ucReturn = (!(IPT_PC_M_uwDevDirs(hDev) & 2) && IPT_PC_M_bPadCounterInRange(ulPadNumber)) ? IPT_C_TRUE : IPT_C_FALSE;
                break;
            default:
                if (IPT_PC_M_bIsButtonAction())
                    ucReturn = (IPT_PC_M_bButtonOff(IPT_PC_M_ulDevButtons(hDev))
                                && IPT_PC_M_bPadCounterInRange(ulPadNumber))
                               ? IPT_C_TRUE : IPT_C_FALSE;
        }
    }
    IPT_g_hNextParameter++;
    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_ActionJustValidated(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;

 IPT_g_hNextParameter = _hKeyWordElement+1;
 ucReturn = (IPT_fn_bIsJustValidated(IPT_g_hNextParameter->u_ElementUnion.hEntryElement)==IPT_C_TRUE)?IPT_C_TRUE:IPT_C_FALSE;
 IPT_g_hNextParameter ++;

 return(ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_ActionValidated(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;

 IPT_g_hNextParameter = _hKeyWordElement+1;
 ucReturn = (IPT_fn_bIsValidated(IPT_g_hNextParameter->u_ElementUnion.hEntryElement)==IPT_C_TRUE)?IPT_C_TRUE:IPT_C_FALSE;

 IPT_g_hNextParameter ++;

 return(ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_ActionJustInvalidated(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;

 IPT_g_hNextParameter = _hKeyWordElement+1;
 ucReturn = (IPT_fn_bIsJustInvalidated(IPT_g_hNextParameter->u_ElementUnion.hEntryElement)==IPT_C_TRUE)?IPT_C_TRUE:IPT_C_FALSE;

 IPT_g_hNextParameter ++;

 return(ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_ActionInvalidated(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;

 IPT_g_hNextParameter = _hKeyWordElement+1;
 ucReturn = (IPT_fn_bIsInvalidated(IPT_g_hNextParameter->u_ElementUnion.hEntryElement)==IPT_C_TRUE)?IPT_C_TRUE:IPT_C_FALSE;

 IPT_g_hNextParameter ++;

 return(ucReturn);
}

/* 0x4301F0 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_Sequence(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
 unsigned char ucReturn = IPT_C_FALSE;
 unsigned long i;

 IPT_g_ulSequenceAnalyseNumber = 0;
 ucReturn = IPT_C_TRUE;

 IPT_g_hNextParameter = _hKeyWordElement+2;

 for (i=0;ucReturn&&i<(_hKeyWordElement+1)->u_ElementUnion.ulNumberOfSequence;i++)
 {
  ucReturn &= (IPT_fn_bIsKeyWordValid(IPT_g_hNextParameter)==IPT_C_TRUE)
              ?IPT_C_TRUE:IPT_C_FALSE;
 }

 return(ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_SequenceKey(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter = _hKeyWordElement + 1;

    ucReturn = (
                  (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf6DeviceType == IPT_E_KeyboardDeviceEvent)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf2State == IPT_E_Stopped)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].swDeviceValue == IPT_g_hNextParameter->u_ElementUnion.swKey)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter >= IPT_g_hNextParameter->ucMinCounterInput)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter <= IPT_g_hNextParameter->ucMaxCounterInput)
               ) ? IPT_C_TRUE : IPT_C_FALSE;

    IPT_g_hNextParameter++;
    IPT_g_ulSequenceAnalyseNumber++;

    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_SequenceKeyEnd(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char ucReturn = IPT_C_FALSE;

    IPT_g_hNextParameter = _hKeyWordElement + 1;

    ucReturn = (
                  (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf6DeviceType == IPT_E_KeyboardDeviceEvent)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf2State == IPT_E_Stopping)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].swDeviceValue == IPT_g_hNextParameter->u_ElementUnion.swKey)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter >= IPT_g_hNextParameter->ucMinCounterInput)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter <= IPT_g_hNextParameter->ucMaxCounterInput)
               ) ? IPT_C_TRUE : IPT_C_FALSE;

    IPT_g_hNextParameter++;
    IPT_g_ulSequenceAnalyseNumber++;

    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_SequencePad(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char ucReturn = IPT_C_FALSE;
    unsigned long ulPadNumber;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    IPT_g_hNextParameter++;

    ucReturn = (
                  (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf6DeviceType == ulPadNumber + IPT_E_Pad00DeviceEvent)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf2State == IPT_E_Stopped)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].swDeviceValue == IPT_g_hNextParameter->u_ElementUnion.swPadAction)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter >= IPT_g_hNextParameter->ucMinCounterInput)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter <= IPT_g_hNextParameter->ucMaxCounterInput)
               ) ? IPT_C_TRUE : IPT_C_FALSE;

    IPT_g_hNextParameter++;
    IPT_g_ulSequenceAnalyseNumber++;

    return (ucReturn);
}

unsigned char __cdecl IPT_fn_bIsKeyWordValid_SequencePadEnd(IPT_tdxHandleToKeyWordElement _hKeyWordElement)
{
    unsigned char ucReturn = IPT_C_FALSE;
    unsigned long ulPadNumber;

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    ulPadNumber = IPT_g_hNextParameter->u_ElementUnion.swPadNumber;
    IPT_g_hNextParameter++;

    ucReturn = (
                  (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf6DeviceType == ulPadNumber + IPT_E_Pad00DeviceEvent)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].bf2State == IPT_E_Stopping)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].swDeviceValue == IPT_g_hNextParameter->u_ElementUnion.swPadAction)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter >= IPT_g_hNextParameter->ucMinCounterInput)
                && (IPT_g_hInputStructure.hEventHistoric[IPT_g_ulSequenceAnalyseNumber].ucCounter <= IPT_g_hNextParameter->ucMaxCounterInput)
               ) ? IPT_C_TRUE : IPT_C_FALSE;

    IPT_g_hNextParameter++;
    IPT_g_ulSequenceAnalyseNumber++;

    return (ucReturn);
}

/* 0x00430460 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_MouseAxeValue(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    unsigned char ucReturn;
    INO_tdstDevice *hDevice;
    long lAxis, lMinValue, lMaxValue;
    float dfPosition = 0.0f, dfTest;   /* FIX(BUGS.md#42) */
    long lTest;
    INO_PC_tdstMouseState *p_stMouse;

    if (IPT_PC_g_bMouseEnabled == 0)
    {
        IPT_g_hNextParameter = _hKeyWordElement + 4;
        return IPT_C_FALSE;
    }

    hDevice = IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent];

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    lAxis = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;

    IPT_g_hNextParameter++;
    lMinValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMin;

    IPT_g_hNextParameter++;
    lMaxValue = IPT_g_hNextParameter->u_ElementUnion.swJoyValueMax;

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] == IPT_C_ActivateMouseDevice)
    {
        switch (lAxis)
        {
            case 0:
                p_stMouse = (INO_PC_tdstMouseState *)hDevice->m_p_stState;
                dfPosition = (float)p_stMouse->lRawX * (1.0f / 255.0f);
                break;
            case 1:
                p_stMouse = (INO_PC_tdstMouseState *)hDevice->m_p_stState;
                dfPosition = (float)p_stMouse->lRawY * (1.0f / 255.0f);
                break;
            case 2:
                p_stMouse = (INO_PC_tdstMouseState *)hDevice->m_p_stState;
                dfPosition = (float)p_stMouse->lRawZ * (1.0f / 255.0f);
                break;
        }
    }

    dfTest = dfPosition * IPT_KW_xJoyAxisScale;
    lTest = (long)dfTest;
    ucReturn = (lTest >= lMinValue && lTest <= lMaxValue) ? IPT_C_TRUE : IPT_C_FALSE;

    if (ucReturn == IPT_C_TRUE)
        g_h_ActualEntryInput->xAnalogicValue = dfTest;

    IPT_g_hNextParameter++;

    return ucReturn;
}

/* 0x00430540 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_MouseAxePosition(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    unsigned char ucReturn = IPT_C_FALSE;
    INO_tdstDevice *hDevice;
    long lAxis;
    float dfPosition = 0.0f;   /* FIX(BUGS.md#42) */
    INO_PC_tdstMouseState *p_stMouse;

    if (IPT_PC_g_bMouseEnabled == 0)
    {
        IPT_g_hNextParameter = _hKeyWordElement + 4;
        return IPT_C_FALSE;
    }

    hDevice = IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent];

    IPT_g_hNextParameter = _hKeyWordElement + 1;
    lAxis = IPT_g_hNextParameter->u_ElementUnion.swJoyAction;

    IPT_g_hNextParameter++;
    IPT_g_hNextParameter++;

    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] == IPT_C_ActivateMouseDevice)
    {
        switch (lAxis)
        {
            case 0:
                p_stMouse = (INO_PC_tdstMouseState *)hDevice->m_p_stState;
                dfPosition = p_stMouse->fPosX;
                if ((float)p_stMouse->lRawX * (1.0f / 255.0f) != MTH_C_ZERO)
                    ucReturn = IPT_C_TRUE;
                break;
            case 1:
                p_stMouse = (INO_PC_tdstMouseState *)hDevice->m_p_stState;
                dfPosition = p_stMouse->fPosY;
                if ((float)p_stMouse->lRawY * (1.0f / 255.0f) != MTH_C_ZERO)
                    ucReturn = IPT_C_TRUE;
                break;
        }
    }

    g_h_ActualEntryInput->xAnalogicValue = dfPosition * IPT_KW_xJoyAxisScale;

    IPT_g_hNextParameter++;

    return ucReturn;
}

/* 0x004305E0 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_MouseJustPressed(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    if (IPT_PC_g_bMouseEnabled == 0)
        IPT_g_hNextParameter = _hKeyWordElement + 2;
    return IPT_C_FALSE;
}

#define IPT_PC_M_ulMouseButtons(hDev)  (((INO_PC_tdstMouseState *)(hDev)->m_p_stState)->ulButtons)
#define IPT_PC_M_ulMousePrevButtons(hDev)                                              \
    (((INO_PC_tdstMouseRecord *)(hDev)->m_pvHistoric)                                    \
        [((hDev)->m_wHistoricHead + (hDev)->m_wHistoricSize - 1) % (hDev)->m_wHistoricSize].ulButtons)
#define IPT_PC_M_bMouseJustReleased(hDev, ulBit) \
    (!(IPT_PC_M_ulMouseButtons(hDev) & (ulBit)) && (IPT_PC_M_ulMousePrevButtons(hDev) & (ulBit)))
#define IPT_PC_M_bMouseCounterInRange(uwAction)                                      \
    (IPT_g_hInputStructure.p_ucPadAndJoyCounter[IPT_E_MouseDeviceEvent][uwAction] >= IPT_g_hNextParameter->ucMinCounterInput \
     && IPT_g_hInputStructure.p_ucPadAndJoyCounter[IPT_E_MouseDeviceEvent][uwAction] <= IPT_g_hNextParameter->ucMaxCounterInput)

/* 0x00430600 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_MouseJustReleased(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    long            bReturn = IPT_C_FALSE;
    INO_tdstDevice *hDev;
    unsigned short  uwAction;

    if (IPT_PC_g_bMouseEnabled == 0)
    {
        IPT_g_hNextParameter = _hKeyWordElement + 2;
        return IPT_C_FALSE;
    }
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent];
    IPT_g_hNextParameter = _hKeyWordElement + 1;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] == IPT_C_ActivateMouseDevice)
    {
        uwAction = IPT_g_hNextParameter->u_ElementUnion.swPadAction;
        switch (uwAction)
        {
            case 3: bReturn = IPT_PC_M_bMouseJustReleased(hDev, 1); break;
            case 4: bReturn = IPT_PC_M_bMouseJustReleased(hDev, 2); break;
            case 5: case 6: bReturn = IPT_C_FALSE; break;
            case 7: bReturn = IPT_PC_M_bMouseJustReleased(hDev, 1) || IPT_PC_M_bMouseJustReleased(hDev, 2); break;
            case 8: bReturn = IPT_PC_M_bMouseJustReleased(hDev, 1) && IPT_PC_M_bMouseJustReleased(hDev, 2); break;
        }
        bReturn = bReturn && IPT_PC_M_bMouseCounterInRange(uwAction);
    }
    IPT_g_hNextParameter++;
    return (unsigned char)(bReturn != 0);
}

/* 0x00430790 */
unsigned char __cdecl IPT_fn_bIsKeyWordValid_MousePressed(IPT_tdstKeyWordElement *_hKeyWordElement)
{
    long            bReturn = IPT_C_FALSE;
    INO_tdstDevice *hDev;
    unsigned short  uwAction;

    if (IPT_PC_g_bMouseEnabled == 0)
    {
        IPT_g_hNextParameter = _hKeyWordElement + 2;
        return IPT_C_FALSE;
    }
    hDev = IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent];
    IPT_g_hNextParameter = _hKeyWordElement + 1;
    if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] == IPT_C_ActivateMouseDevice)
    {
        uwAction = IPT_g_hNextParameter->u_ElementUnion.swPadAction;
        switch (uwAction)
        {
            case 3: bReturn = IPT_PC_M_ulMouseButtons(hDev) & 1; break;
            case 4: bReturn = IPT_PC_M_ulMouseButtons(hDev) & 2; break;
            case 5: bReturn = IPT_C_FALSE; break;
            case 6: bReturn = IPT_PC_M_ulMouseButtons(hDev) & 4; break;
            case 7: bReturn = (IPT_PC_M_ulMouseButtons(hDev) & 1) || (IPT_PC_M_ulMouseButtons(hDev) & 2); break;
            case 8: bReturn = (IPT_PC_M_ulMouseButtons(hDev) & 1) && (IPT_PC_M_ulMouseButtons(hDev) & 2); break;
        }
        bReturn = bReturn && IPT_PC_M_bMouseCounterInRange(uwAction);
    }
    IPT_g_hNextParameter++;
    return (unsigned char)(bReturn == IPT_C_TRUE);
}

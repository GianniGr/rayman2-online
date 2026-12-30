#include <stdint.h>

#define D_IPT_Input_VariableDefine
#include "IPT/IPT.h"
#undef D_IPT_Input_VariableDefine
#include "IPT/Specif/PC_Kwan.h"
#include "IPT/Specif/PC_Main.h"
#include "IPT/Specif/PC_Anal.h"
#include "IPT/IPT_Scpt.h"
#include "IPT/ErrIPT.h"
#include "INO/INO.h"
#include "INO/Specif/PC_INO.h"
#include "IPT/IPT_KDef.h"
#include "ERM/CpaError.h"
#include "MMG/CpaMmg.h"
#include "IPT/MemIPT.h"
#include "MTH/MTH_def.h"

unsigned char g_ucIPTModuleId = 0xFF; /* 0x004A0CFC */

struct IPT_tdstConvertValue_ IPT_g_ConvertAZERTYtoQWERTY[] =   /* 0x004A0D00 */
{
    16, 30,
    17, 44,
    30, 16,
    39, 51,
    44, 17,
    50, 39,
    51, 50,
    -1, -1
};

struct IPT_tdstScriptValue_ IPT_g_hScriptKeyValue[] =          /* 0x004A0D20 */
{
    41, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16, 17, 18, 19, 20, 21, 22,
    23, 24, 25, 26, 27, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 43, 86, 44, 45,
    46, 47, 48, 49, 50, 51, 52, 53, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 87, 88,
    183, 70, 105, 57, 1, 15, 58, 42, 54, 29, 157, 56, 184, 28, 14, 210, 211, 199, 207, 201,
    209, 200, 208, 203, 205, 197, 181, 55, 74, 78, 83, 82, 79, 80, 81, 75, 76, 77, 71, 72,
    73, 156, -1
};

struct IPT_tdstScriptValue_ IPT_g_hScriptPadValue[] =          /* 0x004A0DF0 */
{
    IPT_E_PadUp, IPT_E_PadDown, IPT_E_PadLeft, IPT_E_PadRight,
    IPT_E_JoyXValue, IPT_E_JoyYValue, IPT_E_JoyZValue, IPT_E_JoyRValue, IPT_E_JoyUValue, IPT_E_JoyVValue,
    IPT_E_PadButton0, IPT_E_PadButton1, IPT_E_PadButton2, IPT_E_PadButton3,
    IPT_E_PadButton4, IPT_E_PadButton5, IPT_E_PadButton6, IPT_E_PadButton7,
    IPT_E_PadButton8, IPT_E_PadButton9, IPT_E_PadButton10, IPT_E_PadButton11,
    IPT_E_PadButton12, IPT_E_PadButton13, IPT_E_PadButton14, IPT_E_PadButton15,
    IPT_E_PadButton16, IPT_E_PadButton17, IPT_E_PadButton18, IPT_E_PadButton19,
    IPT_E_PadButton20, IPT_E_PadButton21, IPT_E_PadButton22, IPT_E_PadButton23,
    IPT_E_PadButton24, IPT_E_PadButton25, IPT_E_PadButton26, IPT_E_PadButton27,
    IPT_E_PadButton28, IPT_E_PadButton29, IPT_E_PadButton30, IPT_E_PadButton31,
    IPT_E_JoyButton0, IPT_E_JoyButton1, IPT_E_JoyButton2, IPT_E_JoyButton3,
    IPT_E_JoyButton4, IPT_E_JoyButton5, IPT_E_JoyButton6, IPT_E_JoyButton7,
    IPT_E_JoyButton8, IPT_E_JoyButton9, IPT_E_JoyButton10, IPT_E_JoyButton11,
    IPT_E_JoyButton12, IPT_E_JoyButton13, IPT_E_JoyButton14, IPT_E_JoyButton15,
    IPT_E_JoyButton16, IPT_E_JoyButton17, IPT_E_JoyButton18, IPT_E_JoyButton19,
    IPT_E_JoyButton20, IPT_E_JoyButton21, IPT_E_JoyButton22, IPT_E_JoyButton23,
    IPT_E_JoyButton24, IPT_E_JoyButton25, IPT_E_JoyButton26, IPT_E_JoyButton27,
    IPT_E_JoyButton28, IPT_E_JoyButton29, IPT_E_JoyButton30, IPT_E_JoyButton31,
    0, 1, 2, 3, 4, 5, 6, 7, 8,
    -1
};

unsigned long IPT_g_ulPadAndJoyButtonFlag[] =                   /* 0x004A0E98 */
{
    0x00000001, 0x00000002, 0x00000040, 0x00000080, 0x00000010, 0x00000020, 0x00000004, 0x00000008,
    0x00000100, 0x00000200, 0x00000400, 0x00000800, 0x00001000, 0x00002000, 0x00004000, 0x00008000,
    0x00010000, 0x00020000, 0x00040000, 0x00080000, 0x00100000, 0x00200000, 0x00400000, 0x00800000,
    0x01000000, 0x02000000, 0x04000000, 0x08000000, 0x10000000, 0x20000000, 0x40000000, 0x80000000
};

IPT_tdfn_bIsKeyWordValid *IPT_p_fn_bIsKeyWordValid[38] =
{
    /* 0x004A0F18 */
    NULL,

    IPT_fn_bIsKeyWordValid_And,                       /* 0x0042EB50 */
    IPT_fn_bIsKeyWordValid_Or,                        /* 0x0042EBA0 */
    IPT_fn_bIsKeyWordValid_Not,                       /* 0x0042EBF0 */

    IPT_fn_bIsKeyWordValid_KeyJustPressed,            /* 0x0042EC10 */
    IPT_fn_bIsKeyWordValid_KeyJustReleased,           /* 0x0042EC80 */
    IPT_fn_bIsKeyWordValid_KeyPressed,                /* 0x0042ECE0 */
    IPT_fn_bIsKeyWordValid_KeyReleased,               /* 0x0042ED50 */

    IPT_fn_bIsKeyWordValid_ActionJustValidated,       /* 0x00430130 */
    IPT_fn_bIsKeyWordValid_ActionJustInvalidated,     /* 0x00430190 */
    IPT_fn_bIsKeyWordValid_ActionValidated,           /* 0x00430160 */
    IPT_fn_bIsKeyWordValid_ActionInvalidated,         /* 0x004301C0 */

    IPT_fn_bIsKeyWordValid_PadJustPressed,            /* 0x0042EDB0 */
    IPT_fn_bIsKeyWordValid_PadJustReleased,           /* 0x0042EEB0 */
    IPT_fn_bIsKeyWordValid_PadPressed,                /* 0x0042EFE0 */
    IPT_fn_bIsKeyWordValid_PadReleased,               /* 0x0042F120 */

    IPT_fn_bIsKeyWordValid_JoystickAxeValue,          /* 0x0042F270 */
    IPT_fn_bIsKeyWordValid_JoystickAngularValue,      /* 0x0042F390 */
    IPT_fn_bIsKeyWordValid_JoystickTrueNormValue,     /* 0x0042F590 */
    IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue,/* 0x0042F750 */
    IPT_fn_bIsKeyWordValid_JoystickJustPressed,       /* 0x0042F9A0 */
    IPT_fn_bIsKeyWordValid_JoystickJustReleased,      /* 0x0042FA60 */
    IPT_fn_bIsKeyWordValid_JoystickPressed,           /* 0x0042FB00 */
    IPT_fn_bIsKeyWordValid_JoystickReleased,          /* 0x0042FBB0 */

    IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed,  /* 0x0042FC40 */
    IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased, /* 0x0042FD50 */
    IPT_fn_bIsKeyWordValid_JoystickOrPadPressed,      /* 0x0042FE80 */
    IPT_fn_bIsKeyWordValid_JoystickOrPadReleased,     /* 0x0042FFD0 */

    IPT_fn_bIsKeyWordValid_MouseAxeValue,             /* 0x00430460 */
    IPT_fn_bIsKeyWordValid_MouseAxePosition,          /* 0x00430540 */
    IPT_fn_bIsKeyWordValid_MouseJustPressed,          /* 0x004305E0 */
    IPT_fn_bIsKeyWordValid_MouseJustReleased,         /* 0x00430600 */
    IPT_fn_bIsKeyWordValid_MousePressed,              /* 0x00430790 */

    IPT_fn_bIsKeyWordValid_Sequence,                  /* 0x004301F0 */
    IPT_fn_bIsKeyWordValid_SequenceKey,               /* 0x00430240 */
    IPT_fn_bIsKeyWordValid_SequenceKeyEnd,            /* 0x004302C0 */
    IPT_fn_bIsKeyWordValid_SequencePad,               /* 0x00430340 */
    IPT_fn_bIsKeyWordValid_SequencePadEnd             /* 0x004303D0 */
};

#include "IPT/IPT_Def.h"

#define IPT_PC_ulMemSizeStash LST2_M_DynamicGetNumberOfElements(&IPT_g_hInputStructure.hEntryElement)

/* 0x0042DE50 */
void __cdecl IPT_fn_vFirstInitInput(void)
{
    Erm_M_InitErrMsg(IPT);
    Mmg_M_InitMmg(IPT);
    Mmg_fn_cCheckAlignmentValidity();
}

/* 0x0042DE80 */
void __cdecl IPT_fn_vInitMemory(unsigned long _ulMemSize)
{
    IPT_PC_ulMemSizeStash = _ulMemSize;
    Mmg_M_InitSpecificBlock(IPT,E_ucIPTMemoryBlock,_ulMemSize, C_ulDefaultMaxNbStaticMalloc, 4, C_BlockWithoutFreeFlag | C_Check_AlignementFlag | C_Check_OverflowFlag);
}
#include "GLI/Memory.h"

/* 0x0042DEC0 */
void __cdecl IPT_PC_fn_vInitInputDevices(short sHistoricSize, HINSTANCE hInstance, HWND hWindow, long lParam)
{
    void *pBuffer;
    INO_tdstDevice *pDevice;
    struct stDevice **pPadSlot;
    short swNbPads;
    int iPad;
    unsigned long ulBufferSize;

    IPT_g_hInputStructure.sEventHistoricSize = sHistoricSize;
    ulBufferSize = (unsigned long)((int)sHistoricSize * 6);
    pBuffer = TMP_fnp_vMalloc(ulBufferSize);
    IPT_g_hInputStructure.hEventHistoric = (IPT_tdstHistoricElement *)pBuffer;
    memset(pBuffer, 0, ulBufferSize);

    memset(IPT_g_hInputStructure.p_ucKeyboardCounter, 0, sizeof(IPT_g_hInputStructure.p_ucKeyboardCounter));
    memset(IPT_g_hInputStructure.p_ucPadAndJoyCounter, 0, sizeof(IPT_g_hInputStructure.p_ucPadAndJoyCounter));
    memset(IPT_g_hInputStructure.a_ucMouseButtonsCounter, 0, sizeof(IPT_g_hInputStructure.a_ucMouseButtonsCounter));
    IPT_g_hInputStructure.ucOnePadActivate = 0;
    memset(IPT_g_hInputStructure.p_ucValideAndActiveDevice, 0, sizeof(IPT_g_hInputStructure.p_ucValideAndActiveDevice));

    if ((short)INO_fn_wInit(hInstance, hWindow) != 0)
    {
        pDevice = INO_fn_hCreateDevice(INO_C_uwKeyboard, 2);
        if (pDevice != NULL)
        {
            IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent] = pDevice;
            IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_KeyboardDeviceEvent] = IPT_C_ValideDevice;
            IPT_g_hInputStructure.ucKeyboardType = (unsigned char)(INO_PC_M_pKeyboardCaps(pDevice)->wIsAzerty ? 1 : 2);   /* 0x42DF8D */
        }
        IPT_g_hInputStructure.ucOnePadActivate = IPT_C_ValideDevice;

        iPad = 0;
        swNbPads = INO_fn_wGetNbDevices(INO_C_uwJoystick);
        if (0 < swNbPads)
        {
            pPadSlot = &IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent];
            do
            {
                pDevice = INO_fn_hCreateDevice(INO_C_uwJoystick, 2);
                if (pDevice != NULL)
                {
                    if (INO_M_bIsConnected(pDevice))   /* 0x42DFD0 */
                    {
                        *pPadSlot = pDevice;
                        IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_Pad00DeviceEvent + iPad] = IPT_C_ValideDevice;
                    }
                    else
                    {
                        INO_fn_wReleaseDevice(pDevice);
                    }
                }
                iPad = iPad + 1;
                pPadSlot = pPadSlot + 1;
                swNbPads = INO_fn_wGetNbDevices(INO_C_uwJoystick);
            } while (iPad < (int)swNbPads);
        }
        IPT_PC_fn_vCreateMouseDevice(lParam);
    }
}

/* 0x0042E010 */
void IPT_fn_vDesinitInput(void)
{
    long i;

    for (i = 0; i < IPT_E_NumberOfDeviceEvent; i++)
        INO_fn_wInvalidateHandle(&IPT_g_hInputStructure.a_hINODevice[i]);
    INO_fn_vRelease();
}

void IPT_fn_vDesinitInputWhenLoadSnapshot()
{
    long i;

    for (i = 0; i < IPT_E_NumberOfDeviceEvent; i++)
        INO_fn_wInvalidateHandle(&IPT_g_hInputStructure.a_hINODevice[i]);
    INO_fn_vRelease();
}

/* 0x0042E040 */
void __cdecl IPT_PC_fn_vCreateMouseDevice(long _lParam)
{
    INO_tdhDevice hDevice;

    if (IPT_PC_g_bMouseEnabled != 0 && IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent] == (void *)0)
    {
        hDevice = INO_PC_hCreateMouseDevice(2);
        if (hDevice != (INO_tdhDevice)0 && INO_M_bIsConnected(hDevice))
        {
            IPT_g_hInputStructure.a_hINODevice[IPT_E_MouseDeviceEvent] = hDevice;
            IPT_g_hInputStructure.p_ucValideAndActiveDevice[IPT_E_MouseDeviceEvent] = IPT_C_ValideDevice;
            ((INO_PC_tdstMouseState *)hDevice->m_p_stState)->p_fnInitMouseState = INO_PC_wInitMouseState;
            ((INO_PC_tdstMouseState *)hDevice->m_p_stState)->p_fnInitMouseState(hDevice, (short)_lParam);
        }
    }
}

void __cdecl IPT_fn_vResetInputEntry(void)
{
    unsigned long i;

    for (i = 0; i < IPT_g_hInputStructure.ulNumberOfEntryElement; i++)
    {
        IPT_g_hInputStructure.d_stEntryElementArray[i].lState = -2;
    }
}

/* 0x0042E0C0 */
IPT_tdstEntryElement *__cdecl IPT_PC_fn_p_stFindEntryByName(char *szName)
{
    IPT_tdstEntryElement *hFound;
    unsigned long         ulI;

    hFound = NULL;
    for (ulI = 0; ulI < IPT_g_hInputStructure.ulNumberOfEntryElement; ulI++)
    {
        if (IPT_g_hInputStructure.d_stEntryElementArray[ulI].p_szEntryName != NULL
            && _stricmp(IPT_g_hInputStructure.d_stEntryElementArray[ulI].p_szEntryName, szName) == 0)
        {
            hFound = &IPT_g_hInputStructure.d_stEntryElementArray[ulI];
        }
    }
    return hFound;
}

/* 0x0042E110 */
char *__cdecl IPT_fn_szGetEntryActionName(IPT_tdxHandleToEntryElement _hEntryElement)
{
    if (_hEntryElement != (IPT_tdstEntryElement *)0)
        return _hEntryElement->p_szEntryName;
    return (char *)0;
}

/* 0x0042E120 */
void __cdecl IPT_fn_vActivateAllEntryElements(void)
{
	IPT_tdxHandleToEntryElement hEntryElement ;
	unsigned long ulI ;

	for ( ulI = 0 , hEntryElement = IPT_g_hInputStructure.d_stEntryElementArray ; ulI < IPT_g_hInputStructure.ulNumberOfEntryElement ; ulI++ , hEntryElement++ )
	{
		IPT_fn_vActivateEntryElement ( hEntryElement ) ;
	}
}

/* 0x0042E150 */
void __cdecl IPT_PC_fn_vDesactivateAllEntryElements(void)
{
    IPT_tdstEntryElement *hEntryElement;
    unsigned long         ulI;

    for (ulI = 0, hEntryElement = IPT_g_hInputStructure.d_stEntryElementArray;
         ulI < IPT_g_hInputStructure.ulNumberOfEntryElement;
         ulI++, hEntryElement++)
    {
        IPT_fn_vDesactivateEntryElement(hEntryElement);
    }
}

/* 0x0042E180 */
void __cdecl IPT_fn_vActivateEntryElement(IPT_tdxHandleToEntryElement _hEntryElement)
{
    if (_hEntryElement != NULL)
    {
        _hEntryElement->bIsActivate = IPT_C_TRUE;
        _hEntryElement->lState = -2;
    }
}

/* 0x0042E1A0 */
void __cdecl IPT_fn_vDesactivateEntryElement(IPT_tdxHandleToEntryElement _hEntryElement)
{
    if (_hEntryElement != NULL)
    {
        _hEntryElement->bIsActivate = IPT_C_FALSE;
        _hEntryElement->lState = -2;
    }
}

/* 0x0042E1C0 */
ACP_tdxBool __cdecl IPT_fn_bAJoypadConnected(void)
{
    const unsigned char *a_ucValideAndActiveDevice = IPT_g_hInputStructure.p_ucValideAndActiveDevice;
    unsigned char        ucConnected = 0;
    unsigned int         uId         = IPT_E_Pad00DeviceEvent;

    do {
        if (a_ucValideAndActiveDevice[uId] == IPT_C_JoyKeywordDeviceActive)
            ucConnected = 1;
        uId++;
    } while (uId <= IPT_E_Pad15DeviceEvent);

    return ucConnected;
}

/* 0x0042E1E0 */
void IPT_fn_vDesactiveJoystickAndPadControl(void)
{
	unsigned long i;
	for (i=IPT_E_Pad00DeviceEvent;i<=IPT_E_Pad15DeviceEvent;i++)
	{
		if (  IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]==IPT_C_ActivatePadDevice
			||IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]==IPT_C_ActivateJoystickDevice)
		{
			IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]=IPT_C_ValideDevice;
			INO_fn_wDeactivateDevice((INO_tdhDevice)IPT_g_hInputStructure.a_hINODevice[i]);
		}
	}
}

/* 0x0042E220 */
void IPT_fn_vActiveJoystickControl(void)
{
	unsigned long i;
	for (i=IPT_E_Pad00DeviceEvent;i<=IPT_E_Pad15DeviceEvent;i++)
	{
		if (IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]==IPT_C_ValideDevice)
		{
			IPT_g_hInputStructure.p_ucValideAndActiveDevice[i]=IPT_C_ActivateJoystickDevice;
			INO_fn_wActivateDevice((INO_tdhDevice)IPT_g_hInputStructure.a_hINODevice[i]);
		}
	}
}

/* 0x0042E260 */
IPT_tdxHandleToEntryElement __cdecl IPT_fn_hSearchElementInOptionWithKeyWord(signed short _swEntryType, signed short swPadNumber, signed short _swKeyValue)
{
	unsigned long i;
	IPT_tdxHandleToEntryElement hEntryElement;
	IPT_tdxHandleToEntryElement hAction = NULL;
	IPT_tdxHandleToKeyWordElement hNextElement;

	for (i=0;i<IPT_g_hInputStructure.ulNumberOfEntryElement;i++)
	{
		hEntryElement = &IPT_g_hInputStructure.d_stEntryElementArray[i];
		if (hEntryElement->p_szEntryName!=NULL)
		{
			if (_swEntryType==IPT_E_KeyWord_KeyPressed)
			{
				hNextElement = &hEntryElement->d_stKeyWordElementArray[0];
				if (hNextElement->u_ElementUnion.swKeyWord==IPT_E_KeyWord_KeyPressed)
				{
					hNextElement = &hEntryElement->d_stKeyWordElementArray[1];
					if (hNextElement->u_ElementUnion.swKey==_swKeyValue)
						hAction = hEntryElement;
				}
			}
			else if (_swEntryType==IPT_E_KeyWord_JoystickOrPadPressed)
			{
				hNextElement = &hEntryElement->d_stKeyWordElementArray[0];
				if (hNextElement->u_ElementUnion.swKeyWord==IPT_E_KeyWord_JoystickOrPadPressed)
				{
					hNextElement = &hEntryElement->d_stKeyWordElementArray[1];
					if (hNextElement->u_ElementUnion.swPadNumber==swPadNumber)
					{
						hNextElement = &hEntryElement->d_stKeyWordElementArray[2];
						if (hNextElement->u_ElementUnion.swKey==_swKeyValue)
							hAction = hEntryElement;
					}
				}
			}
		}
	}
	return(hAction);
}

/* 0x0042E2D0 */
unsigned char __cdecl IPT_fn_bModifyIPTAction(IPT_tdxHandleToEntryElement _hElementToChange,
                                              IPT_tdxHandleToEntryElement _hReplacingElement)
{
    long lI;

    for (lI = 0; lI < (long)_hElementToChange->ulNumberOfKeyWordElement; lI++)
        if (_hElementToChange->d_stKeyWordElementArray[lI].u_ElementUnion.swKeyWord == IPT_E_KeyWord_ActionValidated)
        {
            _hElementToChange->d_stKeyWordElementArray[lI + 1].u_ElementUnion.hEntryElement = _hReplacingElement;
            return IPT_C_TRUE;
        }
    return IPT_C_FALSE;
}

/* 0x0042E310 */
unsigned char __cdecl IPT_fn_bChangeIPTValue(IPT_tdxHandleToEntryElement _hElement, unsigned char ucWhichTest)
{
    signed short swPadNumber;
    unsigned char ucReturn = IPT_C_FALSE;
    unsigned long i;
    unsigned char bFlag = FALSE;
    INO_tdstDevice *hDevice;
    INO_tdstDevice *hKeyboardDevice;

    IPT_tdxHandleToEntryElement hExchangeEntry;
    IPT_tdxHandleToKeyWordElement hExchangeNextElement;
    IPT_tdxHandleToKeyWordElement hNextElement;

    hNextElement = &_hElement->d_stKeyWordElementArray[0];
    hKeyboardDevice = IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];   /* 0x42E317 */
    if (hNextElement->u_ElementUnion.swKeyWord == IPT_E_KeyWord_KeyPressed)
    {
        hNextElement++;
        for (i = 0; IPT_g_hScriptKeyValue[i].swKeyValue != -1 && !INO_PC_M_bKeyJustPressed(INO_PC_M_pKeyboardState(hKeyboardDevice), IPT_g_hScriptKeyValue[i].swKeyValue); i++);
        if (IPT_g_hScriptKeyValue[i].swKeyValue != -1
            && IPT_fn_p_szGetNameOfKeyName(IPT_g_hScriptKeyValue[i].swKeyValue, 0) != NULL)
        {
            hExchangeEntry = IPT_fn_hSearchElementInOptionWithKeyWord(IPT_E_KeyWord_KeyPressed, 0, IPT_g_hScriptKeyValue[i].swKeyValue);
            if (ucWhichTest == IPT_C_Duplicate)
                bFlag = TRUE;
            else if (ucWhichTest == IPT_C_NoDuplicate)
            {
                if (hExchangeEntry == NULL || hExchangeEntry == _hElement)
                    bFlag = TRUE;
            }
            else if (ucWhichTest == IPT_C_Exchange)
            {
                bFlag = TRUE;
                if (hExchangeEntry != NULL && hExchangeEntry != _hElement)
                {
                    hExchangeNextElement = &hExchangeEntry->d_stKeyWordElementArray[1];
                    hExchangeNextElement->u_ElementUnion.swKey = hNextElement->u_ElementUnion.swKey;
                }
            }
            if (bFlag)
            {
                hNextElement->u_ElementUnion.swKey = IPT_g_hScriptKeyValue[i].swKeyValue;
                ucReturn = IPT_C_TRUE;
            }
        }
    }
    else if (hNextElement->u_ElementUnion.swKeyWord == IPT_E_KeyWord_JoystickOrPadPressed)
    {
        hNextElement++;
        swPadNumber = hNextElement->u_ElementUnion.swPadNumber;
        hNextElement++;
        hDevice = IPT_g_hInputStructure.a_hINODevice[IPT_E_Pad00DeviceEvent+swPadNumber];
        for (i = IPT_E_PadFirstButton; i <= IPT_E_PadLastButton && !INO_PC_M_bJoystickButtonJustPressed(hDevice, IPT_g_ulPadAndJoyButtonFlag[i - IPT_E_PadFirstButton]); i++);
        if (i <= IPT_E_PadLastButton)
        {
            hExchangeEntry = IPT_fn_hSearchElementInOptionWithKeyWord(IPT_E_KeyWord_JoystickOrPadPressed, swPadNumber, IPT_g_hScriptPadValue[i].swKeyValue);
            if (ucWhichTest == IPT_C_Duplicate)
                bFlag = TRUE;
            else if (ucWhichTest == IPT_C_NoDuplicate)
            {
                if (hExchangeEntry == NULL || hExchangeEntry == _hElement)
                    bFlag = TRUE;
            }
            else if (ucWhichTest == IPT_C_Exchange)
            {
                bFlag = TRUE;
                if (hExchangeEntry != NULL && hExchangeEntry != _hElement)
                {
                    hExchangeNextElement = &hExchangeEntry->d_stKeyWordElementArray[2];
                    hExchangeNextElement->u_ElementUnion.swKey = hNextElement->u_ElementUnion.swKey;
                }
            }
            if (bFlag)
            {
                hNextElement->u_ElementUnion.swKey = IPT_g_hScriptPadValue[i].swKeyValue;
                ucReturn = IPT_C_TRUE;
            }
        }
    }

    return (ucReturn);
}

/* 0x0042E540 */
char *__cdecl IPT_fn_szGetStringOf(IPT_tdxHandleToEntryElement hEntry)
{
    IPT_tdstKeyWordElement *p_stKeyWord;
    unsigned short          uwType;
    unsigned char           ucSelector;

    p_stKeyWord = hEntry->d_stKeyWordElementArray;
    uwType = (unsigned short)p_stKeyWord->u_ElementUnion.swKeyWord;
    if (uwType == (unsigned short)IPT_E_KeyWord_KeyPressed)
    {
        ucSelector = IPT_g_hInputStructure.ucKeyboardType;
        p_stKeyWord++;
        if (ucSelector == 1)
            return IPT_fn_p_szGetNameOfKeyName((unsigned short)p_stKeyWord->u_ElementUnion.swKey, 0);
        return IPT_fn_p_szGetNameOfKeyName((unsigned short)p_stKeyWord->u_ElementUnion.swKey, 1);
    }
    if (uwType == (unsigned short)IPT_E_KeyWord_JoystickOrPadPressed)
        return IPT_fn_p_szGetNameOfKeyName((unsigned short)(p_stKeyWord[2].u_ElementUnion.swKey | 0x8000), 0);
    return (char *)p_stKeyWord;
}

/* 0x0042E5A0 */
char *__cdecl IPT_fn_p_szGetNameOfKeyName(unsigned short uwKeyCode, unsigned char ucFrenchOrAmerican)
{
    long  i;
    char *p_szName = NULL;

    for (i = 0; IPT_gd_hKeyAndPadDefine[i].uwBasedKey != 0xffff && uwKeyCode != IPT_gd_hKeyAndPadDefine[i].uwBasedKey; i++);
    if (IPT_gd_hKeyAndPadDefine[i].uwBasedKey != 0xffff)
    {
        if (ucFrenchOrAmerican == 0)
            p_szName = IPT_gd_hKeyAndPadDefine[i].p_szFrenchKey;
        else if (ucFrenchOrAmerican == 1)
            p_szName = IPT_gd_hKeyAndPadDefine[i].p_szAmericanKey;
    }
    return p_szName;
}

/* 0x0042E600 */
unsigned char __cdecl IPT_fn_bAKeyJustPressed(void)
{
    INO_tdstDevice          *pDevice;
    IPT_tdxHandleToScriptValue hKeyList;
    IPT_tdstKeyAndPadDefine *hDefine;

    hKeyList = IPT_g_hScriptKeyValue;
    pDevice  = IPT_g_hInputStructure.a_hINODevice[IPT_E_KeyboardDeviceEvent];
    for (; hKeyList->swKeyValue != -1; hKeyList++)
    {
        if (INO_PC_M_bKeyJustPressed(INO_PC_M_pKeyboardState(pDevice), hKeyList->swKeyValue))
        {
            for (hDefine = IPT_gd_hKeyAndPadDefine; hDefine->uwBasedKey != 0xffff; hDefine++)
            {
                if ((unsigned short)hKeyList->swKeyValue == hDefine->uwBasedKey)
                    return IPT_C_TRUE;
            }
        }
    }
    return IPT_C_FALSE;
}

/* 0x0042E690 */
ACP_tdxBool __cdecl IPT_fn_bAButtonPadJustPressed(void)
{
    long            i;
    long            j;
    INO_tdstDevice *pDevice;

    if (IPT_g_hInputStructure.ucOnePadActivate == IPT_C_ActivateDevice)
    {
        for (i = IPT_E_Pad00DeviceEvent; i < IPT_E_NumberOfDeviceEvent; i++)
        {
            pDevice = IPT_g_hInputStructure.a_hINODevice[i];
            for (j = IPT_E_PadFirstButton; j <= IPT_E_PadLastButton; j++)
            {

                /* FIX(BUGS.md#15) */
                /* the button counter selects the flag, as in the original engine; the device slot
                   indexed up to 8 entries before the table */
                if (INO_PC_M_bJoystickButtonJustPressed(pDevice, IPT_g_ulPadAndJoyButtonFlag[j - IPT_E_PadFirstButton]))
                    return IPT_C_TRUE;
            }
        }
    }
    return IPT_C_FALSE;
}

#include "AI/GSParam.h"
#include "AI/ProtFild.h"

#include "acp_base.h"
#include "IPT/IPT_Str.h"
#include <stddef.h>
#ifdef ACP_PC_RETAIL_LAYOUT
typedef char IPT_ct_assert_HistoricElement_size[(sizeof(IPT_tdstHistoricElement) == 6) ? 1 : -1];
typedef char IPT_ct_assert_KeyWordElement_size[(sizeof(IPT_tdstKeyWordElement) == 8) ? 1 : -1];
typedef char IPT_ct_assert_EntryElement_size[(sizeof(IPT_tdstEntryElement) == 0x18) ? 1 : -1];
typedef char IPT_ct_assert_lState_off[(offsetof(IPT_tdstEntryElement, lState) == 0x0C) ? 1 : -1];
typedef char IPT_ct_assert_xAnalog_off[(offsetof(IPT_tdstEntryElement, xAnalogicValue) == 0x10) ? 1 : -1];
typedef char IPT_ct_assert_Input_KeyboardType[(offsetof(IPT_tdstInput, ucKeyboardType) == 0x6DE) ? 1 : -1];
typedef char IPT_ct_assert_Input_EventHistoric[(offsetof(IPT_tdstInput, hEventHistoric) == 0x718) ? 1 : -1];
typedef char IPT_ct_assert_Input_size[(sizeof(IPT_tdstInput) == 0xB20) ? 1 : -1];
#endif

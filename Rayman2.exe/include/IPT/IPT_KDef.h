#if !defined(__IPT_KDef_H__)
#define __IPT_KDef_H__

/* 0x004A0F18 */
enum IPT_E_KeyWord_
{
 IPT_E_KeyWord_And = ((signed short)0xf001),
 IPT_E_KeyWord_Or,
 IPT_E_KeyWord_Not,
 IPT_E_KeyWord_KeyJustPressed,
 IPT_E_KeyWord_KeyJustReleased,
 IPT_E_KeyWord_KeyPressed,
 IPT_E_KeyWord_KeyReleased,
 IPT_E_KeyWord_ActionJustValidated,
 IPT_E_KeyWord_ActionJustInvalidated,
 IPT_E_KeyWord_ActionValidated,
 IPT_E_KeyWord_ActionInvalidated,
 IPT_E_KeyWord_PadJustPressed,
 IPT_E_KeyWord_PadJustReleased,
 IPT_E_KeyWord_PadPressed,
 IPT_E_KeyWord_PadReleased,
 IPT_E_KeyWord_JoystickAxeValue,
 IPT_E_KeyWord_JoystickAngularValue,       /* 0x0042F390 */
 IPT_E_KeyWord_JoystickTrueNormValue,      /* 0x0042F590 */
 IPT_E_KeyWord_JoystickCorrectedNormValue, /* 0x0042F750 */
 IPT_E_KeyWord_JoystickJustPressed,
 IPT_E_KeyWord_JoystickJustReleased,
 IPT_E_KeyWord_JoystickPressed,
 IPT_E_KeyWord_JoystickReleased,
 IPT_E_KeyWord_JoystickOrPadJustPressed,
 IPT_E_KeyWord_JoystickOrPadJustReleased,
 IPT_E_KeyWord_JoystickOrPadPressed,
 IPT_E_KeyWord_JoystickOrPadReleased,
 IPT_E_KeyWord_MouseAxeValue,              /* 0x00430460 */
 IPT_E_KeyWord_MouseAxePosition,           /* 0x00430540 */
 IPT_E_KeyWord_MouseJustPressed,           /* 0x004305E0 */
 IPT_E_KeyWord_MouseJustReleased,          /* 0x00430600 */
 IPT_E_KeyWord_MousePressed,               /* 0x00430790 */
 IPT_E_KeyWord_Sequence,
 IPT_E_KeyWord_SequenceKey,
 IPT_E_KeyWord_SequenceKeyEnd,
 IPT_E_KeyWord_SequencePad,
 IPT_E_KeyWord_SequencePadEnd,
 IPT_E_NumberOfKeyWord
};

enum IPT_E_DeviceEvent_
{
 IPT_E_FirstDeviceEvent    = (0x01),
 IPT_E_KeyboardDeviceEvent = IPT_E_FirstDeviceEvent,
 IPT_E_Pad00DeviceEvent,
 IPT_E_Pad01DeviceEvent,
 IPT_E_Pad02DeviceEvent,
 IPT_E_Pad03DeviceEvent,
 IPT_E_Pad04DeviceEvent,
 IPT_E_Pad05DeviceEvent,
 IPT_E_Pad06DeviceEvent,
 IPT_E_Pad07DeviceEvent,
 IPT_E_Pad08DeviceEvent,
 IPT_E_Pad09DeviceEvent,
 IPT_E_Pad10DeviceEvent,
 IPT_E_Pad11DeviceEvent,
 IPT_E_Pad12DeviceEvent,
 IPT_E_Pad13DeviceEvent,
 IPT_E_Pad14DeviceEvent,
 IPT_E_Pad15DeviceEvent,
 IPT_E_MouseDeviceEvent,
 IPT_E_NumberOfDeviceEvent
};

enum IPT_E_PadEvent_
{
 IPT_E_FirstPadAction = 0x00,
 IPT_E_PadUp          = IPT_E_FirstPadAction,
 IPT_E_PadDown,
 IPT_E_PadLeft,
 IPT_E_PadRight,
 IPT_E_JoyXValue,
 IPT_E_JoyYValue,
 IPT_E_JoyZValue,
 IPT_E_JoyRValue,
 IPT_E_JoyUValue,
 IPT_E_JoyVValue,
 IPT_E_PadFirstButton,
 IPT_E_PadButton0     = IPT_E_PadFirstButton,
 IPT_E_PadButton1,
 IPT_E_PadButton2,
 IPT_E_PadButton3,
 IPT_E_PadButton4,
 IPT_E_PadButton5,
 IPT_E_PadButton6,
 IPT_E_PadButton7,
 IPT_E_PadButton8,
 IPT_E_PadButton9,
 IPT_E_PadButton10,
 IPT_E_PadButton11,
 IPT_E_PadButton12,
 IPT_E_PadButton13,
 IPT_E_PadButton14,
 IPT_E_PadButton15,
 IPT_E_PadButton16,
 IPT_E_PadButton17,
 IPT_E_PadButton18,
 IPT_E_PadButton19,
 IPT_E_PadButton20,
 IPT_E_PadButton21,
 IPT_E_PadButton22,
 IPT_E_PadButton23,
 IPT_E_PadButton24,
 IPT_E_PadButton25,
 IPT_E_PadButton26,
 IPT_E_PadButton27,
 IPT_E_PadButton28,
 IPT_E_PadButton29,
 IPT_E_PadButton30,
 IPT_E_PadButton31,
 IPT_E_PadLastButton    = IPT_E_PadButton31,
 IPT_E_JoyFirstButton,
 IPT_E_JoyButton0     = IPT_E_JoyFirstButton,
 IPT_E_JoyButton1,
 IPT_E_JoyButton2,
 IPT_E_JoyButton3,
 IPT_E_JoyButton4,
 IPT_E_JoyButton5,
 IPT_E_JoyButton6,
 IPT_E_JoyButton7,
 IPT_E_JoyButton8,
 IPT_E_JoyButton9,
 IPT_E_JoyButton10,
 IPT_E_JoyButton11,
 IPT_E_JoyButton12,
 IPT_E_JoyButton13,
 IPT_E_JoyButton14,
 IPT_E_JoyButton15,
 IPT_E_JoyButton16,
 IPT_E_JoyButton17,
 IPT_E_JoyButton18,
 IPT_E_JoyButton19,
 IPT_E_JoyButton20,
 IPT_E_JoyButton21,
 IPT_E_JoyButton22,
 IPT_E_JoyButton23,
 IPT_E_JoyButton24,
 IPT_E_JoyButton25,
 IPT_E_JoyButton26,
 IPT_E_JoyButton27,
 IPT_E_JoyButton28,
 IPT_E_JoyButton29,
 IPT_E_JoyButton30,
 IPT_E_JoyButton31,
 IPT_E_JoyLastButton    = IPT_E_JoyButton31,
 IPT_E_NumberOfPadAndJoyAction
};

enum IPT_E_HistoricSate_
{
 IPT_E_Stopped = 0x00,
 IPT_E_Stopping,
 IPT_E_InProgress
};

/* 0x0042EAF0 */
typedef unsigned char (IPT_tdfn_bIsKeyWordValid)(IPT_tdxHandleToKeyWordElement);

extern IPT_tdfn_bIsKeyWordValid *IPT_p_fn_bIsKeyWordValid[38]; /* 0x004A0F18 */

typedef struct IPT_tdstScriptValue_ * IPT_tdxHandleToScriptValue;

struct IPT_tdstScriptValue_
{
 signed short swKeyValue;
};

struct IPT_tdstConvertValue_
{
 signed short swAZERTYKeyValue;
 signed short swQWERTYKeyValue;
};

extern struct IPT_tdstConvertValue_ IPT_g_ConvertAZERTYtoQWERTY[];
extern struct IPT_tdstScriptValue_ IPT_g_hScriptKeyValue[];	/* 0x004A0D20 */
extern struct IPT_tdstScriptValue_ IPT_g_hScriptPadValue[];	/* 0x004A0DF0 */
extern unsigned long IPT_g_ulPadAndJoyButtonFlag[];

#endif

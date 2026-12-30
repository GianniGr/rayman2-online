#if !defined (__IPT_Main_H__)
#define __IPT_Main_H__

#pragma once

#include "acp_base.h"
#include "IPT/IPT_Hdl.h"
#include "MTH/MTH3D.h"

#undef EXTERN
#if !defined(D_IPT_Input_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

extern void IPT_fn_vFirstInitInput();                       /* 0x0042DE50 */
extern void IPT_fn_vInitMemory(unsigned long _ulMemSize);

extern void IPT_fn_vDesinitInputWhenLoadSnapshot();

extern void IPT_fn_vInitInput(short sHistoricSize);

extern void IPT_fn_vDesinitInput(void);
extern void IPT_fn_vResetInputEntry(void);                  /* 0x0042E090 */

extern IPT_tdxHandleToEntryElement IPT_fn_hGetEntryActionHandleForOptions(char *_szKeyActionName);
extern char *IPT_fn_szGetEntryActionName(IPT_tdxHandleToEntryElement hKeyActionHandle);   /* 0x0042E110 */
extern unsigned char IPT_fn_bIsAValidEntryActionHandle(IPT_tdxHandleToEntryElement hKeyActionHandle);

extern unsigned long IPT_fn_ulNumberOfEntryAction(void);
extern char *IPT_fn_szEntryActionNumber(unsigned long _ulEntryAction);

extern void IPT_fn_vActivateAllEntryElements ( void ) ;
extern void IPT_fn_vActivateEntryElement(IPT_tdxHandleToEntryElement _hEntryElement);     /* 0x0042E180 */
extern void IPT_fn_vDesactivateEntryElement(IPT_tdxHandleToEntryElement _hEntryElement);  /* 0x0042E1A0 */
extern unsigned char IPT_fn_bGetActivationFlagOfEntryElement(IPT_tdxHandleToEntryElement _hEntryElement);

extern char IPT_fn_cGetValidAsciiKey(char *p_szValideKey);

extern void IPT_PrintUsedStaticMemory(void);

extern unsigned char IPT_fn_bIsKeyboardControlAvailable(void);
extern unsigned char IPT_fn_bIsJoystickControlAvailable(void);
extern unsigned char IPT_fn_bIsPaddleControlAvailable(void);

extern void IPT_fn_vDesactiveJoystickAndPadControl(void);
extern void IPT_fn_vActiveJoystickControl(void);
extern void IPT_fn_vActivePaddleControl(void);

extern unsigned char IPT_fn_bChangeIPTValue(IPT_tdxHandleToEntryElement _hElement,unsigned char ucWhichTest);   /* 0x0042E310 */
extern unsigned char IPT_fn_bModifyIPTAction ( IPT_tdxHandleToEntryElement _hElementToChange, IPT_tdxHandleToEntryElement _hReplacingElement ) ;   /* 0x0042E2D0 */

extern char *IPT_fn_szGetStringOf(IPT_tdxHandleToEntryElement _hElement);

extern void IPT_fn_vReadInputScript(char *_szName);
extern void IPT_fn_vEndReadInputScript(void);
extern IPT_tdxHandleToEntryElement IPT_fn_hGetEntryActionHandle(char *_szKeyActionName);

ACP_tdxBool IPT_fn_bAJoypadConnected();       /* 0x0042E1C0 */
ACP_tdxBool IPT_fn_bAKeyJustPressed();        /* 0x0042E600 */
ACP_tdxBool IPT_fn_bAButtonPadJustPressed();  /* 0x0042E690 */

void *IPT_fn_p_vAlloc(unsigned long lSize);
void IPT_fn_vFree(void **p_vPointer);

#undef EXTERN

#endif

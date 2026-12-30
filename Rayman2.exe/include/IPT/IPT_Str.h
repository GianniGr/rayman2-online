#if !defined(__IPT_Str_H__)
#define __IPT_Str_H__

#include "IPT/IPT_Hdl.h"
#include "IPT/IPT_KDef.h"
#include "LST/LstDef2.h"
#include "MTH/MTH3D.h"

struct stDevice;

LST2_M_DynamicUseListOf(IPT_tdxHandleToEntryElement);
LST2_M_DynamicUseListOf(IPT_tdxHandleToKeyWordElement);

typedef struct IPT_tdstHistoricElement_
{
 unsigned char bf2State;
 unsigned char bf6DeviceType;
 unsigned char ucCounter;
 signed short  swDeviceValue;
}IPT_tdstHistoricElement;

union tdu_KeyWordElementUnion_
{
 signed short swJoyNumber;
 signed short swJoyAction;
 signed short swJoyValueMin;
 signed short swJoyValueMax;
 signed short swPadNumber;
 signed short swPadAction;
 signed short swKey;
 signed short swKeyWord;
 IPT_tdxHandleToEntryElement hEntryElement;
 unsigned long ulNumberOfSequence;
};

typedef struct IPT_tdstKeyWordElement_
{
 union tdu_KeyWordElementUnion_ u_ElementUnion;

 unsigned char ucResult;
 unsigned char ucMinCounterInput;
 unsigned char ucMaxCounterInput;
}IPT_tdstKeyWordElement;

typedef struct IPT_tdstEntryElement_
{
 unsigned long ulNumberOfKeyWordElement;
 struct IPT_tdstKeyWordElement_ *d_stKeyWordElementArray;

 char *p_szEntryName;
 signed long lState;
 MTH_tdxReal	xAnalogicValue;
 unsigned char bIsActivate;

 unsigned char pc_bSaveInOptions;
}IPT_tdstEntryElement;

typedef struct IPT_tdstInput_
{
 unsigned char ucOnePadActivate;
 unsigned char p_ucValideAndActiveDevice[IPT_E_NumberOfDeviceEvent];
 struct stDevice *a_hINODevice[IPT_E_NumberOfDeviceEvent];
 unsigned char p_ucKeyboardCounter[256];
 unsigned char p_ucPadAndJoyCounter[IPT_E_NumberOfDeviceEvent][IPT_E_NumberOfPadAndJoyAction];
 unsigned char ucKeyboardType;
 unsigned char a_ucMouseButtonsCounter[9];
 unsigned char a_ucGap06E8[24];
 unsigned long ulNumberOfEntryElement;
 struct IPT_tdstEntryElement_ *d_stEntryElementArray;
 LST2_M_DynamicAnchorDeclaration(IPT_tdxHandleToEntryElement) hEntryElement;
 short sEventHistoricSize;
 IPT_tdxHandleToHistoricElement hEventHistoric;
 unsigned char aucPcTail[0xB20 - 0x71C];
} IPT_tdstInput;

typedef struct IPT_tdstKeyAndPadDefine_
{
 unsigned short uwBasedKey;
 char *p_szFrenchKey;
 char *p_szAmericanKey;
} IPT_tdstKeyAndPadDefine;

#undef EXTERN
#if !defined(D_IPT_Input_VariableDefine)
#define EXTERN extern
#else
#define EXTERN
#endif

EXTERN struct IPT_tdstKeyAndPadDefine_ *IPT_gd_hKeyAndPadDefine;
EXTERN struct IPT_tdstInput_ IPT_g_hInputStructure;   /* 0x00509E60 */

#undef EXTERN

#endif

#ifndef	  _INO_MAIN_H
#define   _INO_MAIN_H

#include "cpa_std.h"

#define  INO_C_wNbMaxDevice          20
#define  INO_C_wNbMaxAxis            6

#define  INO_C_uwUnknown             0
#define  INO_C_uwMouse		         (1 << 2)
#define  INO_C_uwKeyboard	         (1 << 3)
#define  INO_C_uwJoystick            (1 << 4)
#define  INO_C_uwAnyType             0xFF

#define  INO_C_ucConnected           1
#define  INO_C_ucAcquired            (1 << 1)
#define  INO_C_ucAccessError         (1 << 2)
#define  INO_C_ucGLDLink             (1 << 3)
#define  INO_C_ucActivated           (1 << 4)

#define  INO_C_wAllDevices           1
#define  INO_C_wConnectedDevices     2

#define  INO_C_ucButtonDown          0x80
#define  INO_C_ucKeyDown             INO_C_ucButtonDown
#define  INO_C_ucKeyToggled          0x01

typedef struct stDevCaps
{
    unsigned char  m_ucNbButtons;
    unsigned long  m_ulCapsFlags;

} INO_tdstDevCaps;

typedef struct stDevState
{
    unsigned char   m_ucStatus;
} INO_tdstDevState;

typedef struct stAxisCaps
{
    long m_lCenter;
    long m_lRange;
    long m_lThreshold;

} INO_tdstAxisCaps;

struct stDevice;
/* the read function of a device */
typedef short (__cdecl *INO_fn_wMethod)(struct stDevice *);

typedef
struct stDevice
{
    unsigned short    m_uwType;
    INO_tdstDevCaps  *m_p_stCaps;
    INO_tdstDevState *m_p_stState;
    unsigned long     m_ulLastTimeCount;

    short             m_wHistoricSize;
  	short		      m_wHistoricHead;
	short             m_wRecordNumber;
    void             *m_pvHistoric;

    INO_fn_wMethod    m_pfnRead;

}
 INO_tdstDevice, *INO_tdhDevice;

#define INO_M_uwType(hDev)       ((hDev)->m_uwType & 0xFF)
#define INO_M_uwSubType(hDev)    ((hDev)->m_uwType)
#define INO_M_ucNbButtons(hDev)  ((hDev)->m_p_stCaps->m_ucNbButtons)
#define INO_M_lNbKeys(hDev)      INO_M_lNbButtons(hDev)
#define INO_M_ulAxes(hDev)       ((hDev)->m_p_stCaps->m_ulCapsFlags & C_ulAxesMask)

#define INO_M_wReadDevice(hDev)  ((hDev)->m_pfnRead(hDev))
#define INO_M_bIsConnected(hDev) (((hDev)->m_p_stState->m_ucStatus & INO_C_ucConnected) != 0)
#define INO_M_bIsFocused(hDev)   (((hDev)->m_p_stState->m_ucStatus & INO_C_ucAcquired) != 0)
#define INO_M_bDeviceReady(hDev) (((hDev)->m_p_stState->m_ucStatus & (INO_C_ucConnected | INO_C_ucAcquired)) \
                                                                      == (INO_C_ucConnected | INO_C_ucAcquired) )

#define INO_EXTERN extern

INO_EXTERN short INO_fn_wInit(HINSTANCE hInstance, HWND hWindow);                          /* 0x00494CF0 */
INO_EXTERN void  INO_fn_vRelease();                                                         /* 0x00494D50 */
INO_EXTERN INO_tdhDevice INO_fn_hCreateDevice(unsigned short uwType, short wHistoricSize); /* 0x00494D90 */
INO_EXTERN short INO_fn_wReleaseDevice(INO_tdhDevice hDevice);                             /* 0x00494F90 */
INO_EXTERN void  INO_fn_vResetDevice(INO_tdhDevice hDevice);
INO_EXTERN short INO_fn_wGetNbDevices(unsigned short uwType);                              /* 0x004955B0 */

INO_EXTERN short INO_fn_wIsHandleValid(INO_tdhDevice hDev);                                /* 0x00495030 */
INO_EXTERN short INO_fn_wInvalidateHandle(INO_tdhDevice *hDev);                           /* 0x00495070 */

INO_EXTERN short INO_fn_wIsConnected(INO_tdhDevice hDev);

INO_EXTERN short INO_fn_wReadAllDevices(unsigned short uwType, short wMode);               /* 0x00495080 */

INO_EXTERN short INO_fn_wActivateDevice(INO_tdhDevice hDev);                               /* 0x004950F0 */
INO_EXTERN short INO_fn_wDeactivateDevice(INO_tdhDevice hDev);                             /* 0x00495130 */
INO_EXTERN void  INO_fn_vUpdateLastError(unsigned short uwErrorCode);

#endif

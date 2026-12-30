#pragma once

#include "GLD/GLD_Pub.h"

#define C_NB_MAX_DEVICES            16
#define C_NB_MAX_VPT_IN_DEV         16
#define M_GLD_ParentDeviceHandle( hViewport ) (GLD_tdhDevice)((hViewport) / C_NB_MAX_VPT_IN_DEV);
#define M_GLD_OldViewportHandle( hViewport ) (GLD_tdhViewport)( (hViewport) % C_NB_MAX_VPT_IN_DEV );
#define M_GLD_NewViewportHandleFromOld( hDevice, hViewport ) (GLD_tdhViewport)( ((hDevice) * C_NB_MAX_VPT_IN_DEV) + (hViewport) );

typedef struct GLD_stViewport
{
    struct GLD_tdstViewportAttributes_ stViewAttrib;
    BOOL                                bIsLocked;
} GLD_tdstViewport, *GLD_tdpstViewport;

typedef struct GLD_stDevice
{
    struct GLD_tdstDeviceAttributes_ stDevAttrib;
    struct GLD_stViewport           *pstViewports[ C_NB_MAX_VPT_IN_DEV ];
    int                              lWriteInProgress;
    DWORD                            a7_dwPCReserved[7];
} GLD_tdstDevice, *GLD_tdpstDevice;

/* 0x420430 */
struct GLD_stViewport * __cdecl GLD_pGetViewport(GLD_tdhDevice hDev, GLD_tdhViewport hOldVP);

/* 0x420450 */
struct GLD_stDevice * __cdecl GLD_pGetDevice(GLD_tdhDevice hDev);

long __cdecl GLD_fn_lComputeWaitFrameForSmoothSynchro(long lMode);

void __cdecl GLD_vSimulateFlipSynchroWithoutVSync(long lFrameCount);

/* 0x00420360 */
long __cdecl GLD_fn_bInitGLD(void);

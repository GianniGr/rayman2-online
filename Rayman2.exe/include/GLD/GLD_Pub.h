#ifndef __GLD_PUB_H
#define __GLD_PUB_H

#include "cpa_std.h"
#include "MTH/MTH3D.h"

typedef short   GLD_tdhDevice;
typedef short   GLD_tdhViewport;

typedef MTH_tdxReal GLD_tdxValue;

#ifndef RGB
#define RGB(r,g,b) ((COLORREF)(((BYTE)(r)|((WORD)((BYTE)(g))<<8))|(((DWORD)(BYTE)(b))<<16)))
#endif

#include "GLD/GLD_Pu1.h"

#define GLD_C_lScreenDimInPixX     1024
#define GLD_C_lScreenDimInPixY     768
#define GLD_C_xScreenDimInMetersX  MTH_M_xFloatToReal( 0.32f )
#define GLD_C_xScreenDimInMetersY  MTH_M_xFloatToReal( 0.24f )

#define C_DRIVER_HARD   (1)
#define C_DRIVER_SOFT   (1<<1)
#define C_DRIVER_MONO   (1<<2)
#define C_DRIVER_RGB    (1<<3)

#define GLD_C_CLEAR_NOTHING       0
#define GLD_C_CLEAR_BACKBUF       1
#define GLD_C_CLEAR_ZBUF          2

typedef struct GLD_tdstViewportAttributes_
{
    unsigned long dwInitialHeight;
    unsigned long dwInitialWidth;
    unsigned long dwHeight;
    unsigned long dwWidth;
    unsigned long dwTopInPix;
    unsigned long dwBottomInPix;
    unsigned long dwLeftInPix;
    unsigned long dwRightInPix;
    unsigned long dwTopInPixForClip;
    unsigned long dwBottomInPixForClip;
    unsigned long dwLeftInPixForClip;
    unsigned long dwRightInPixForClip;
    unsigned long dwWidthInPercent;
    unsigned long dwHeightInPercent;
    unsigned long dwClipTopInPix;
    unsigned long dwClipBottomInPix;
    unsigned long dwClipLeftInPix;
    unsigned long dwClipRightInPix;
    unsigned long dwClipTopInPerMille;
    unsigned long dwClipBottomInPerMille;
    unsigned long dwClipLeftInPerMille;
    unsigned long dwClipRightInPerMille;
    int           iOffsetPosX;
    int           iOffsetPosY;
    char         *p_cVirtualScreen;
    long          lPitch;
    void         *p_vSpecificToXD;
    short         hDevice;
    short         hViewport;
} GLD_tdstViewportAttributes, *GLD_tdpstViewportAttributes;

typedef struct GLD_tdstDeviceAttributes_
{
    DWORD           dwHeight;
    DWORD           dwWidth;

    GLD_tdxValue    xInvPixelDimensionX ;
    GLD_tdxValue    xInvPixelDimensionY ;

    char            *p_cVirtualScreen;
    LONG            lPitch;
    short           *p_sZBuffer;

    DWORD           dwFullScreenModeX;
    DWORD           dwFullScreenModeY;
    DWORD           dwFullScreenModeBpp;

    HWND            hFullScreenModeWnd;
    HWND            hNormalModeWnd;

    BOOL            bFullScreen;
    unsigned int    uiTypeDriver;
    POINT           pClientOnPrimary;
    RECT            rtClientRect;
    RECT            rtWindowRect;
} GLD_tdstDeviceAttributes, *GLD_tdpstDeviceAttributes;

extern    BOOL GLD_bIsDeviceHandleValid( GLD_tdhDevice );
extern    void GLD_vInvalidateDeviceHandle( GLD_tdhDevice * );

extern    BOOL GLD_bCreateDevice( GLD_tdpstDeviceAttributes, GLD_tdhDevice * );
extern    BOOL GLD_bGetDeviceAttributes( GLD_tdhDevice, GLD_tdpstDeviceAttributes );
extern    BOOL GLD_bRequestWriteToDevice( GLD_tdhDevice, GLD_tdpstDeviceAttributes, BOOL * );
extern    BOOL GLD_bWriteToDeviceFinished( GLD_tdhDevice );
extern    BOOL GLD_bAdjustDeviceToWindow( GLD_tdhDevice );

extern BOOL GLD_bBeginWriteToDevice( GLD_tdhDevice hNotUsed );
extern BOOL GLD_bEndWriteToDevice( GLD_tdhDevice hNotUsed );
extern BOOL GLD_bFlipDeviceWithSynchro(GLD_tdhDevice hDev,enum Synchro eSynchro);

extern    BOOL GLD_bDeleteDevice( GLD_tdhDevice );
extern    BOOL GLD_bActivateDevice( GLD_tdhDevice, BOOL );
extern    BOOL GLD_bSwapToFullScreen( GLD_tdhDevice, BOOL );
extern    BOOL GLD_bSetNewWindowForDevice( GLD_tdhDevice, HWND );
extern    BOOL GLD_bClearDevice( GLD_tdhDevice );
extern    BOOL GLD_bClearDeviceWithChoice( GLD_tdhDevice, short );
void GLD_vSetWindowOfDevice(GLD_tdhDevice hDev, HWND hWnd);     /* the game's window was replaced */
extern    BOOL GLD_bSetBackgroundColorForDevice( GLD_tdhDevice, COLORREF );
extern    BOOL GLD_bHandleResolutionChange();

extern    BOOL GLD_bIsViewportHandleValid( GLD_tdhViewport );
extern    void GLD_vInvalidateViewportHandle( GLD_tdhViewport * );

extern    BOOL GLD_bCreateViewport( GLD_tdhDevice, GLD_tdpstViewportAttributes, GLD_tdhViewport * );
extern    BOOL GLD_bSetViewportPosition( GLD_tdhDevice, GLD_tdhViewport, GLD_tdpstViewportAttributes );
extern    BOOL GLD_bGetViewportAttributes( GLD_tdhDevice, GLD_tdhViewport, GLD_tdpstViewportAttributes );
extern    BOOL GLD_bRequestWriteToViewport( GLD_tdhDevice, GLD_tdhViewport, GLD_tdpstViewportAttributes, BOOL * );
extern    BOOL GLD_bWriteToViewportFinished( GLD_tdhDevice, GLD_tdhViewport );
extern    BOOL GLD_bRequestWriteToViewport2D( GLD_tdhDevice, GLD_tdhViewport, GLD_tdpstViewportAttributes, BOOL * );
extern    BOOL GLD_bWriteToViewportFinished2D( GLD_tdhDevice, GLD_tdhViewport );
extern    BOOL GLD_bRequestWriteToViewport3D( GLD_tdhDevice, GLD_tdhViewport, GLD_tdpstViewportAttributes, BOOL * );
extern    BOOL GLD_bWriteToViewportFinished3D( GLD_tdhDevice, GLD_tdhViewport );
extern    BOOL GLD_bDeleteViewport( GLD_tdhDevice, GLD_tdhViewport );
extern    BOOL GLD_bClearViewport( GLD_tdhDevice, GLD_tdhViewport );
extern    BOOL GLD_bClearViewportWithChoice( GLD_tdhDevice, GLD_tdhViewport, short );
extern    BOOL GLD_bGiveSpecificAttributesToViewport( GLD_tdhDevice, GLD_tdhViewport, void * );

extern BOOL GLD_bReleaseViewportAndDevice(GLD_tdhDevice hDev, GLD_tdhViewport hVP);
extern void GLD_bHardwareSetContrast( float fContrast);
extern void GLD_bHardwareSetLuminosity( float fLuminosity);
extern void GLD_PrintUsedStaticMemory();

extern void GLD_vSetUpperBrightness(BOOL bVisible, int iRate);
extern void GLD_vForceUpperBrightness(BOOL bVisible);
extern void GLD_vWaitForBrightnessChange();
extern void GLD_vUpdateObjAttrInVBL(BOOL bEnable);
extern void GLD_vClearObjAttrTable();
extern void GLD_vUploadObjAttrTable();
extern void GLD_vDisplayLoading(BOOL bEnable, unsigned char ucLanguage);

#endif

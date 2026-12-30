#ifndef GLI_DRIVERS_H
#define GLI_DRIVERS_H
/*
 =======================================================================================
  Name        : GLI_Drivers.h
  Description : The renderer drivers linked into the exe, each described by one table of its
                GLI_DRV_* entry points. The engine calls them through the GLI_DRV_g_*
                pointers, which GLI_fnl_InitDll fills from the chosen driver's table.
                A new renderer is one more table in GLI_Drivers.c.
 =======================================================================================
 */
#include "GLI/hwdrv_st.h"

struct GLD_tdstViewportAttributes_;
struct GLI_tdstInternalGlobalValuesFor3dEngine_;
struct GLI_tdstAligned2DVector_;
struct GLI_tdstAligned3DVector_;
struct GLI_tdst2DUVValues_;
struct GLI_tdstTexture_;
struct GEO_tdstColor;
struct GLI_tdstDriverDevice_;   /* the drivers' own (GliDX6vf/GliDX6vf_State.h) */

/* The window a driver renders to (GAM/sdl_main.c creates it) */
typedef enum GLI_tdeDriverWindow_
{
    GLI_E_DriverWindow_OpenGL,
    GLI_E_DriverWindow_Vulkan
} GLI_tdeDriverWindow;

/* the sends whose drivers take the same data under other types */
typedef void (__cdecl *GLI_tdpfnSendSpriteToClip)(struct GLI_tdstAligned2DVector_ *a4_st2DVertex, float xZValue, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
typedef void (__cdecl *GLI_tdpfnSendSpriteToClipWithUV)(struct GLI_tdstAligned2DVector_ *a4_st2DVertex, float *a_xUV, float xZValue, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
/* 4-byte colours (long has 8 bytes on x86_64 Linux) */
typedef void (__cdecl *GLI_tdpfnSendSpriteToClipWithColors)(struct GLI_tdstAligned2DVector_ *a4_st2DVertex, unsigned int *a4_ulColor,
    float xZValue, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
typedef void (__cdecl *GLI_tdpfnSendSingleTriangleToClip)(struct GLI_tdstAligned2DVector_ *a3_st2DVertex, struct GLI_tdst2DUVValues_ *a3_stUV, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
typedef void (__cdecl *GLI_tdpfnSendSingleLineToClip)(struct GLD_tdstViewportAttributes_ *p_stViewport, struct GLI_tdstAligned3DVector_ *p_st3D1, struct GLI_tdstAligned2DVector_ *p_st2D1,
    struct GLI_tdstAligned3DVector_ *p_st3D2, struct GLI_tdstAligned2DVector_ *p_st2D2, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT, long lDrawMode, struct GEO_tdstColor *p_stColor);

typedef struct GLI_tdstDriver_
{
    const char          *szDllFile;     /* ubi.ini GLI_DllFile, the name the choice goes by */
    const char          *szName;        /* ubi.ini GLI_Dll */
    const char          *szDevice;      /* ubi.ini GLI_Device of a new ubi.ini */
    GLI_tdeDriverWindow eWindow;
    const struct GLI_tdstDriverDevice_ *p_stDevice; /* what the shared driver files call (GLI_DRV_vSetDevice) */

    /* the PC branch: screen vertices to the driver */
    void (__cdecl *xInitDriver)(void *hWnd, unsigned long ulWidth, unsigned long ulHeight, unsigned long ulBpp);
    void (__cdecl *vCloseDriver)(void);
    long (__cdecl *bCanStart)(void);    /* 1: this computer can run the driver, asked while another one runs; NULL: always */
    long (__cdecl *fnl_EnumModes)(char *szDriverName, char *szDeviceName);
    int  (__cdecl *bLockDevice)(void **pp_vVirtualScreen, long *p_lPitch);
    int  (__cdecl *bUnlockDevice)(void);
    void (__cdecl *vActivateGli)(void *hWnd, int bActivate);
    int  (__cdecl *bBeginScene)(void);
    int  (__cdecl *bEndScene)(void);
    void (__cdecl *vFlipDevice)(void);
    void (__cdecl *vFlipDeviceWithSyncro)(void);
    void (__cdecl *vClearDevice)(int bZBuffer, int bColorBuffer, unsigned long ulColor);
    void (__cdecl *vClearZBufferRegion)(long lXStart, long lXEnd, long lYStart, long lYEnd);
    void (__cdecl *vWrite16bBitmapToBackBuffer)(void *p_vSourceBuffer, long lWidth, long lHeight, long lLeft, long lTop, long lRight, long lBottom);
    void (__cdecl *vAddBlackPolygon)(long lLeft, long lTop, long lRight, long lBottom);
    void (__cdecl *vNoBlackPolygon)(void);
    void (__cdecl *vDownLoadTextures)(long bRestore, long lTextureMode, int bReloading);
    void (__cdecl *vUnLoadTextures)(void);
    long (__cdecl *lGetSizeOfTexture)(struct GLI_tdstTexture_ *p_stTexture);
    void (__cdecl *vDoOpaqueTextureSelection)(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
    void (__cdecl *vComputeFogEffect)(struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
    void (__cdecl *vSetZClip)(float xZClip, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
    void (__cdecl *vSetClipWindow)(float xXMin, float xXMax, float xYMin, float xYMax, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
    void (__cdecl *xClearViewingList)(void);
    void (__cdecl *xSendListToViewport)(struct GLD_tdstViewportAttributes_ *p_stViewport);
    void (__cdecl *xSendElementTIToClip_TRIANGLES)(void *p_stElement, struct GLI_tdstInternalGlobalValuesFor3dEngine_ *p_stGlobaleMT);
    GLI_tdpfnSendSpriteToClip vSendSpriteToClip;
    GLI_tdpfnSendSpriteToClipWithUV vSendSpriteToClipWithUV;
    GLI_tdpfnSendSpriteToClipWithColors vSendSpriteToClipWithColors;
    GLI_tdpfnSendSingleTriangleToClip xSendSingleTriangleToClip_TRIANGLES;
    GLI_tdpfnSendSingleLineToClip vSendSingleLineToClip;

    /* the hardware transform-and-lighting branch (GLI/hwdrv_st.h): all of them, or all NULL */
    GLI_tdxHandleToHwElement (__cdecl *xLoadElementIndexedTriangles)(const GLI_tdstHwElementDesc *p_stElement);
    void (__cdecl *vFreeElement)(GLI_tdxHandleToHwElement hElement);
    void (__cdecl *vSetMaterial)(long lIndex, const GLI_tdstHwMaterial *p_stMaterial);
    void (__cdecl *vFreeMaterials)(void);
    void (__cdecl *vSetCamera)(const GLI_tdstHwCamera *p_stCamera);
    void (__cdecl *vSetLights)(long lNbLights, const GLI_tdstHwLight *d_stLight);
    void (__cdecl *vSetObjectMatrix)(const GLI_tdstHwObject *p_stObject);
    void (__cdecl *vSetObjectLights)(long lNbLights, const GLI_tdstHwObjectLight *d_stLight);
    long (__cdecl *xSendElementIndexedTriangles)(GLI_tdxHandleToHwElement hElement, long lMaterial, const GLI_tdstHwDraw *p_stDraw);
    long (__cdecl *xSendElementMorphTriangles)(GLI_tdxHandleToHwElement hStart, GLI_tdxHandleToHwElement hEnd,
                                                    float xRatio, long lMaterial, const GLI_tdstHwDraw *p_stDraw);
} GLI_tdstDriver;

/* the bound driver (NULL before GLI_fnl_InitDll) */
extern const GLI_tdstDriver *GLI_g_p_stDriver;

/* The driver of ubi.ini's names: by GLI_DllFile, else by GLI_Dll, else the first of the list */
const GLI_tdstDriver *GLI_fn_p_stFindDriver(const char *szDllFile, const char *szName);

/* The engine's GLI_DRV_g_* pointers from a driver's table; no driver may be open */
void GLI_fn_vBindDriver(const GLI_tdstDriver *p_stDriver);
/* Another driver from the next frame on (GLI_PC_fn_bApplyDeferredMode): 1 when it is the bound one
   or the change is asked for, 0 while an earlier request waits */
long GLI_fn_lRequestNewDriver(const GLI_tdstDriver *p_stDriver);
/* 1 while the change asked for still waits */
long GLI_fn_lIsNewDriverRequested(void);

/* The regression harness's pictures (app/regress.c; NULL: no pictures). At each flip the driver
   asks for the frame's picture; wanted, it hands it over as shown on the screen: 4 bytes a pixel
   (blue, green, red, unused), the top row first, lPitch bytes from one row to the next (negative:
   the picture lies bottom up in memory). */
extern long (__cdecl *GLI_g_p_fn_bPictureWanted)(void);
extern void (__cdecl *GLI_g_p_fn_vTakePicture)(const unsigned char *p_ucTopRow, long lPitch, long lWidth, long lHeight);

/* the device layer the shared driver files use */
void __cdecl GLI_DRV_vSetDevice(const struct GLI_tdstDriverDevice_ *p_stDevice);

#endif /* GLI_DRIVERS_H */

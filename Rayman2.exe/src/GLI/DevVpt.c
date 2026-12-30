#include "GLI/GLD.h"
#include "GLI/Camera.h"
#include "GLI/Memory.h"
#include "GLI/Specif/PC_Globals.h"
#include "GLI/Specif/PC_DevVpt.h"
#include "GAM.h"
#include "MMG/CpaMmg.h"
#include "ERM/CpaError.h"
#include "GLD/ErrGLD.h"
#include "TMR/TMR.h"
#include "TMR/TimerPrv.h"

#include "GLD/GLD_Pub.h"
#include "GLD/Specif/DevVpt.h"
#include "GLD/Specif/MacroGLD.h"
#include "GAM/Specif/PC_DrawLock.h"
#include "app/regress.h"
#include "GLI/Specif/PC_DisplayMode.h"

GLD_tdpstDevice g_pstGLDDevices[ C_NB_MAX_DEVICES ];

static unsigned char g_ucGLDModuleId = C_ucModuleNotInitialized;   /* 0x0049FC30 */

static unsigned short GLD_gs_wTimerForSmoothSyncro = 0xBEEFu;   /* 0x0049FC50 */

unsigned long        GLD_RenderingCounter = 0;   /* 0x4A7208 */
static unsigned long g_bGLDSwapInProgress = 0;      /* 0x4A720C */
static unsigned long g_bGLDBlockSwaping = 0;       /* 0x4A7210 */
unsigned long        GLI_g_ulFrameLength = 0;          /* 0x4A7218 */
static unsigned long GLD_PC_s_ulBackgroundColor = 0;   /* 0x004A721C */
static unsigned char g_ucDftSynchro = 0;      /* 0x004A7220 */
static float         GLD_g_fTimerRatio = 0;      /* 0x004A7228 */
static unsigned long GLD_PC_s_bSmoothWaitArmed = 0;    /* 0x004A722C */
static unsigned long GLD_PC_s_ulSmoothWaitFrames = 0;  /* 0x004A7230 */

#include "GLI/Specif/PC_DevInfo.h"

static unsigned char g_ucSynchroLowLimit = 70;     /* 0x0049FC48 */

#include <string.h>
#include <stdlib.h>

/* 0x004A721C */
void GLD_PC_fn_vDebugReport(char *szModule, char *szFunction, char *szMessage)
{
}

static BOOL     fn_bGetVPHandle( GLD_tdhDevice, GLD_tdhViewport * );

void __cdecl GLD_vCloseErr(void)
{
    GLD_bReleaseViewportAndDevice(0, 0);
    exit(-4);
}

long __cdecl GLD_fn_bInitGLD(void)
{
    int           iSlot;
    GLD_tdpstDevice *ppDeviceTable;

    Erm_fn_vSetCallBackForExit(GLD_vCloseErr);

    if (g_ucGLDModuleId == C_ucModuleNotInitialized) {
        g_ucGLDModuleId = Erm_fn_ucInitErrMsg();
    }

    Mmg_fn_v_InitMmg(g_ucGLDModuleId, 4, C_ulDefaultMaxNbDynamicMalloc);
    Mmg_fn_v_SetModeAlloc(g_ucGLDModuleId, E_ucDynamic, 0);

    ppDeviceTable = g_pstGLDDevices;
    for (iSlot = 0; iSlot < C_NB_MAX_DEVICES; iSlot++) {
        ppDeviceTable[iSlot] = NULL;
    }

    if ((short)TMR_fn_wInitLibrary() == C_wTimerError) {
        Erm_M_UpdateLastError(GLD, C_ucErmDefaultChannel, E_uwGLD_CD_InitTimerLibFailed, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, _szPersonalMsg_);
        return 0;
    }

    GLD_PC_fn_vRestartFrameTimer();
    return 1;
}

BOOL GLD_bIsDeviceHandleValid(GLD_tdhDevice hDev)
{
    if (hDev >= 0 && hDev < C_NB_MAX_DEVICES) {
        return g_pstGLDDevices[hDev] != 0;
    }
    return FALSE;
}

GLD_tdstViewport * __cdecl GLD_pGetViewport(GLD_tdhDevice hDev, GLD_tdhViewport hOldVP)
{
    GLD_tdpstDevice p_stDevice = g_pstGLDDevices[hDev];
    return p_stDevice->pstViewports[hOldVP];
}

GLD_tdstDevice * __cdecl GLD_pGetDevice(GLD_tdhDevice hDev)
{
    return g_pstGLDDevices[hDev];
}

BOOL GLD_bClearDevice(short hDev)
{
    /* the callee takes a short: the handle itself (no 8-byte read of a short on x86_64 Linux) */
    return GLD_bClearDeviceWithChoice(hDev, 3);
}

BOOL GLD_bClearDeviceWithChoice(short hDev_unused, short choice)
{

    {
        unsigned long ulBusy = g_bGLDSwapInProgress;
        g_bGLDBlockSwaping = 1;
        if (ulBusy != 0) {
            for (;;) {   }
        }
    }
    {
        GLI_DRV_g_vClearDevice(
            (int)(choice & 2), (int)(choice & 1), 0);
    }
    g_bGLDBlockSwaping = 0;
    (void)hDev_unused;
    return TRUE;
}

BOOL GLD_bClearViewportWithChoice(GLD_tdhDevice hDev_unused,
                                          GLD_tdhViewport hViewport_unused,
                                          short choice)
{
    GLI_DRV_g_vClearDevice(
        (int)(choice & 2), (int)(choice & 1), (int)GLD_PC_s_ulBackgroundColor);
    (void)hDev_unused;
    (void)hViewport_unused;
    return TRUE;
}

/* the game's window was replaced (GAM/sdl_main.c) */
void GLD_vSetWindowOfDevice(GLD_tdhDevice hDev, HWND hWnd)
{
    GLD_tdpstDevice p_stDevice = GLD_pGetDevice(hDev);

    if (p_stDevice != NULL) {
        p_stDevice->stDevAttrib.hFullScreenModeWnd = hWnd;
        p_stDevice->stDevAttrib.hNormalModeWnd = hWnd;
    }
}

BOOL GLD_bCreateDevice(GLD_tdpstDeviceAttributes pstDevAttrib, GLD_tdhDevice *p_hDev)
{
    short          sScan;
    GLD_tdpstDevice pDevice;
    static  BOOL  bFirstTime = TRUE;   /* 0x0049FC44 */

    if (pstDevAttrib->hNormalModeWnd == 0) { pstDevAttrib->hNormalModeWnd = pstDevAttrib->hFullScreenModeWnd; }
    if (pstDevAttrib->hFullScreenModeWnd == 0) { pstDevAttrib->hFullScreenModeWnd = pstDevAttrib->hNormalModeWnd; }

    if ( bFirstTime )
    {
        if ( !GLD_fn_bInitGLD() )
            return FALSE;
        bFirstTime = FALSE;
    }

    if (pstDevAttrib->bFullScreen != 0) {
        for (sScan = 0; sScan < C_NB_MAX_DEVICES; sScan++) {
            GLD_tdstDevice *p_stExistingDev = g_pstGLDDevices[sScan];
            if (p_stExistingDev != NULL &&
                p_stExistingDev->stDevAttrib.bFullScreen != 0) {
                pstDevAttrib->bFullScreen = 0;
                break;
            }
        }
    }

    Mmg_fn_v_SetModeAlloc(g_ucGLDModuleId, E_ucDynamic, Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));
    pDevice = (GLD_tdpstDevice)fn_p_vGenAlloc(sizeof(GLD_tdstDevice), Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));

    memset(pDevice, 0, sizeof(GLD_tdstDevice));

    pstDevAttrib->dwWidth  = pstDevAttrib->dwFullScreenModeX;
    pstDevAttrib->dwHeight = pstDevAttrib->dwFullScreenModeY;

    {
        GLD_PC_lFindFreeDeviceHandle(p_hDev);
    }

    g_pstGLDDevices[*p_hDev] = pDevice;

    pstDevAttrib->xInvPixelDimensionX = 0.0003125f;
    pstDevAttrib->xInvPixelDimensionY = 0.0003125f;
    pstDevAttrib->p_cVirtualScreen    = NULL;
    pstDevAttrib->lPitch              = -1;

    memcpy(&pDevice->stDevAttrib, pstDevAttrib, sizeof(GLD_tdstDeviceAttributes));

    pDevice->lWriteInProgress   = 0;
    pDevice->a7_dwPCReserved[6] = 0;

    return TRUE;
}

long __cdecl GLD_PC_lFindFreeDeviceHandle(short *p_hDev)
{
    short sSlot;

    for (sSlot = 0; sSlot < C_NB_MAX_DEVICES; sSlot++) {
        if (g_pstGLDDevices[sSlot] == NULL) {
            *p_hDev = sSlot;
            return 1;
        }
    }
    *p_hDev = -1;
    return 0;
}

void fn_vUpdateViewportSizesInPixels( GLD_tdstDevice *p_stDev, GLD_tdstViewport *p_stVP )
{

    int    iLeft, iTop, iRight, iBottom, iClipLeft, iClipRight, iClipTop, iClipBottom, iWidth, iHeight;
    iWidth = 1 + (p_stVP->stViewAttrib.dwWidthInPercent * (p_stDev->stDevAttrib.dwWidth-1)) / 100;
    iHeight = 1 + (p_stVP->stViewAttrib.dwHeightInPercent * (p_stDev->stDevAttrib.dwHeight-1)) / 100;

    p_stVP->stViewAttrib.dwWidth  = iWidth;
    p_stVP->stViewAttrib.dwHeight = iHeight;

    p_stVP->stViewAttrib.dwTopInPixForClip = 0;
    p_stVP->stViewAttrib.dwLeftInPixForClip = 0;
    p_stVP->stViewAttrib.dwBottomInPixForClip = iHeight - 1;
    p_stVP->stViewAttrib.dwRightInPixForClip = iWidth - 1;

    iLeft = p_stVP->stViewAttrib.dwLeftInPixForClip + p_stVP->stViewAttrib.iOffsetPosX;
    iRight = p_stVP->stViewAttrib.dwRightInPixForClip + p_stVP->stViewAttrib.iOffsetPosX;
    iTop = p_stVP->stViewAttrib.dwTopInPixForClip + p_stVP->stViewAttrib.iOffsetPosY;
    iBottom = p_stVP->stViewAttrib.dwBottomInPixForClip + p_stVP->stViewAttrib.iOffsetPosY;

    if((iRight < 0) || (iLeft > (int) (p_stDev->stDevAttrib.dwWidth - 1)))
        p_stVP->stViewAttrib.dwLeftInPixForClip = p_stVP->stViewAttrib.dwRightInPixForClip = 0;
    else if((iBottom < 0) || (iTop > (int) (p_stDev->stDevAttrib.dwHeight-1)))
        p_stVP->stViewAttrib.dwTopInPixForClip = p_stVP->stViewAttrib.dwBottomInPixForClip = 0;
    else
    {
        if(iLeft < 0)
        {
            p_stVP->stViewAttrib.dwLeftInPixForClip = 0;
            p_stVP->stViewAttrib.dwRightInPixForClip = iRight;
        }
        else if(iRight > (int) (p_stDev->stDevAttrib.dwWidth - 1))
        {
            p_stVP->stViewAttrib.dwLeftInPixForClip = iLeft;
            p_stVP->stViewAttrib.dwRightInPixForClip = p_stDev->stDevAttrib.dwWidth - 1;
        }
        else
        {
            p_stVP->stViewAttrib.dwLeftInPixForClip = iLeft;
            p_stVP->stViewAttrib.dwRightInPixForClip = iRight;
        }
        if(iTop < 0)
        {
            p_stVP->stViewAttrib.dwTopInPixForClip = 0;
            p_stVP->stViewAttrib.dwBottomInPixForClip = iBottom;
        }
        else if(iBottom > (int) (p_stDev->stDevAttrib.dwHeight - 1))
        {
            p_stVP->stViewAttrib.dwTopInPixForClip = iTop;
            p_stVP->stViewAttrib.dwBottomInPixForClip = p_stDev->stDevAttrib.dwHeight - 1;
        }
        else
        {
            p_stVP->stViewAttrib.dwTopInPixForClip = iTop;
            p_stVP->stViewAttrib.dwBottomInPixForClip = iBottom;
        }
    }

    iClipTop = (iHeight * p_stVP->stViewAttrib.dwClipTopInPerMille) / 1000;
    iClipBottom = (iHeight * p_stVP->stViewAttrib.dwClipBottomInPerMille) / 1000;
    iClipLeft = (iWidth * p_stVP->stViewAttrib.dwClipLeftInPerMille) / 1000;
    iClipRight = (iWidth * p_stVP->stViewAttrib.dwClipRightInPerMille) / 1000;
    iClipTop += iTop;
    iClipBottom += iTop;
    iClipLeft += iLeft;
    iClipRight += iLeft;

    if(iClipLeft < 0)
        iClipLeft = 0;
    if(iClipTop < 0)
        iClipTop = 0;

    if(iClipRight > (int) (p_stDev->stDevAttrib.dwWidth))
        iClipRight = (p_stDev->stDevAttrib.dwWidth);
    if(iClipBottom > (int) (p_stDev->stDevAttrib.dwHeight))
        iClipBottom = (p_stDev->stDevAttrib.dwHeight);

    p_stVP->stViewAttrib.dwClipTopInPix = iClipTop;
    p_stVP->stViewAttrib.dwClipBottomInPix = iClipBottom;
    p_stVP->stViewAttrib.dwClipLeftInPix = iClipLeft;
    p_stVP->stViewAttrib.dwClipRightInPix = iClipRight;

    p_stVP->bIsLocked = 0;

    p_stVP->stViewAttrib.dwLeftInPix   = p_stVP->stViewAttrib.dwTopInPix = 0;
    p_stVP->stViewAttrib.dwRightInPix  = p_stVP->stViewAttrib.dwWidth;
    p_stVP->stViewAttrib.dwBottomInPix = p_stVP->stViewAttrib.dwHeight;

    GLI_DRV_g_vNoBlackPolygon();
    if (p_stVP->stViewAttrib.dwClipTopInPix > 0) {
        GLI_DRV_g_vAddBlackPolygon(
            0, 0, (int)p_stVP->stViewAttrib.dwWidth, (int)p_stVP->stViewAttrib.dwClipTopInPix);
    }
    if (p_stVP->stViewAttrib.dwClipBottomInPix < p_stVP->stViewAttrib.dwHeight) {
        GLI_DRV_g_vAddBlackPolygon(
            0, (int)p_stVP->stViewAttrib.dwClipBottomInPix,
            (int)p_stVP->stViewAttrib.dwWidth, (int)p_stVP->stViewAttrib.dwHeight);
    }
    if (p_stVP->stViewAttrib.dwClipLeftInPix > 0) {
        GLI_DRV_g_vAddBlackPolygon(
            0, 0, (int)p_stVP->stViewAttrib.dwClipLeftInPix, (int)p_stVP->stViewAttrib.dwHeight);
    }
    if (p_stVP->stViewAttrib.dwClipRightInPix < p_stVP->stViewAttrib.dwWidth) {
        GLI_DRV_g_vAddBlackPolygon(
            (int)p_stVP->stViewAttrib.dwClipRightInPix, 0,
            (int)p_stVP->stViewAttrib.dwWidth, (int)p_stVP->stViewAttrib.dwHeight);
    }
}

BOOL GLD_bGetDeviceAttributes(GLD_tdhDevice hDev, GLD_tdpstDeviceAttributes pstDevAttrib)
{
    GLD_tdpstDevice p_stDev;

    g_bGLDBlockSwaping = 1;
    if (g_bGLDSwapInProgress != 0) {
        for (;;) {   }
    }
    p_stDev = GLD_pGetDevice(hDev);
    if (p_stDev == NULL) {
        return FALSE;
    }
    memcpy(pstDevAttrib, &p_stDev->stDevAttrib, sizeof(GLD_tdstDeviceAttributes));
    g_bGLDBlockSwaping = 0;
    return TRUE;
}

BOOL GLD_bCreateViewport(GLD_tdhDevice  hDev,
                                  GLD_tdpstViewportAttributes pstViewAttrib,
                                  GLD_tdhViewport *phVP)
{

    GLD_tdpstDevice  p_stDev;
    GLD_tdpstViewport pstView;
    GLD_tdhViewport  hOldVP;

    p_stDev = GLD_pGetDevice((short)hDev);
    if (!fn_bGetVPHandle(hDev, &hOldVP)) {
        *phVP = -1;
        memset(pstViewAttrib, 0xCC, sizeof(GLD_tdstViewportAttributes));
        Erm_M_UpdateLastError(GLD, C_ucErmDefaultChannel, E_uwGLD_CRV_MaxNumberReached, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, _szPersonalMsg_);   /* 0x49FC54 */
        return FALSE;
    }

    Mmg_fn_v_SetModeAlloc(g_ucGLDModuleId, E_ucDynamic,Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));
    pstView = (GLD_tdpstViewport)fn_p_vGenAlloc(
                  sizeof(GLD_tdstViewport), Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));
    if (!pstView) {
        *phVP = -1;
        memset(pstViewAttrib, 0xCC, sizeof(GLD_tdstViewportAttributes));
        return FALSE;
    }

    memset(pstView, 0, sizeof(GLD_tdstViewport));
    memcpy(&pstView->stViewAttrib, pstViewAttrib, sizeof(GLD_tdstViewportAttributes));

    fn_vUpdateViewportSizesInPixels(p_stDev, pstView);

    pstView->stViewAttrib.dwInitialHeight = pstView->stViewAttrib.dwHeight;
    pstView->stViewAttrib.dwInitialWidth = pstView->stViewAttrib.dwWidth;

    pstView->stViewAttrib.p_vSpecificToXD = NULL;
    pstView->stViewAttrib.p_cVirtualScreen = NULL;
    pstView->bIsLocked = 0;
    pstView->stViewAttrib.lPitch = -1;
    memcpy(pstViewAttrib, &pstView->stViewAttrib, sizeof(GLD_tdstViewportAttributes));

    g_pstGLDDevices[hDev]->pstViewports[hOldVP] = pstView;

    *phVP = M_GLD_NewViewportHandleFromOld(hDev, hOldVP);
    return TRUE;
}

/* 0x00420a40 */
static BOOL fn_bGetVPHandle( GLD_tdhDevice hDev, GLD_tdhViewport *phVP )
{
    GLD_tdhViewport   hVP;
    GLD_tdpstDevice   pstDevice;

    pstDevice = GLD_pGetDevice(hDev);

    for ( hVP=0; hVP < C_NB_MAX_VPT_IN_DEV; hVP++ )
    {
        if ( !(pstDevice->pstViewports)[ hVP ] )
        {
            *phVP = hVP;
            return TRUE;
        }
    }

    *phVP = -1;
    return FALSE;
}

BOOL GLD_bGetViewportAttributes(GLD_tdhDevice hNotUsed, GLD_tdhViewport hVP, GLD_tdpstViewportAttributes pstViewAttrib)
{
    GLD_tdhDevice       hDev    = -1;
    GLD_tdhViewport     hOldVP  = -1;
    GLD_tdpstViewport pstView;

    g_bGLDBlockSwaping = 1;
    if (g_bGLDSwapInProgress != 0) {
        for (;;) {   }
    }
    hDev = M_GLD_ParentDeviceHandle(hVP);
    GLD_pGetDevice(hDev);
    hOldVP = M_GLD_OldViewportHandle(hVP);
    pstView = GLD_pGetViewport(hDev, hOldVP);
    pstView->stViewAttrib.lPitch = -1;
    pstView->stViewAttrib.p_cVirtualScreen = NULL;
    memcpy(pstViewAttrib, &pstView->stViewAttrib, sizeof(GLD_tdstViewportAttributes));
    g_bGLDBlockSwaping = 0;
    return TRUE;
}

/* 0x00420b00 */
void __cdecl GLI_PC_fn_vBeginScene(unsigned short hDevice)
{
    GLI_DRV_g_bBeginScene();
}

/* 0x00420b10 */
void __cdecl GLI_PC_fn_vEndScene(unsigned short hDevice)
{
    GLI_DRV_g_bEndScene();
}

BOOL GLD_bRequestWriteToViewport(GLD_tdhDevice hNotUsed,
                                          GLD_tdhViewport hVP,
                                          GLD_tdpstViewportAttributes pstViewAttrib,
                                          BOOL *pbCanWrite)
{
    GLD_tdhDevice       hDev    = -1;
    GLD_tdhViewport     hOldVP  = -1;
    GLD_tdpstDevice     p_stDev;
    GLD_tdpstViewport   pstView;

    g_bGLDBlockSwaping = 1;
    if (g_bGLDSwapInProgress != 0) {
        for (;;) {   }
    }

    hDev = M_GLD_ParentDeviceHandle( hVP );
    p_stDev = GLD_pGetDevice(hDev);
    hOldVP = M_GLD_OldViewportHandle( hVP );
    pstView = GLD_pGetViewport(hDev, hOldVP);

    *pbCanWrite = TRUE;
    memcpy(pstViewAttrib, &pstView->stViewAttrib, sizeof(GLD_tdstViewportAttributes));

    p_stDev->lWriteInProgress = 1;
    g_bGLDBlockSwaping = 0;

    return TRUE;
}

BOOL GLD_bWriteToViewportFinished(GLD_tdhDevice hNotUsed, GLD_tdhViewport hVP)
{
    GLD_tdhDevice   hDev;
    GLD_tdpstDevice p_stDev;

    hDev = M_GLD_ParentDeviceHandle( hVP );
    p_stDev = GLD_pGetDevice(hDev);
    p_stDev->lWriteInProgress = 0;
    return TRUE;
}

BOOL GLD_bRequestWriteToViewport2D(GLD_tdhDevice hNotUsed,
                                            GLD_tdhViewport hVP,
                                            GLD_tdpstViewportAttributes pstViewAttrib,
                                            BOOL *pbCanWrite)
{
    GLD_tdhDevice       hDev;
    GLD_tdhViewport     hOldVP;
    GLD_tdpstDevice     p_stDev;
    GLD_tdpstViewport   pstView;

    g_bGLDBlockSwaping = 1;
    if (g_bGLDSwapInProgress != 0) {
        for (;;) {   }
    }

    hDev = M_GLD_ParentDeviceHandle( hVP );
    p_stDev = GLD_pGetDevice(hDev);

    *pbCanWrite = FALSE;
    memset(pstViewAttrib, 0xCC, sizeof(GLD_tdstViewportAttributes));

    hOldVP = M_GLD_OldViewportHandle( hVP );
    pstView = GLD_pGetViewport(hDev, hOldVP);
    memcpy(pstViewAttrib, &pstView->stViewAttrib, sizeof(GLD_tdstViewportAttributes));

    *pbCanWrite = GLI_DRV_g_bLockDevice((void **)&pstView->stViewAttrib.p_cVirtualScreen,
                                         &pstView->stViewAttrib.lPitch);

    if (*pbCanWrite == TRUE) {
        memcpy(pstViewAttrib, &pstView->stViewAttrib, sizeof(GLD_tdstViewportAttributes));
        pstView->bIsLocked = TRUE;
        p_stDev->lWriteInProgress = 1;
        g_bGLDBlockSwaping = 0;
        return TRUE;
    }

    g_bGLDBlockSwaping = 0;
    return FALSE;
}

BOOL GLD_bWriteToViewportFinished2D(GLD_tdhDevice hNotUsed,
                                             GLD_tdhViewport hVP)
{
    GLD_tdhDevice       hDev;
    GLD_tdhViewport     hOldVP;
    GLD_tdpstDevice     p_stDev;
    GLD_tdpstViewport   pstView;

    hDev = M_GLD_ParentDeviceHandle( hVP );
    p_stDev = GLD_pGetDevice(hDev);
    hOldVP = M_GLD_OldViewportHandle( hVP );
    pstView = GLD_pGetViewport(hDev, hOldVP);

    GLI_DRV_g_bUnlockDevice();

    pstView->bIsLocked = FALSE;
    p_stDev->lWriteInProgress = 0;
    return TRUE;
}

#include "GLD/GLD_Pu1.h"
void GLD_vSetFrameSynchro(char * szOnOff,char * szNbTrame,char * szPctLowLimit)
{
    int iValue;

    if (_stricmp(szOnOff, "OFF") == 0) {
        g_ucDftSynchro = C_NoSynchro;
    }
    else {
        if (_stricmp(szOnOff, "ON") == 0) {
            iValue = atoi(szNbTrame);
            if (iValue >= C_AutoSynchro && iValue <= C_MaxFrameSynchro) {
                g_ucDftSynchro = (unsigned char)iValue;
            }
        }
    }
    iValue = atoi(szPctLowLimit);
    if (iValue >= 0 && iValue <= 0x64) {
        g_ucSynchroLowLimit = (unsigned char)iValue;
    }
}

void __cdecl GLD_PC_fn_vRestartFrameTimer(void)
{
    if (GLD_gs_wTimerForSmoothSyncro == 0xBEEFu) {
        unsigned long ulFrequency;

        GLD_gs_wTimerForSmoothSyncro = fn_wTimerCreate(C_wTimerFrequencyMedium);
        TMR_fn_wGetTimerFrequency(GLD_gs_wTimerForSmoothSyncro, &ulFrequency);

        GLD_g_fTimerRatio = 1000.0f / (float)ulFrequency;
    }

    GLD_PC_s_ulSmoothWaitFrames = 0;
    GLD_PC_s_bSmoothWaitArmed = 0;
    TMR_fn_wResetTimer((short)GLD_gs_wTimerForSmoothSyncro);
    TMR_fn_wStartTimer((short)GLD_gs_wTimerForSmoothSyncro);
}

long __cdecl GLD_fn_lComputeWaitFrameForSmoothSynchro(long lMode)
{
    stTimerCount  stCount;
    unsigned long ulNbFrames;

    fn_wTimerRead(GLD_gs_wTimerForSmoothSyncro, &stCount);
    if (stCount.m_ulHighPart == 0)
    {
        if ((unsigned char)lMode != 0)
            ulNbFrames = (stCount.m_ulLowPart + GLI_g_ulFrameLength) / GLI_g_ulFrameLength;
        else
            ulNbFrames = (stCount.m_ulLowPart + (GLI_g_ulFrameLength >> 1)) / GLI_g_ulFrameLength;

        if ((ulNbFrames > 1) && (ulNbFrames < 6))
        {
            GLD_PC_s_bSmoothWaitArmed = 1;
            GLD_PC_s_ulSmoothWaitFrames = (long)GLI_g_stCaps.xRefreshRate * 15;
        }

        if ((GLD_PC_s_bSmoothWaitArmed != 0) && (ulNbFrames == 1))
        {
            if (--GLD_PC_s_ulSmoothWaitFrames == 0)
                GLD_PC_s_bSmoothWaitArmed = 0;
            return 2;
        }
    }
    return 1;
}

void __cdecl GLD_vSimulateFlipSynchroWithoutVSync(long lFrameCount)
{
    stTimerCount  stCount;
    unsigned long ulTarget;

#ifdef RAYMAN2_REGRESS
    /* The regression run's clock is virtual and stands still within a frame: the wait for the
     * next flip would never end. Frame pacing has no meaning there. */
    if (REGRESS_fn_bActive())
        return;
#endif /* RAYMAN2_REGRESS */

    fn_wTimerRead(GLD_gs_wTimerForSmoothSyncro, &stCount);
    ulTarget = GLI_g_ulFrameLength * lFrameCount - stCount.m_ulLowPart % GLI_g_ulFrameLength;
    if ((stCount.m_ulHighPart == 0) && (stCount.m_ulLowPart > 0) && ((float)ulTarget * GLD_g_fTimerRatio < 500.0f))
    {
        ulTarget += stCount.m_ulLowPart;
        do
        {
            fn_wTimerRead(GLD_gs_wTimerForSmoothSyncro, &stCount);
        }
        while ((stCount.m_ulLowPart < ulTarget) && (stCount.m_ulHighPart == 0));
    }
}

static long GLD_PC_s_lVerticalSync = 1;

void __cdecl GLD_PC_vSetVerticalSync(long lVerticalSync)
{
    GLD_PC_s_lVerticalSync = (lVerticalSync == GLD_PC_C_lVerticalSyncLowLatency) ? lVerticalSync
                           : (lVerticalSync ? 1 : 0);
}

long __cdecl GLD_PC_lGetVerticalSync(void)
{
    return GLD_PC_s_lVerticalSync;
}

long __cdecl GLD_PC_lGetVerticalSyncInEffect(void)
{
    return GLI_PC_fn_lGetHighFrameRate() ? GLD_PC_s_lVerticalSync : 1;
}

BOOL GLD_bFlipDeviceWithSynchro(GLD_tdhDevice hDev_unused, enum Synchro eSynchro_unused)
{

    GLD_RenderingCounter++;

    g_bGLDBlockSwaping = 1;
    while (g_bGLDSwapInProgress)
        ;

    if (GLI_PC_fn_lGetHighFrameRate())
        GLD_PC_vWaitFrameLimit();
    {
        void (__cdecl *pfnDrvFlip)(void) =
            (void (__cdecl *)(void))GLI_DRV_g_vFlipDeviceWithSyncro;
        pfnDrvFlip();
    }

    g_bGLDBlockSwaping = 0;

    TMR_fn_wResetTimer((short)GLD_gs_wTimerForSmoothSyncro);
    TMR_fn_wStartTimer((short)GLD_gs_wTimerForSmoothSyncro);

    return TRUE;
}

BOOL GLD_bSetViewportPosition(GLD_tdhDevice hNotUsed, GLD_tdhViewport hVP, GLD_tdpstViewportAttributes pstViewAttrib)
{
    GLD_tdhDevice   hDev    = -1;
    GLD_tdhViewport hOldVP  = -1;
    GLD_tdpstDevice   p_stDev;
    GLD_tdpstViewport pstView;

    g_bGLDBlockSwaping = 1;
    if (g_bGLDSwapInProgress != 0) {
        for (;;) {   }
    }
    hDev = M_GLD_ParentDeviceHandle( hVP );
    p_stDev = GLD_pGetDevice(hDev);
    hOldVP = M_GLD_OldViewportHandle( hVP );
    pstView = GLD_pGetViewport(hDev, hOldVP);
    memset(pstView, 0, sizeof(GLD_tdstViewport));
    memcpy(&pstView->stViewAttrib, pstViewAttrib, sizeof(GLD_tdstViewportAttributes));
    fn_vUpdateViewportSizesInPixels(p_stDev, pstView);
    pstView->stViewAttrib.p_cVirtualScreen = NULL;
    pstView->stViewAttrib.lPitch = -1;
    memcpy(pstViewAttrib, &pstView->stViewAttrib, sizeof(GLD_tdstViewportAttributes));
    g_bGLDBlockSwaping = 0;
    return TRUE;
}

BOOL GLD_bDeleteViewport(GLD_tdhDevice hNotUsed, GLD_tdhViewport hVP)
{
    GLD_tdhDevice       hDev;
    GLD_tdhViewport     hOldVP;
    GLD_tdpstDevice     p_stDev;
    GLD_tdpstViewport   pstView;

    g_bGLDBlockSwaping = 1;
    if (g_bGLDSwapInProgress != 0) {
        for (;;) {   }
    }

    hDev = M_GLD_ParentDeviceHandle( hVP );
    p_stDev = GLD_pGetDevice(hDev);
    hOldVP = M_GLD_OldViewportHandle( hVP );
    pstView = GLD_pGetViewport(hDev, hOldVP);

    memset(pstView, 0xCC, sizeof(GLD_tdstViewport));

    Mmg_fn_v_SetModeAlloc(g_ucGLDModuleId, E_ucDynamic, Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));
    fn_vGenFree(pstView, Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));

    p_stDev->pstViewports[hOldVP] = NULL;

    g_bGLDBlockSwaping = 0;
    return TRUE;
}

BOOL GLD_bDeleteDevice(short hDev)
{
    GLD_tdpstDevice pDevice;
    GLD_tdhViewport hVP;

    pDevice = GLD_pGetDevice(hDev);

    if (g_bGLDSwapInProgress == 0) {
        for (hVP = 0; hVP < C_NB_MAX_VPT_IN_DEV; hVP++) {
            if (pDevice->pstViewports[hVP]) {
                memset(pDevice->pstViewports[hVP], 0xCC, sizeof(GLD_tdstViewport));
                pDevice->pstViewports[hVP] = NULL;
            }
        }
    }

    memset(pDevice, 0xCC, sizeof(GLD_tdstDevice));

    Mmg_fn_v_SetModeAlloc(g_ucGLDModuleId, E_ucDynamic, Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));
    fn_vGenFree(pDevice, Mmg_fn_ucGiveChannelId(MMG_fn_ulGetCurrentThreadId(), 0));

    g_pstGLDDevices[hDev] = NULL;
    return TRUE;
}

/* the driver stops drawing (the game goes to the background) or draws again */
BOOL GLD_bActivateDevice(GLD_tdhDevice hDev, BOOL bActive)
{
    GLD_tdpstDevice p_stDev = GLD_pGetDevice(hDev);

    if (!p_stDev) {
        return FALSE;
    }
    GLI_DRV_g_vActivateGli(p_stDev->stDevAttrib.hNormalModeWnd, bActive);
    return TRUE;
}

unsigned long __cdecl GLI_fn_lIsFullScreenMode(void);

unsigned long __cdecl GLI_fn_lDisplayModeWidth(void);

unsigned long __cdecl GLI_fn_lDisplayModeHeight(void);

/* 0x00421420 */
BOOL __cdecl GLD_fn_bChangeDeviceDisplayMode(GLD_tdhDevice hDev)
{
    GLD_tdstDeviceAttributes stDevAttrib;
    GLD_tdpstViewport        a_pstViewports[ C_NB_MAX_VPT_IN_DEV ];
    DWORD                    dwSavedReserved;
    GLD_tdpstDevice          p_stDev;
    GLD_tdhViewport          hVP;

    p_stDev = GLD_pGetDevice(hDev);
    if (GLI_fn_lIsFullScreenMode() == 0 && p_stDev->stDevAttrib.bFullScreen == 0)
        return TRUE;
    if (GLI_fn_lIsFullScreenMode() != 0 && p_stDev->stDevAttrib.bFullScreen != 0 &&
        GLI_fn_lDisplayModeWidth() == p_stDev->stDevAttrib.dwFullScreenModeX &&
        GLI_fn_lDisplayModeHeight() == p_stDev->stDevAttrib.dwFullScreenModeY)
        return TRUE;

    stDevAttrib = p_stDev->stDevAttrib;
    memcpy(a_pstViewports, p_stDev->pstViewports, sizeof(a_pstViewports));
    dwSavedReserved = p_stDev->a7_dwPCReserved[6];
    if (g_bGLDBlockSwaping != 0) {
        for (;;) {   }
    }
    g_bGLDSwapInProgress = 1;
    stDevAttrib.dwFullScreenModeX = GLI_fn_lDisplayModeWidth();
    stDevAttrib.dwFullScreenModeY = GLI_fn_lDisplayModeHeight();

    if (GLD_bDeleteDevice(hDev) == 0) {
        g_bGLDSwapInProgress = 0;
        Erm_M_UpdateLastError(GLD, C_ucErmDefaultChannel, E_uwGLD_SDM_DeleteDeviceFailed, C_lErmNoDebugData, C_ucErmOpenInfoWindow, C_ucAllowStopForDebug, _szPersonalMsg_);
        GLD_PC_fn_vDebugReport("GLD - DevVpt", " GLD_fn_bChangeDeviceDisplayMode",
                               "GLD_bDeleteDevice failed");
        return FALSE;
    }
    if (GLD_bCreateDevice(&stDevAttrib, &hDev) == 0) {
        g_bGLDSwapInProgress = 0;
        GLD_PC_fn_vDebugReport("GLD - DevVpt", " GLD_fn_bChangeDeviceDisplayMode",
                               "GLD_bCreateDevice failed");
        return FALSE;
    }

    p_stDev = GLD_pGetDevice(hDev);
    memcpy(p_stDev->pstViewports, a_pstViewports, sizeof(a_pstViewports));
    for (hVP = C_NB_MAX_VPT_IN_DEV - 1; hVP >= 0; hVP--) {
        if (p_stDev->pstViewports[hVP]) {
            fn_vUpdateViewportSizesInPixels(p_stDev, p_stDev->pstViewports[hVP]);
        }
    }
    p_stDev->a7_dwPCReserved[6] = dwSavedReserved;
    g_bGLDSwapInProgress = 0;
    return TRUE;
}

BOOL GLD_bGiveSpecificAttributesToViewport(GLD_tdhDevice hNotUsed,
                                                    GLD_tdhViewport hVP,
                                                    void          *p_vSpecAttrib)
{
    GLD_tdhDevice   hDev    = -1;
    GLD_tdhViewport hOldVP  = -1;
    GLD_tdpstViewport pstView;

    hDev = M_GLD_ParentDeviceHandle(hVP);

    GLD_pGetDevice(hDev);

    hOldVP = M_GLD_OldViewportHandle(hVP);
    pstView = (GLD_tdpstViewport)GLD_pGetViewport(hDev, hOldVP);
    pstView->stViewAttrib.p_vSpecificToXD = p_vSpecAttrib;

    return TRUE;
}

/* 0x00421620 */
BOOL GLD_bSetBackgroundColorForDevice(GLD_tdhDevice hDev,
                                              COLORREF crRGBA)
{
    (void)hDev;
    GLD_PC_s_ulBackgroundColor = crRGBA;
    return TRUE;
}

BOOL GLD_bReleaseViewportAndDevice(short hDev, short hVP)
{

    /* the callee takes shorts: the handles themselves (no 8-byte read of a short on x86_64 Linux) */
    GLD_bDeleteViewport(hDev, hVP);

    {
        unsigned long ulBusy = g_bGLDSwapInProgress;
        g_bGLDBlockSwaping = 1;
        if (ulBusy != 0) {
            for (;;) {   }
        }
    }

    GLD_bDeleteDevice((short)hDev);
    return TRUE;
}

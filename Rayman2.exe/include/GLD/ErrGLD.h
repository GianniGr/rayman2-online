#ifndef __GLD_ERRGLD_H__
#define __GLD_ERRGLD_H__

typedef enum e_uwGLDErrNumber_{
	E_uwGLDFatalErr,

    E_uwGLD_CD_DDCreateFailed,
    E_uwGLD_CD_DDQueryInterfaceFailed,
    E_uwGLD_CD_DDSetCoopLevelFailed,
    E_uwGLD_CD_DDSetDisplayModeFailed,
    E_uwGLD_CD_DDCreatePrimSurfFailed,
    E_uwGLD_CD_DDCreateClipperFailed,
    E_uwGLD_CD_DDSetClipperWndFailed,
    E_uwGLD_CD_DDSetClipperSurfFailed,
    E_uwGLD_CD_MaxNumberReached,
    E_uwGLD_CD_NotEnoughMemForDev,
    E_uwGLD_CD_DDGetBackBufferFailed,
    E_uwGLD_CD_DDGetSurfDescFailed,
    E_uwGLD_CD_DDCreateOffBufFailed,
    E_uwGLD_CD_NotEnoughMemForZBuf,

    E_uwGLD_ADTW_DeviceInFullScrMode,
    E_uwGLD_ADTW_DDReleaseBufFailed,
    E_uwGLD_ADTW_DDCreateOffBufFailed,
    E_uwGLD_ADTW_NotEnoughMemForZBuf,

    E_uwGLD_FD_DDRestoreSurfFailed,
    E_uwGLD_FD_DDFlipFailed,
    E_uwGLD_FD_DDBlitFailed,

    E_uwGLD_DD_DestroyDDObjFailed,

    E_uwGLD_SDM_AnotherDevInFScrMode,
    E_uwGLD_SDM_NotEnoughMemForSwap,
    E_uwGLD_SDM_DeleteDeviceFailed,
    E_uwGLD_SDM_CreateDeviceFailed,

    E_uwGLD_CV_DDRestoreSurfFailed,
    E_uwGLD_CV_DDBltFailed,

    E_uwGLD_RWTV_DDRestoreSurfFailed,
    E_uwGLD_RWTV_DDLockFailed,

    E_uwGLD_WTVF_DDUnlockFailed,

    E_uwGLD_CRV_MaxNumberReached,
    E_uwGLD_CRV_NotEnoughMemForVpt,

    E_uwGLD_SMF_BadMonitorFrequency,

	E_uwGLD_RCFR_CreateTimerFailed,

    E_uwGLD_IMRO_NotEnoughMemoryForMRO,

    E_uwGLD_CRFD_MaxNumberOfRastersReached,
    E_uwGLD_CRFD_NotEnoughMemForRaster,

    E_uwGLD_DRFD_DDRestoreSurfFailed,
    E_uwGLD_DRFD_DDLockFailed,
    E_uwGLD_DRFD_DDUnlockSurfFailed,

    E_uwGLD_LP_DDCreateFailed,
    E_uwGLD_LP_DDQueryInterfaceFailed,
    E_uwGLD_LP_DDSetCoopLevelFailed,
    E_uwGLD_LP_MaxNumberOfPicReached,
    E_uwGLD_LP_NotEnoughMemForPic,
    E_uwGLD_LP_LoadBitmapFailed,

    E_uwGLD_RFPF_DDUnlockSurfFailed,

    E_uwGLD_RRFP_ReloadBitmapFailed,
    E_uwGLD_RRFP_DDLockFailed,
    E_uwGLD_RRFP_DDRestoreSurfFailed,
	E_uwGLDStartOfWarning,

    E_uwGLD_CLD_EraseSurfaceFailed,

    E_uwGLD_CD_InitTimerLibFailed,

    E_uwGLDWarningCanNotFree,
	E_uwGLDErrNumber
} e_uwGLDErrNumber;

#endif

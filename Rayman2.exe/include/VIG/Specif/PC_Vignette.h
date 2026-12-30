#ifndef __VIG_PC_VIGNETTE_H__
#define __VIG_PC_VIGNETTE_H__

#define VIG_PC_C_lVignetteWidth     0x280
#define VIG_PC_C_lVignetteHeight    0x1e0

extern unsigned short VIG_g_hGLDDevice;            /* 0x004B9AAC */

extern unsigned short VIG_g_hGLDViewport;          /* 0x004B9AB0 */

extern void          *GLI_PC_g_hOverlaySemaphore;          /* 0x004B9AB4 */

extern unsigned char *VIG_g_p_ucTmpBuffer;    /* 0x004B9AB8 */

extern struct FIL_tdstConcatFile_ *VIG_g_hConcatVignetteFile; /* 0x004B9ABC */

struct GLI_PC_stProgressUi;
void __cdecl VIG_fn_vSetPointToMemoryBuffer(struct GLI_PC_stProgressUi *p_stUi,
                                         int x,
                                         int y,
                                         float *p_xBlendDesc);

/* 0x0045f530 */
void __cdecl VIG_fn_vRefreshBarToVignette(struct GLI_PC_stProgressUi *p_stUi,
                                     unsigned int old_progress,
                                     unsigned int new_progress);

/* 0x0045f420 */
void __cdecl VIG_fn_vAddBarToVignette(struct GLI_PC_stProgressUi *p_stUi);

/* 0x0045eed0 */
void __cdecl VIG_fn_vDisplayBarToVignette(struct GLI_PC_stProgressUi *p_stUi);

/* 0x0045efb0 */
void __cdecl GLI_RefreshUiSurfaceUnsynchronized(struct GLI_PC_stProgressUi *p_stUi);

char *        __cdecl GLI_PC_fn_szStristr(char *szHaystack, char *szNeedle);

/* 0x004A4024 */
extern unsigned char g_ucVIGModuleId;

void __cdecl VIG_fn_vFirstInit(void);                        /* 0x0045EC20 */

void __cdecl GLI_PC_fn_vSetOverlayDevice(unsigned short p_uArg1,
                              unsigned short p_uArg2,
                              void *h_pGdiHandle);

void __cdecl VIG_fn_vRefreshActualVignette(void);

void __cdecl VIG_fn_vInitVignette(void);

void __cdecl VIG_fn_vDisplayVignette(struct GLI_PC_stProgressUi *p_stUiObject);

void __cdecl VIG_fn_vLoadBMPVignette(struct GLI_PC_stProgressUi *p_stUiObject, char *p_szName, int iFmt); /* 0x0045f880 */

void __cdecl VIG_fn_vFreeVignette(struct GLI_PC_stProgressUi *p_stUiObject);                          /* 0x0045fc70 */

void __cdecl VIG_fn_vPreLoadVignetteInStructure(struct GLI_PC_stProgressUi *p_stUiObject, char *p_szName, long lMode);  /* 0x0045fc20 */

void __cdecl VIG_fn_vLoadVignetteInStructure(struct GLI_PC_stProgressUi *p_stUiObject, char *p_szName, int iFmt);   /* 0x0045fbf0 */

/* 0x00493300 */
void __cdecl VIG_fn_vOpenBigFileVignette(char *path);

/* 0x0045EDA0 */
void __cdecl VIG_fn_vCloseBigFileVignette(void);

#endif

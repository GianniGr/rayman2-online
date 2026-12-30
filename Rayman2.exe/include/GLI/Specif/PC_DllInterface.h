#ifndef __GLI_SPECIF_PC_DLLINTERFACE_H__
#define __GLI_SPECIF_PC_DLLINTERFACE_H__

/* 0x00504840 */
extern void (*GLI_DRV_g_xInitDriver)(void *hWnd, unsigned long ulWidth,
    unsigned long ulHeight, unsigned long ulBpp);

void          __cdecl GLI_fn_vDrawMirror(int bDetected); /* 0x00422000 */

void __cdecl GLI_vWrite16bBitmapToBackBuffer(void *p_vBuffer, long lPitch, long lHeight,
                                                   long lArg4, long lArg5, long lArg6, long lArg7);

#endif

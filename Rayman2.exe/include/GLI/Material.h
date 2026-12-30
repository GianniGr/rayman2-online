#pragma once

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"

struct GEO_tdstColor_;
struct GLI_tdstTexture_;

void __cdecl GLI_xCreateMaterial( ACP_tdxHandleOfMaterial *p_hMaterial ) ;                                   /* 0x004245F0 */

void __cdecl GLI_xDuplicateMaterial( ACP_tdxHandleOfMaterial *p_hDest, ACP_tdxHandleOfMaterial p_hSource ) ; /* 0x00424770 */

void __cdecl GLI_xSetMaterialAmbientCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor ) ;  /* 0x00424860 */
void __cdecl GLI_xGetMaterialAmbientCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor ) ;  /* 0x00424890 */

void __cdecl GLI_xSetMaterialDiffuseCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor ) ;  /* 0x00424920 */
void __cdecl GLI_xGetMaterialDiffuseCoef( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor ) ;  /* 0x00424950 */

void __cdecl GLI_xSetMaterialSpecularCoef( ACP_tdxHandleOfMaterial hMaterial, long lSpecularExponent, struct GEO_tdstColor_ *p_stColor ) ;   /* 0x00424980 */
void __cdecl GLI_xGetMaterialSpecularCoef( ACP_tdxHandleOfMaterial hMaterial, long *p_lSpecularExponent, struct GEO_tdstColor_ *p_stColor ) ; /* 0x004249B0 */

/* 0x00426F50 */
void __cdecl GLI_xGetMaterialType( ACP_tdxHandleOfMaterial  hMaterial, unsigned long *xMType );
void __cdecl GLI_xSetMaterialType( ACP_tdxHandleOfMaterial  hMaterial, unsigned long xMType );

void __cdecl GLI_xSetMaterialTexture( ACP_tdxHandleOfMaterial hMaterial, struct GLI_tdstTexture_ *p_stTexture );   /* 0x00424A00 */
void __cdecl GLI_xGetMaterialTexture( ACP_tdxHandleOfMaterial hMaterial, struct GLI_tdstTexture_ **p_stTexture );  /* 0x00424A40 */

void __cdecl GLI_xSetMaterialColor( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor );  /* 0x004248C0 */
void __cdecl GLI_xGetMaterialColor( ACP_tdxHandleOfMaterial hMaterial, struct GEO_tdstColor_ *p_stColor );  /* 0x004248F0 */

void __cdecl GLI_vSetMaterialAsChromed ( ACP_tdxHandleOfMaterial hMaterial , long bChromed );  /* 0x004249E0 */

void __cdecl GLI_xSetMaterialTextureScrollingOnOff( ACP_tdxHandleOfMaterial hMaterial,long bSwitch);   /* 0x00424B10 */
void __cdecl GLI_xSetMaterialTextureScrollingCoef( ACP_tdxHandleOfMaterial hMaterial , long lNumberOfTexture , long bSwitch , MTH_tdxReal fUSpeed , MTH_tdxReal fVSpeed ) ;   /* 0x00424A50 */
void __cdecl GLI_xSetMaterialTextureDecalage( ACP_tdxHandleOfMaterial hMaterial , long lNumberOfTexture , long bSwitch , MTH_tdxReal fUSpeed , MTH_tdxReal fVSpeed ) ;       /* 0x00424AA0 */
void __cdecl GLI_xGetMaterialTextureScrollingCoef( ACP_tdxHandleOfMaterial hMaterial , long lNumberOfTexture , long *p_bSwitch , MTH_tdxReal *p_fUSpeed , MTH_tdxReal *p_fVSpeed );   /* 0x00424AF0 */

long __cdecl GLI_lGetMaterialNumberOfAnimatedTexture( ACP_tdxHandleOfMaterial hMaterial );   /* 0x00424B40 */

void __cdecl GLI_vLockAnimatedTexture(ACP_tdxHandleOfMaterial _hMaterial);     /* 0x00424BB0 */
void __cdecl GLI_vUnLockAnimatedTexture(ACP_tdxHandleOfMaterial _hMaterial);   /* 0x00424BC0 */
void __cdecl GLI_vSetCurrentAnimatedTextureNumber( ACP_tdxHandleOfMaterial hMaterial, long lTextureNumber );     /* 0x00424B80 */
long __cdecl GLI_lGetCurrentAnimatedTextureNumber( ACP_tdxHandleOfMaterial hMaterial );                        /* 0x00424B50 */

void *__cdecl GLI_pGetVisualMaterialForLetter(int c);   /* 0x00424E90 */

void __cdecl GLI_xRefreshAnimatedTexture( ACP_tdxHandleOfMaterial hMaterial );   /* 0x00424C00 */

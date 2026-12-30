#ifndef __GAMEMAT_H__
#define __GAMEMAT_H__

#define GMT_M_hGetVisualMaterial(_handle) \
((_handle)->hVisualMaterial)

#define GMT_M_vSetVisualMaterial(_hGameMat,_hVisualMat) \
{ (_hGameMat)->hVisualMaterial=(_hVisualMat); }

#define GMT_M_hGetMechanicsMaterial(_handle) \
((_handle)->hMechanicsMaterial)

#define	GMT_M_vSetMechanicsMaterial(_hGameMat,_hMechanicsMat) \
{ (_hGameMat)->hMechanicsMaterial=(_hMechanicsMat); }

#define GMT_M_hGetSoundMaterial(_handle) \
((_handle)->hSoundMaterial)

#define	GMT_M_vSetSoundMaterial(_hGameMat,_hSoundMat) \
{ (_hGameMat)->hSoundMaterial=(_hSoundMat); }

#define GMT_M_hGetCollideMaterial(_handle) \
((_handle)->hCollideMaterial)

#define	GMT_M_vSetCollideMaterial(_hGameMat,_hCollideMat) \
{ (_hGameMat)->hCollideMaterial=(_hCollideMat); }

#define GMT_M_wGetTypeOfCollideMaterial(_handle) \
((_handle)->wTypeOfZone)

#define GMT_M_vSetTypeOfCollideMaterial(_hCollideMat,_wType) \
{ (_hCollideMat)->wTypeOfZone=(_wType); }

#define GMT_M_wGetCollideMaterialIdentifier(_hCollideMat) \
((_hCollideMat)->xIdentifier)

#define	GMT_M_vSetCollideMaterialIdentifier(_hCollideMat,_wIdentifier) \
{ (_hCollideMat)->xIdentifier=(_wIdentifier); }

#undef __GMTFUNCTIONPOINTERS_EXTERN
#ifndef __DeclareGlobalFunctionPointersVariableGmt_h__
#define __GMTFUNCTIONPOINTERS_EXTERN extern
#else
#define __GMTFUNCTIONPOINTERS_EXTERN
#endif

__GMTFUNCTIONPOINTERS_EXTERN GMT_tdxHandleToGameMaterial (* GMT_p_fn_hVirtualCreate)(void)
#ifdef __DeclareGlobalFunctionPointersVariableGmt_h__
=NULL
#endif
;

__GMTFUNCTIONPOINTERS_EXTERN void (* GMT_p_fn_vVirtualDestroy)(GMT_tdxHandleToGameMaterial _hOld)
#ifdef __DeclareGlobalFunctionPointersVariableGmt_h__
=NULL
#endif
;

__GMTFUNCTIONPOINTERS_EXTERN void (* GMT_p_fn_vVirtualCopy)(GMT_tdxHandleToGameMaterial _hDst,
															GMT_tdxHandleToGameMaterial _hSrc)
#ifdef __DeclareGlobalFunctionPointersVariableGmt_h__
=NULL
#endif
;

#endif

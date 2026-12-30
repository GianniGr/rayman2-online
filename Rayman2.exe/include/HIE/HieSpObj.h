#ifndef RAYMAN2_HIE_HIESPOBJ_H
#define RAYMAN2_HIE_HIESPOBJ_H

#include "acp_base.h"
#include "HDL/HDL.h"
#include "MTH/MTH3D.h"
#include "POS.h"
#include "LST/LstDef2.h"
#include "SPO/HieHand.h"
#include "SPO/HieDef.h"
#include "SPO/HieConst.h"

extern ACP_tdxIndex	g_xFixIndex;

typedef union HIE_tduLinkedObject_
{
	struct HIE_tdstSuperObject_					* p_stSuperObject;
	struct GEO_tdstGeometricObject_				* p_stGeometricObject;
	struct PO_tdstPhysicalObject_				* p_stPhysicalObject;
	struct IPO_tdstInstanciatedPhysicalObject_	* p_stInstanciatedPhysicalObject;
	struct SECT_tdstSector_						* p_stSector;
	struct tdstEngineObject_					* p_stCharacter;
	struct GLI_tdstLight_						* p_stLight;
	void* p_Void;
} HIE_tduLinkedObject;

typedef struct HIE_tdstSuperObject_
{

	unsigned long 								ulTypeOfLinkedObject;

	HIE_tduLinkedObject							hLinkedObject;
	LST2_M_DynamicParentDeclaration(struct HIE_tdstSuperObject_*)
	LST2_M_DynamicChildDeclaration(struct HIE_tdstSuperObject_*, struct HIE_tdstSuperObject_*)
	GEO_tdxHandleToMatrix						hLocalMatrix;
	GEO_tdxHandleToMatrix						hGlobalMatrix;
	long										lLastComputeFrame;
	long										lDrawModeMask;
	unsigned long								ulFlags;

	void *										hBoundingVolume;

	MTH_tdxReal									fTransparenceLevel;

	MTH3D_tdstVector							stSemiLookAtVector ;

} HIE_tdstSuperObject;

#undef __HIE_EXTERN
#define __HIE_EXTERN extern

__HIE_EXTERN long HIE_gs_lCurrentFrame ;

static __inline struct HIE_tdstSuperObject_ *HIE_fn_hGetElementFromSuperObjectTab(struct HIE_tdstSuperObject_ *_hTab, long _lIndex)
{
	return _hTab+_lIndex;
}

static __inline long HIE_fn_hGetIndexFromSuperObjectTabAndElement(struct HIE_tdstSuperObject_ *_hTab, struct HIE_tdstSuperObject_ *_hElement)
{
	return _hElement-_hTab;
}

static __inline ACP_tdxIndex HIE_fn_xGetNumberOfElementInFixViewport ()
{
	return (g_xFixIndex) ;
}

static __inline struct HIE_tdstSuperObject_ *HIE_fn_hGetSuperObjectFather(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_hGetSuperObjectFather(_hSprObj);
}

static __inline struct HIE_tdstSuperObject_ *HIE_fn_hGetSuperObjectNextBrother(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_hNextChild(_hSprObj);
}

static __inline struct HIE_tdstSuperObject_ *HIE_fn_hGetSuperObjectFirstChild(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_hFirstChild(_hSprObj);
}

static __inline void HIE_fn_vSuperObjectAddTail(struct HIE_tdstSuperObject_ *_hNewFather, struct HIE_tdstSuperObject_ *_hSprObj)
{
	HIE_M_vAddTail(_hNewFather, _hSprObj);
}

static __inline void HIE_fn_vSuperObjectAddHead(struct HIE_tdstSuperObject_ *_hNewFather, struct HIE_tdstSuperObject_ *_hSprObj)
{
	HIE_M_vAddHead(_hNewFather, _hSprObj);
}

static __inline long HIE_fn_lGetNumberOfChildren(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_lGetNumberOfChildren(_hSprObj);
}

static __inline unsigned long HIE_fn_ulGetSuperObjectType(struct HIE_tdstSuperObject_ *_hSprObj)
{
    return HIE_M_xGetSuperObjectMember(_hSprObj,ulTypeOfLinkedObject);
}

static __inline HIE_tdxHandleToVoid HIE_fn_hGetSuperObjectObject(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_xGetSuperObjectMember(_hSprObj,hLinkedObject.p_Void);
}

static __inline GEO_tdxHandleToMatrix HIE_fn_hGetSuperObjectGlobalMatrix(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_xGetSuperObjectMember(_hSprObj,hGlobalMatrix);
}

static __inline GEO_tdxHandleToMatrix HIE_fn_hGetSuperObjectMatrix(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_xGetSuperObjectMember(_hSprObj,hLocalMatrix);
}

static __inline long HIE_fn_lGetSuperObjectDrawMask(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return HIE_M_xGetSuperObjectMember(_hSprObj, lDrawModeMask);
}

static __inline void HIE_fn_vSetSuperObjectDrawMask(struct HIE_tdstSuperObject_ *_hSprObj, long _lDrawMask)
{
	HIE_M_vSetSuperObjectMember(_hSprObj,lDrawModeMask, _lDrawMask);
}

static __inline void HIE_fn_SO_vSetFlags( struct HIE_tdstSuperObject_ *_hSO, unsigned long _ulFlags )
{
	_hSO->ulFlags = _ulFlags;
}

static __inline unsigned long HIE_fn_SO_ulGetFlags( struct HIE_tdstSuperObject_ *_hSO )
{
	return _hSO->ulFlags;
}

static __inline ACP_tdxBool HIE_fn_SO_bIsSuperimposed(struct HIE_tdstSuperObject_ *_hSO)
{
    return (ACP_tdxBool)(_hSO->ulFlags & HIE_C_Flag_ulSuperimposed);
}

static __inline ACP_tdxBool HIE_fn_SO_bIsNotPickable(struct HIE_tdstSuperObject_ *_hSO)
{
    return (ACP_tdxBool)(_hSO->ulFlags & HIE_C_Flag_ulNotPickable);
}

static __inline ACP_tdxBool HIE_fn_SO_bIsHidden(struct HIE_tdstSuperObject_ *_hSO)
{
    return (ACP_tdxBool)(_hSO->ulFlags & HIE_C_Flag_ulHidden);
}

static __inline ACP_tdxBool HIE_fn_SO_bCheckChildren (struct HIE_tdstSuperObject_ *_hSO)
{
	return (ACP_tdxBool)((_hSO->ulFlags & HIE_C_Flag_ulCheckChildren) >> 8);
}

static __inline ACP_tdxBool HIE_fn_SO_bHasABoxBoundingVolume(struct HIE_tdstSuperObject_ *_hSO)
{
	return (ACP_tdxBool)(_hSO->ulFlags & HIE_C_Flag_ulTypeOfBoundingVolume);
}

static __inline ACP_tdxBool HIE_fn_SO_bHasNoTransformationMatrix(struct HIE_tdstSuperObject_ *_hSO)
{
	return (ACP_tdxBool) (_hSO->ulFlags & HIE_C_Flag_ulNoTransformationMatrix);
}

static __inline void * HIE_fn_hGetSuperObjectBoundingVolume(struct HIE_tdstSuperObject_ *_hSprObj)
{
		return (HIE_M_xGetSuperObjectMember(_hSprObj, hBoundingVolume));
}

static __inline void HIE_fn_vSetSuperObjectBoundingVolume(struct HIE_tdstSuperObject_ *_hSprObj, void * _hVolume)
{
	HIE_M_vSetSuperObjectMember(_hSprObj, hBoundingVolume, _hVolume);
}

static __inline unsigned char HIE_fn_bGetSuperObjectExcluLight(struct HIE_tdstSuperObject_ *_hSprObj)
{
	return (unsigned char)((_hSprObj->ulFlags & HIE_C_Flag_ExcluLight) >> 16);
}

static __inline ACP_tdxBool HIE_fn_bIsGlobalMatrixValid(struct HIE_tdstSuperObject_ *_hSprObj)
{
	long lFrame;

	lFrame = HIE_M_xGetSuperObjectMember(_hSprObj,lLastComputeFrame);
	return (ACP_tdxBool) (lFrame == HIE_gs_lCurrentFrame || lFrame == HIE_C_lCounterNotValid);
}

static __inline void HIE_fn_vValidateGlobalMatrix(struct HIE_tdstSuperObject_ *_hSprObj)
{
	HIE_M_vSetSuperObjectMember(_hSprObj, lLastComputeFrame, HIE_gs_lCurrentFrame);
}

static __inline long HIE_fn_lGetGlobalMatrixFrameCounter(void)
{
	return HIE_gs_lCurrentFrame;
}

static __inline MTH_tdxReal HIE_fn_fGetSuperObjectTransparenceLevel(struct HIE_tdstSuperObject_ *_hSuperObj)
{
	return( HIE_M_xGetSuperObjectMember( _hSuperObj,fTransparenceLevel ) );
}

static __inline void HIE_fn_vSetSuperObjectTransparenceLevel(struct HIE_tdstSuperObject_ *_hSuperObj, MTH_tdxReal _fTransparenceLevel)
{
	HIE_M_vSetSuperObjectMember( _hSuperObj,fTransparenceLevel,_fTransparenceLevel );
}

#include "SPO/HieMacro.h"

#endif

#include "SPO.h"

#ifndef __HIEDRW_MIRROR_H__
#define __HIEDRW_MIRROR_H__

#define HIE_M_MustBeDisplayed(_lDrawMask)  \
  (( (_lDrawMask&GLI_C_lIsNotVisibleInRealWorld)     &&   (_lDrawMask&GLI_C_lIsNotDrawingInMirror) ) || \
   ( (_lDrawMask&GLI_C_lIsNotVisibleInSymetricWorld) &&  !(_lDrawMask&GLI_C_lIsNotDrawingInMirror) ))

#define HIE_C_InheritableFlags  \
	(GLI_C_lIsNotVisibleInRealWorld|\
	 GLI_C_lIsNotVisibleInSymetricWorld|\
	 GLI_C_lCameraIsUnderWater|\
	 GLI_C_lIsNotDrawingSuperObjectBoundingVolume|\
	 GLI_C_lIsNotDrawingInMirror|\
	 GLI_C_lNotInvertBackfaces|\
	 GLI_C_lNotHideWhatIsUnderWater|\
	 GLI_C_lIsNotWired)

extern POS_tdstCompletePosition *g_p_stCurrentInCamCoordsMatrix;

/* 0x0045CDD0 */
void fn_vSendOneModuleToViewPort(GLD_tdxHandleToViewportAttributes _hVpt,
                                 HIE_tdxHandleToSuperObject   _hSprObj ,
                                 long _lDrawMask);

#endif

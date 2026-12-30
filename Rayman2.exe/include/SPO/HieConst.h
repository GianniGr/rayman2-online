#ifndef __HIECONST_H__
#define __HIECONST_H__

#define HIE_C_MaxNumberOfSPOInTheFix  32

#define HIE_C_Flag_ulNotPickable				0x00000001
#define HIE_C_Flag_ulHidden						0x00000002
#define HIE_C_Flag_ulNoTransformationMatrix		0x00000004
#define HIE_C_Flag_ulZoomInsteadOfScale			0x00000008
#define HIE_C_Flag_ulTypeOfBoundingVolume		0x00000010
#define HIE_C_Flag_ulSuperimposed				0x00000020
#define HIE_C_Flag_ulNotHitByRayTrace			0x00000040
#define HIE_C_Flag_ulNoShadowOnMe			    0x00000080
#define HIE_C_Flag_ulSemiLookAt					0x00000100
#define HIE_C_Flag_ulCheckChildren				0x00000200
#define HIE_C_Flag_ulRenderOnNearPlane			0x00000400

#define HIE_C_Flag_MagnetModification			0x00008000

#define HIE_C_Flag_ModuleTransparency			0x00010000
#define HIE_C_Flag_ExcluLight					0x00020000

#define HIE_C_ulSuperObject				0x00000001
#define HIE_C_ulActor					0x00000002
#define HIE_C_ulSector					0x00000004
#define HIE_C_ulPO						0x00000008
#define HIE_C_ulPO_Mirror				0x00000010
#define HIE_C_ulIPO						0x00000020
#define HIE_C_ulIPO_Mirror				0x00000040
#define HIE_C_ulSpecialEffect			0x00000080
#define HIE_C_ulNoAction				0x00000100
#define HIE_C_ulMirror					0x00000200
#define HIE_C_ulEDT_Geometric			0x00000400
#define HIE_C_ulEDT_Light				0x00000800
#define HIE_C_ulEDT_Waypoint			0x00001000
#define HIE_C_ulEDT_ZdD					0x00002000
#define HIE_C_ulEDT_ZdE					0x00004000
#define HIE_C_ulEDT_ZdM					0x00008000
#define HIE_C_ulEDT_ZdR					0x00010000
#define HIE_C_ulEDT_BdV					0x00020000
#define HIE_C_ulEDT_TestPoint			0x00040000

#endif

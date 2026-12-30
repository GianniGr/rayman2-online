#ifndef __GLI_DEFN_MIRROR_H__
#define __GLI_DEFN_MIRROR_H__

	#define C_lMaxLightInViewport   300

#define GLI_C_lIsNotWired							4
#define GLI_C_lIsNotGrided							8
#define GLI_C_lIsNotDrawCollideInformation			64
#define GLI_C_lIsNotForceDefaultMaterial			256
#define GLI_C_lIsTestingBackface					1024
#define GLI_C_lIsNotDrawingSuperObjectBoundingVolume 2048
#define GLI_C_lIsUseRLI								4096
#define GLI_C_lIsUseStaticLights					32768
#define GLI_C_lCameraIsUnderWater					131072
#define GLI_C_lNotForceZSorting						262144
#define GLI_C_lNotInvertBackfaces					524288
#define GLI_C_lNotHideWhatIsUnderWater				0x100000
#define GLI_C_lDrawNothing							0x200000
#define GLI_C_lIsNotChromed							0x400000
#define GLI_C_lIsNotVisibleInRealWorld				0x800000
#define GLI_C_lIsNotVisibleInSymetricWorld			0x1000000
#define GLI_C_lIsNotDrawingInMirror					0x2000000
#define GLI_C_lIsNotLightAlphaSensitive				0x4000000
#define GLI_C_lIsWriteZBuffer						0x8000000
#define GLI_C_lHasNoMirror							0x10000000
#define GLI_C_lIsNotSinusEffectOnRLI				0x20000000
#define GLI_C_lHasNotSinusEffect					0x80000000

#define GLI_C_lAllIsEnable 0xFFFFFFFF

#define ISI_tdxColorCompFac 256.f
#define ISI_tdxColorCompMax 32767
#define ISI_tdxColorCompMin -32768

typedef short ISI_tdxColorComp;

typedef struct ISI_tdstColor_
{
  ISI_tdxColorComp xRed;
  ISI_tdxColorComp xGreen;
  ISI_tdxColorComp xBlue;
  ISI_tdxColorComp xAlpha;
}ISI_tdstColor;

void          __cdecl GLI_xClearViewingList(void);                     /* 0x00504848 */

#endif

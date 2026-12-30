#ifndef __AGO__H
#define __AGO__H

#include "MTH/MTH3D.h"
#include "GLD/GLD_Pub.h"

#define MAX_JFFTXT	50

#define JFFTXT_FADEIN	0x01
#define JFFTXT_FADEOUT	0x02
#define JFFTXT_SELECTED		0x04
#define JFFTXT_AUTOFRAME	0x08
#define JFFTXT_FORCED_COLOR	0x10

/* 0x004E1080 */
typedef struct _JFFTXT_
{
	unsigned char 		*pString;
	MTH3D_tdstVector	vPos;
	unsigned char		ucTransparency;

	unsigned char   bFrozenDisplay;
	unsigned char	bWaveEffect;
	unsigned char	bOther;
	long			xEffectParameter;
	unsigned char	ucForcedColor;
	char			_pad19[0x03];
} tdst_JFFTXT;

extern void JFFTXT_vInit(void);
extern void JFFTXT_vAffiche(GLD_tdstViewportAttributes *p_stVpt);
extern void JFFTXT_vDrawString(GLD_tdstViewportAttributes *p_stVpt, tdst_JFFTXT *p);
extern void JFFTXT_vAddText(int StringNumber, MTH3D_tdstVector *p_stPosition, unsigned char *pszString, MTH_tdxReal xParameter);
extern void JFFTXT_vExtendText(int StringNumber, int ID, MTH_tdxReal xParameter);
extern void JFFTXT_vGetStringExtents(tdst_JFFTXT *p, MTH3D_tdstVector *x1, MTH3D_tdstVector *x2);
extern void JFFTXT_vModifyCaracter(int StringNumber, int Position, unsigned char newcar);
extern void JFFTXT_vModifyString(int StringNumber, unsigned char *pszString);
extern void JFFTXT_vCheckStringValidity(unsigned char *pString);

extern MTH_tdxReal	g_ffFrameTime;
extern MTH_tdxReal	g_ffLastFrameTime;
extern MTH_tdxReal	g_fTimeDifference;

extern MTH_tdxReal	g_AGO_AnimTimeScale;

extern MTH_tdxReal g_AGO_AnimTimeScale;

extern MTH_tdxReal	AGO_fGetTimeInSeconds(void);

void AGO_vInit(void);
void AGO_vDestroyPart(unsigned long ulPartNumber);

void AGO_vProcessAllParts(GLD_tdstViewportAttributes *p_stVpt);
void AGO_vProcessPart(unsigned long ulPartNumber, GLD_tdstViewportAttributes *p_stVpt);
void AGO_vAddParticle(unsigned long PartType,
					  MTH3D_tdstVector *p_stPosition,
					  MTH3D_tdstVector *p_stDirection,
					  void *hVisualMaterial,
					  MTH_tdxReal parameter);
void AGO_vDisplayGAUGES(GLD_tdstViewportAttributes *p_stVpt);

#endif

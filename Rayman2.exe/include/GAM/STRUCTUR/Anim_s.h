#if !defined(__ANIM_S_H__)
#define __ANIM_S_H__

#include "MTH/MTH3D.h"
#include "GAM/Macros.h"

#define C_ucSOUND_EVENT			0
#define C_ucMECHANIC_EVENT		1
#define C_ucGENERATE_EVENT		2
#define C_ucGENERIC_EVENT		3

#define C_ucNeverPlay     		255

#define C_ucTAKE_OBJECT_EVENT		1
#define C_ucTAKE_IN_OBJECT_EVENT	2
#define C_ucTAKE_OUT_OBJECT_EVENT	3
#define C_ucDROP_OBJECT_EVENT		4
#define C_ucTHROW_OBJECT_EVENT		5

#define C_ucEvent_User0		6
#define C_ucEvent_User1		7
#define C_ucEvent_User2		8
#define C_ucEvent_User3		9
#define C_ucEvent_User4		10
#define C_ucEvent_User5		11
#define C_ucEvent_User6		12
#define C_ucEvent_User7		13

typedef struct tdstEventInTable_
{
	void* p_xEvent;
	unsigned char ucTypeOfEvent;
	unsigned char ucPriority;
	unsigned char ucFirstCall;
	unsigned char ucPeriod;
	unsigned long ulBinaryEventId;
} tdstEventInTable;

typedef struct tdstEvent_
{
	tdstEventInTable* p_stfEventInTBL;
	unsigned short usEventNumberInTBL;
	unsigned short uwFrameNumber;
	unsigned short uwChannelNumber;
} tdstEvent;

M_BeginDeclareEnumerate( tdeTypeOfElement )
 TE_GraphicObject = 0,
 TE_SubAnimation,
 TE_EmptyObject,
 TE_Event,
 TE_Light,
 TE_Fake,
 TE_Undefined
M_EndDeclareEnumerate( tdeTypeOfElement, unsigned char )

typedef struct tdstCouple_
{
	unsigned short wChild,wFather;
} tdstCouple;

typedef struct tdstPLA_Hierarchy_
{
	unsigned long ulNbOfCouples;
	tdstCouple * d_stCouples;
} tdstPLA_Hierarchy;

#include "GAM/STRUCTUR/Specif/Elem_3d.h"

struct tdstAnim3d_;

typedef struct tdstFrame3d_
{

	struct tdstElement3d_ *p_stArrayOfElts3d;
	struct MTH3D_tdstMatrix_ *p_stAngularSpeedMatrix;
	struct MTH3D_tdstVector_ *p_stLinearSpeedVector;

	tdstPLA_Hierarchy stHierarchy;

	struct tdstAnim3d_ * p_stAnim;
	unsigned short uwFrameNumber;
	unsigned char ucMatrixUpdated;
	unsigned char ucCacheEntry;
} tdstFrame3d;

typedef struct stMorphData
{
	unsigned char ucTarget;
	unsigned char ucMorphingAmount;
	unsigned short	uwChannelNumber;
	unsigned short	uwFrameNumber;
	unsigned short	uwAlign;
} tdstMorphData;

typedef struct tdstAnim3d_
{

	unsigned short		uwNumberOfFrames;
	unsigned char		ucFrameRate;
	unsigned char		ucMaxNumberOfElements;

	struct tdstEvent_   *d_stAnimEvent;

	MTH3D_tdstVector stOffsetMatrix;

	tdstMorphData		*d_stMorphDataArray;
	unsigned short		uwNumOfA3dGENERAL;
	unsigned char		ucNumberOfEvents;
	unsigned char		ucUnused;
} tdstAnim3d;

#endif

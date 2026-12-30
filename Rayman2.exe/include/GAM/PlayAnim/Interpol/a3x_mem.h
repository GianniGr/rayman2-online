#ifndef A3X_MEM_H
#define A3X_MEM_H

#include "GAM/PlayAnim/Interpol/a3x_glob.h"
#include <stdio.h>
#include "MTH/MTH3D.h"
#include "POS.h"
#include "GAM/STRUCTUR/Anim_s.h"
#include "GAM/STRUCTUR/Specif/Elem_3d.h"

enum
{	eStackA3dGENERAL,
	eStackVertexes,
	eStackQuaternions,
	eStackHierarchies,
	eStackNTTO,
	eStackOnlyFrames,
	eStackChannels,
	eStackFrames,
	eStackFramesKF,
	eStackKeyFrames,
	eStackEvents,
	eStackMorphData,

	eStackNbMax
};

#define	M_v_ResetOneStack( uwNumStack )												\
	tdstStacks[ (uwNumStack) ].ulPosAlloc=											\
		tdstStacks[ (uwNumStack) ].ulStackPos=										\
		tdstStacks[ (uwNumStack) ].ulResetPos

extern	tdstStackInfos				tdstStacks[];

extern	tdstA3dGENERAL				*p_stA3dGENERAL;
extern	tdxVector3					*p_a3_xVectors;
extern	tdxSShortQuater4			*p_a4_xQuaternions;
extern	tdstHierarchy				*p_stHierarchies;
extern	tdstNTTO					*p_stNTTO;
extern	tdstOnlyFrame				*p_stOnlyFrames;
extern	tdstChannel					*p_stChannels;
extern	tdstFrame					*p_stFrames;
extern	tdstFrameKF					*p_stFramesKF;
extern	tdstKeyFrame				*p_stKeyFrames;
extern	tdstEvent					*p_stEvents;
extern	tdstMorphData				*p_stMorphData;

extern	MTH3D_tdstMatrix			*p_stAngularSpeedMatrix;
extern	tdstPLA_Hierarchy			*p_stHierarchy;
extern	tdstElement3d				*p_stElement3d;
extern	POS_tdstCompletePosition	*p_stPosMatrix;

extern	unsigned long	fn_ul_GetStackAlloc(	unsigned short	_uwNumStack );
extern	unsigned long	fn_ul_GetStackPos(		unsigned short	_uwNumStack );
extern	void			fn_v_AllocateOnStack(	unsigned short	uwNumStack,
												unsigned short	uwWantedSize );
extern	unsigned long	fn_ul_AllocateOnStack(	unsigned short	_uwNumStack,
												unsigned short	_uwWantedSize );
extern	void			fn_v_DeAllocateOnStack(	unsigned short	_uwNumStack,
												unsigned short	_uwSize );

extern void fn_v_UnclearPreviousLoadedAnims( void );	/* 0x004067D0 */

extern void fn_v_ClearLoadedAnims(unsigned char ucClearAll);	/* 0x004067F0 */

extern void fn_v_InitInterpol( void );	/* 0x00406820 */

extern void fn_vSetStackSize(unsigned short uwNumStack,unsigned long ulSize);

extern void fn_vAnimStackLog(FILE * fLogFile);

#endif

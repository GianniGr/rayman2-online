#ifndef GAM_H
#define GAM_H

#include <stddef.h>
#include "SPO.h"
#include "MTH/MTH3D.h"
#include "GAM/GAMLst.h"
#include "GLD/GLD_Pub.h"
#include "GLI/Vpt3D.h"
#include "FIL/FIL_Pub.h"
#include "acp_base.h"

#include "GAM/Macros.h"
#include "GAM/STRUCTUR/StdObjSt.h"
#include "GAM/Actions/StdGame.h"
#include "GAM/STRUCTUR/Objects.h"
#include "GAM/Objinit.h"
#include "GAM/GameEng.h"
#include "GAM/Always.h"
#include "GAM/STRUCTUR/Engmode.h"
#include "GAM/Basic.h"
#include "GAM/Clock.h"
#include "GAM/Initeng.h"
#include "GAM/engine.h"
#include "GAM/ia_dnm.h"

/* Fixed logic step (docs/PLAN.md "Display: frame rate decoupled from game logic"): fn_vOneTrame
   runs the steps the real time asks for (GAM_fn_ulComputeStepsToDo), then one draw. A pass of
   fn_vEngine does the step, the draw or both (both = the original frame). */
#define GAM_C_ucEnginePassStep  0x01
#define GAM_C_ucEnginePassDraw  0x02
/* A draw whose picture is not shown: a step that is not the display frame's last one still draws,
   as each original frame does, because the logic reads what the draw writes (the visibility of
   the characters, the fix viewport, the particles); nothing of it reaches the screen */
#define GAM_C_ucEnginePassHidden 0x04
extern unsigned char GAM_g_ucEnginePass;
unsigned long       GAM_fn_ulComputeStepsToDo(void);
void                GAM_fn_vSampleFrameTime(void);
MTH_tdxReal         GAM_fn_xGetBlendFactor(void);
/* The fixed step was switched on again (GLI_PC_fn_vSetHighFrameRate): it counts from now */
void                GAM_fn_vRestartSteps(void);

#endif

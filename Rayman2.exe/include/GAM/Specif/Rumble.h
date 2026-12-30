/*
 =======================================================================================
  Name        : Rumble.h
  Description : Gamepad rumble: the Dreamcast's vibration request (
                GAM/Specif/Rumble.c)

  The Dreamcast's script table has a vibration procedure the PC's lacks (console row 527).
  It gets a row past the PC's own procedures (and past the Dreamcast mode's dummy row), so
  no PC row moves.
 =======================================================================================
 */
#ifndef __RUMBLE_H__
#define __RUMBLE_H__

#include "AI.h"

/* The procedure row of the vibration request */
#if defined(RAYMAN2_DREAMCAST_LEVELS)
#define GAM_C_uwProcedureRumble     515
#else
#define GAM_C_uwProcedureRumble     514
#endif /* RAYMAN2_DREAMCAST_LEVELS */

/**********************************************************************************************/
/* Name: fn_p_stRumbleProcedure */
/* Goal: The script's vibration request (three integers: a, b, c): frequency from a, power */
/*       from b, c = 1 stops; kept for the frame's send */
/**********************************************************************************************/
extern tdstNodeInterpret *__cdecl fn_p_stRumbleProcedure(HIE_tdstSuperObject *p_SuperObjPerso,
                                                            tdstNodeInterpret *p_stTree);

/**********************************************************************************************/
/* Name: GAM_fn_vSendRumble */
/* Goal: Once per frame: the request of the frame, if any, to the gamepads */
/**********************************************************************************************/
extern void GAM_fn_vSendRumble(void);

/**********************************************************************************************/
/* Name: GAM_fn_vSetRumble, GAM_fn_lGetRumble */
/* Goal: Rumble on (1, the default) or off (0: no request reaches the gamepads, the motors */
/*       stop at once) */
/**********************************************************************************************/
extern void GAM_fn_vSetRumble(long lRumble);
extern long GAM_fn_lGetRumble(void);

/**********************************************************************************************/
/* Name: GAM_fn_vRumbleAfterLoad */
/* Goal: After a level load: the Dreamcast's vibration calls inserted in the trees of the */
/*       models that have them (GAM/Specif/RumbleSites.h), motors stopped */
/**********************************************************************************************/
extern void GAM_fn_vRumbleAfterLoad(void);

/**********************************************************************************************/
/* Name: GAM_fn_vStopRumble */
/* Goal: Motors stopped and a pending request dropped (pause) */
/**********************************************************************************************/
extern void GAM_fn_vStopRumble(void);

#endif /* __RUMBLE_H__ */

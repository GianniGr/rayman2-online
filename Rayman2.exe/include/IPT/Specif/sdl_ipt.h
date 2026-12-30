/*
 =======================================================================================
  Name        : sdl_ipt.h
  Description : Default gamepad layout of the entry actions (IPT/Specif/sdl_ipt.c)
 =======================================================================================
 */
#ifndef __SDL_IPT_H__
#define __SDL_IPT_H__

/* After the fix's entry actions are read: their pad operands set to the default gamepad
   layout (an XInput gamepad as INO/sdl_ino.c sets it out) */
extern void IPT_fn_vInitPadMapping(void);

/* The bindable actions (jump, shoot, look, camera left, camera right, strafe, menu, the J
   key's action), each a ubi.ini key of the Port Options' section */
#define IPT_C_lNbPadBind  8

/* Rebind action lBind to the pad button just pressed (ucWhichTest: IPT_C_Duplicate,
   IPT_C_Exchange, IPT_C_NoDuplicate); the new button is kept in ubi.ini */
extern unsigned char IPT_fn_bChangePadBind(long lBind, unsigned char ucWhichTest);

/* Name of the button action lBind has now ("A", "LB", ...) */
extern char *IPT_fn_szGetPadBindName(long lBind);

/* After a level is loaded: Start leaves Esc's entry in the Menu level (its pages go to the
   main menu with it) and has it in the other levels (the pause) */
extern void IPT_fn_vSetPadMenuLevel(unsigned char bMenuLevel);

/* Wait for the button of action lBind (the menu's pad page): every entry is off until a pad
   button is taken (exchange) or Esc ends the wait, and that press is released */
extern unsigned char IPT_fn_bStartPadBindWait(long lBind);

/* The action waiting for its button, -1 none */
extern long IPT_fn_lGetPadBindWait(void);

/* Each frame, after the devices are read (IPT_fn_vReadInput) */
extern void IPT_fn_vPollPadBindWait(void);

#endif /* __SDL_IPT_H__ */

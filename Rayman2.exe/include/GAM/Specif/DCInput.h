/*
 =======================================================================================
  Name        : DCInput.h
  Description : Dreamcast levels: the scripts' buttons on the PC's input
                (RAYMAN2_DREAMCAST_LEVELS, GAM/Specif/DCInput.c)
 =======================================================================================
 */
#ifndef __DCINPUT_H__
#define __DCINPUT_H__

/* Before the Dreamcast level replaces the PC reader's globals: notes the PC level's AI
   models by their model's name */
extern void fn_vDCInputNotePCModels(void);
/* After the Dreamcast globals are in place (lists linked, fix characters set): pairs the
   Dreamcast AI models with the PC's of the same name, maps each Dreamcast entry action to
   the PC's one the paired trees' button nodes name, and rewrites every rebuilt button node */
extern void fn_vDCInputMapButtons(void);
/* After the PC's input is read, each frame: the console's scripts read the pad's axes as
   analog values only (the Menu's cursor), which on the PC only a joystick sets; the arrow
   keys' entry actions set them too while the joystick is at rest */
extern void fn_vDCInputKeysToAxes(void);

#endif /* __DCINPUT_H__ */

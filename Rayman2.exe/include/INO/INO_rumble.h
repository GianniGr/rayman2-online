/*
 =======================================================================================
  Name        : INO_rumble.h
  Description : Gamepad rumble: the motors of the pads the game reads

  The original engine knows a vibration accessory only as one to detect (the console
  input module's Rumble Pak test, INO_fn_bIsRumblePakPlugged); the Dreamcast version
  drives its vibration pack from a script procedure (GAM/Specif/Rumble.c). One branch per
  platform: SDL drives the gamepad motors, the DirectInput build has none.
 =======================================================================================
 */
#ifndef __INO_RUMBLE_H__
#define __INO_RUMBLE_H__

/**********************************************************************************************/
/* Name: INO_fn_vRumble */
/* Goal: Low- and high-frequency motors of every pad port's gamepad (0 to 0xFFFF each) for */
/*       ulDuration milliseconds, or until the next call; 0 and 0 stop them */
/**********************************************************************************************/
void INO_fn_vRumble(unsigned short uwLow, unsigned short uwHigh, unsigned long ulDuration);

#endif /* __INO_RUMBLE_H__ */

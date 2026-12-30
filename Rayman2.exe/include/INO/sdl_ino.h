#pragma once
/*
 =======================================================================================
  Name        : sdl_ino.h
  Description : Input device backend through SDL

  INO/INO.c keeps the device layer (devices, historic records, key frames, demo
  readers); INO/sdl_ino.c reads the devices.

  Key codes stay DirectInput key codes (DIK_, the PC set-1 scan codes, extended keys
  with bit 7) on every target: the key values in the level data and the options file
  index the keyboard state with them (IPT).
 =======================================================================================
 */

#include "INO/INO.h"

/**********************************************************************************************/
/* Name: INO_fn_bInitSDLInput */
/* Goal: Gamepad subsystem, pad ports (one per gamepad present, at least one; gamepads */
/*       plugged in later go to a port without one), mouse wheel events. The arguments */
/*       are unused. */
/**********************************************************************************************/
short __cdecl INO_fn_bInitSDLInput(HINSTANCE hInstance, HWND hWindow);

/**********************************************************************************************/
/* Name: INO_fn_vReleaseSDLInput */
/* Goal: Gamepads closed, gamepad subsystem and wheel events released */
/**********************************************************************************************/
void __cdecl INO_fn_vReleaseSDLInput(void);

/**********************************************************************************************/
/* Name: INO_PC_wAssignDeviceSlot */
/* Goal: A device to a free slot of its type (keyboard, mouse, a pad port): read */
/*       function, caps and status set. The slot, or -1. */
/**********************************************************************************************/
short __cdecl INO_PC_wAssignDeviceSlot(INO_tdstDevice *pDevice);

/**********************************************************************************************/
/* Name: INO_PC_wReleaseDeviceSlot */
/* Goal: The slot of a device freed (its gamepad closed) */
/**********************************************************************************************/
short __cdecl INO_PC_wReleaseDeviceSlot(INO_tdstDevice *pDevice);

/**********************************************************************************************/
/* Name: INO_PC_wRefreshDeviceCaps */
/* Goal: Connected status of a device: 1 when connected */
/**********************************************************************************************/
short __cdecl INO_PC_wRefreshDeviceCaps(INO_tdstDevice *pDevice);

/**********************************************************************************************/
/* Name: INO_PC_wTranslateScanCodeToAscii */
/* Goal: Character of a key code in the current keyboard layout, no modifier applied, */
/*       0 for a key without one */
/**********************************************************************************************/
unsigned int __cdecl INO_PC_wTranslateScanCodeToAscii(unsigned int uiKey, INO_tdstDevice *pDevice);

/**********************************************************************************************/
/* Name: INO_fn_wReadMouseSDL */
/* Goal: Mouse motion since the last read, wheel and buttons into the mouse state */
/**********************************************************************************************/
short __cdecl INO_fn_wReadMouseSDL(INO_tdstDevice *pDevice);

/**********************************************************************************************/
/* Name: INO_fn_wReadJoystickSDL */
/* Goal: Gamepad axes and buttons into the joystick state; a port without a gamepad */
/*       reads as a pad at rest */
/**********************************************************************************************/
short __cdecl INO_fn_wReadJoystickSDL(INO_tdstDevice *pDevice);

/*
 =======================================================================================
  Name        : sdl_ino.c
  Description : Input devices through SDL

  INO/sdl_ino.h sends the calls of the device layer (INO/INO.c) here. The device states are
  filled as the PC's DirectInput readers fill them:

  Keyboard  SDL's keyboard state, by key code (DIK_, see sdl_ino.h) through a table to
            SDL scancodes. The keys of the active key list are those of the PC setup.
  Mouse     motion since the last read, wheel (in WHEEL_DELTA units, as DirectInput
            reports it) and four buttons (the four of DirectInput's mouse format, in
            its order: left, right, middle, X1).
  Joystick  pad ports: one per SDL gamepad present at init, at least one (DirectInput
            enumerates its joysticks once at init; the game data activates pad 0). A port
            stays when its gamepad is unplugged and reads as a pad at rest; a port without
            a gamepad takes the next one SDL adds, so gamepads plugged in later or again
            are used. SDL's mapping table gives every gamepad one layout,
            set out as DirectInput sets out an XInput gamepad: buttons A, B, X, Y,
            left and right shoulder, back, start, left and right stick; axes X/Y left
            stick, Rx/Ry right stick, range 0..65535 (DirectInput's default). The
            triggers share the Z axis there; which trigger moves it which way is
            unchecked (docs/PLAN.md), so Z stays centred. The triggers are buttons
            10 (left) and 11 (right) instead, past DirectInput's ten. The d-pad is
            DirectInput's point of view, which the PC reader does not read; here it
            moves the left stick's axes to their ends while the stick is at rest.
            IPT/Specif/sdl_ipt.c binds the entry actions to this layout.

  As with DirectInput in its foreground mode, devices give no input while the window
  does not have the keyboard focus.
 =======================================================================================
 */

#include <SDL3/SDL.h>

#include "INO/INO.h"
#include "INO/Keyboard.h"
#include "INO/Specif/PC_INO.h"
#include "IPT/IPT.h"
#include "INO/Joystick.h"
#include "INO/sdl_ino.h"

short __cdecl INO_PC_ReadMouse(INO_tdstDevice *pDevice);
short __cdecl INO_PC_ReadKeyboard(INO_tdstDevice *pDevice);
short __cdecl INO_PC_ReadJoystick(INO_tdstDevice *pDevice);
float __cdecl INO_PC_xGetMouseAxis(INO_tdstDevice *pDevice);

extern unsigned short INO_g_a_wActiveKey[];    /* INO/INO.c */
extern unsigned short INO_PC_g_uwActiveKeyCount;   /* INO/INO.c */

#define C_wMaxActiveKey   0x80
#define C_lWheelDelta     120
#define C_ucNbMouseButton 4
#define C_ucNbPadButton   10
#define C_ucNbPadTrigger  2
#define C_lAxisMax        65535
#define C_lTriggerPressed 0x2000

/* Key code (DIK_) -> SDL scancode; the PC set-1 scan codes, as SDL's own Windows table,
   except 0x45 NumLock and 0xC5 Pause, which DirectInput tells apart that way */
static const unsigned short gs_a_uwKeyToSDLScancode[256] =
{
    [0x01] = SDL_SCANCODE_ESCAPE,       [0x02] = SDL_SCANCODE_1,
    [0x03] = SDL_SCANCODE_2,            [0x04] = SDL_SCANCODE_3,
    [0x05] = SDL_SCANCODE_4,            [0x06] = SDL_SCANCODE_5,
    [0x07] = SDL_SCANCODE_6,            [0x08] = SDL_SCANCODE_7,
    [0x09] = SDL_SCANCODE_8,            [0x0A] = SDL_SCANCODE_9,
    [0x0B] = SDL_SCANCODE_0,            [0x0C] = SDL_SCANCODE_MINUS,
    [0x0D] = SDL_SCANCODE_EQUALS,       [0x0E] = SDL_SCANCODE_BACKSPACE,
    [0x0F] = SDL_SCANCODE_TAB,          [0x10] = SDL_SCANCODE_Q,
    [0x11] = SDL_SCANCODE_W,            [0x12] = SDL_SCANCODE_E,
    [0x13] = SDL_SCANCODE_R,            [0x14] = SDL_SCANCODE_T,
    [0x15] = SDL_SCANCODE_Y,            [0x16] = SDL_SCANCODE_U,
    [0x17] = SDL_SCANCODE_I,            [0x18] = SDL_SCANCODE_O,
    [0x19] = SDL_SCANCODE_P,            [0x1A] = SDL_SCANCODE_LEFTBRACKET,
    [0x1B] = SDL_SCANCODE_RIGHTBRACKET, [0x1C] = SDL_SCANCODE_RETURN,
    [0x1D] = SDL_SCANCODE_LCTRL,        [0x1E] = SDL_SCANCODE_A,
    [0x1F] = SDL_SCANCODE_S,            [0x20] = SDL_SCANCODE_D,
    [0x21] = SDL_SCANCODE_F,            [0x22] = SDL_SCANCODE_G,
    [0x23] = SDL_SCANCODE_H,            [0x24] = SDL_SCANCODE_J,
    [0x25] = SDL_SCANCODE_K,            [0x26] = SDL_SCANCODE_L,
    [0x27] = SDL_SCANCODE_SEMICOLON,    [0x28] = SDL_SCANCODE_APOSTROPHE,
    [0x29] = SDL_SCANCODE_GRAVE,        [0x2A] = SDL_SCANCODE_LSHIFT,
    [0x2B] = SDL_SCANCODE_BACKSLASH,    [0x2C] = SDL_SCANCODE_Z,
    [0x2D] = SDL_SCANCODE_X,            [0x2E] = SDL_SCANCODE_C,
    [0x2F] = SDL_SCANCODE_V,            [0x30] = SDL_SCANCODE_B,
    [0x31] = SDL_SCANCODE_N,            [0x32] = SDL_SCANCODE_M,
    [0x33] = SDL_SCANCODE_COMMA,        [0x34] = SDL_SCANCODE_PERIOD,
    [0x35] = SDL_SCANCODE_SLASH,        [0x36] = SDL_SCANCODE_RSHIFT,
    [0x37] = SDL_SCANCODE_KP_MULTIPLY,  [0x38] = SDL_SCANCODE_LALT,
    [0x39] = SDL_SCANCODE_SPACE,        [0x3A] = SDL_SCANCODE_CAPSLOCK,
    [0x3B] = SDL_SCANCODE_F1,           [0x3C] = SDL_SCANCODE_F2,
    [0x3D] = SDL_SCANCODE_F3,           [0x3E] = SDL_SCANCODE_F4,
    [0x3F] = SDL_SCANCODE_F5,           [0x40] = SDL_SCANCODE_F6,
    [0x41] = SDL_SCANCODE_F7,           [0x42] = SDL_SCANCODE_F8,
    [0x43] = SDL_SCANCODE_F9,           [0x44] = SDL_SCANCODE_F10,
    [0x45] = SDL_SCANCODE_NUMLOCKCLEAR, [0x46] = SDL_SCANCODE_SCROLLLOCK,
    [0x47] = SDL_SCANCODE_KP_7,         [0x48] = SDL_SCANCODE_KP_8,
    [0x49] = SDL_SCANCODE_KP_9,         [0x4A] = SDL_SCANCODE_KP_MINUS,
    [0x4B] = SDL_SCANCODE_KP_4,         [0x4C] = SDL_SCANCODE_KP_5,
    [0x4D] = SDL_SCANCODE_KP_6,         [0x4E] = SDL_SCANCODE_KP_PLUS,
    [0x4F] = SDL_SCANCODE_KP_1,         [0x50] = SDL_SCANCODE_KP_2,
    [0x51] = SDL_SCANCODE_KP_3,         [0x52] = SDL_SCANCODE_KP_0,
    [0x53] = SDL_SCANCODE_KP_PERIOD,    [0x56] = SDL_SCANCODE_NONUSBACKSLASH,
    [0x57] = SDL_SCANCODE_F11,          [0x58] = SDL_SCANCODE_F12,
    [0x9C] = SDL_SCANCODE_KP_ENTER,     [0x9D] = SDL_SCANCODE_RCTRL,
    [0xB5] = SDL_SCANCODE_KP_DIVIDE,    [0xB7] = SDL_SCANCODE_PRINTSCREEN,
    [0xB8] = SDL_SCANCODE_RALT,         [0xC5] = SDL_SCANCODE_PAUSE,
    [0xC7] = SDL_SCANCODE_HOME,         [0xC8] = SDL_SCANCODE_UP,
    [0xC9] = SDL_SCANCODE_PAGEUP,       [0xCB] = SDL_SCANCODE_LEFT,
    [0xCD] = SDL_SCANCODE_RIGHT,        [0xCF] = SDL_SCANCODE_END,
    [0xD0] = SDL_SCANCODE_DOWN,         [0xD1] = SDL_SCANCODE_PAGEDOWN,
    [0xD2] = SDL_SCANCODE_INSERT,       [0xD3] = SDL_SCANCODE_DELETE,
    [0xDB] = SDL_SCANCODE_LGUI,         [0xDC] = SDL_SCANCODE_RGUI,
    [0xDD] = SDL_SCANCODE_APPLICATION,
};

/* Gamepad buttons in DirectInput's order for an XInput gamepad */
static const SDL_GamepadButton gs_a_eSDLGamepadButton[C_ucNbPadButton] =
{
    SDL_GAMEPAD_BUTTON_SOUTH,      SDL_GAMEPAD_BUTTON_EAST,
    SDL_GAMEPAD_BUTTON_WEST,       SDL_GAMEPAD_BUTTON_NORTH,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_BACK,       SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK,
};

typedef struct INO_tdstSlot_
{
    INO_tdstDevice *p_stDevice;
    SDL_Gamepad    *p_stGamepad;
} INO_tdstSlot;

static INO_tdstSlot      gs_a_stSlot[INO_C_wNbMaxDevice];
static short             gs_wNbPadPort;
static short             gs_bInited;
static float             gs_xWheel;
static SDL_AtomicInt     gs_stPadAdded;     /* set by an added gamepad, taken by a port without one */

/*
 ----------------------------------------------------------------------------------------
  Description   : Wheel events, added up until the next mouse read; added gamepads noted
                  for the pad ports
 ----------------------------------------------------------------------------------------
 */
static bool SDLCALL fn_bWatchEvent(void *p_vUserData, SDL_Event *p_stEvent)
{
    (void)p_vUserData;
    if ( p_stEvent->type == SDL_EVENT_GAMEPAD_ADDED )
    {
        SDL_SetAtomicInt(&gs_stPadAdded, 1);
    }
    else if ( p_stEvent->type == SDL_EVENT_MOUSE_WHEEL )
    {
        if ( p_stEvent->wheel.direction == SDL_MOUSEWHEEL_FLIPPED )
        {
            gs_xWheel -= p_stEvent->wheel.y;
        }
        else
        {
            gs_xWheel += p_stEvent->wheel.y;
        }
    }
    return true;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Whether the devices may give input (DirectInput's foreground mode)
 ----------------------------------------------------------------------------------------
 */
static int fn_bHasFocus(void)
{
    return SDL_GetKeyboardFocus() != NULL;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The slot of a device, or -1
 ----------------------------------------------------------------------------------------
 */
static short fn_wFindSlot(INO_tdstDevice *pDevice)
{
    short wSlot;

    for ( wSlot = 0; wSlot < INO_C_wNbMaxDevice; wSlot++ )
    {
        if ( gs_a_stSlot[wSlot].p_stDevice == pDevice )
        {
            return wSlot;
        }
    }
    return -1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Every gamepad SDL has that no port has yet, to the ports without one
                  (in slot order)
 ----------------------------------------------------------------------------------------
 */
static void fn_vOpenGamepadsInFreePorts(void)
{
    SDL_JoystickID *p_xId;
    int             iCount;
    int             i;
    short           wSlot;
    short           wFree;

    p_xId = SDL_GetGamepads(&iCount);
    if ( p_xId == NULL )
    {
        return;
    }
    for ( i = 0; i < iCount; i++ )
    {
        wFree = -1;
        for ( wSlot = 0; wSlot < INO_C_wNbMaxDevice; wSlot++ )
        {
            if ( gs_a_stSlot[wSlot].p_stGamepad != NULL )
            {
                if ( SDL_GetGamepadID(gs_a_stSlot[wSlot].p_stGamepad) == p_xId[i] )
                {
                    break;
                }
            }
            else if ( wFree < 0 && gs_a_stSlot[wSlot].p_stDevice != NULL
                      && (gs_a_stSlot[wSlot].p_stDevice->m_uwType & 0xFF) == INO_C_uwJoystick )
            {
                wFree = wSlot;
            }
        }
        if ( wSlot == INO_C_wNbMaxDevice && wFree >= 0 )
        {
            gs_a_stSlot[wFree].p_stGamepad = SDL_OpenGamepad(p_xId[i]);
        }
    }
    SDL_free(p_xId);
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Gamepad subsystem, pad ports, wheel events
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_fn_bInitSDLInput(HINSTANCE hInstance, HWND hWindow)
{
    SDL_JoystickID *p_xId;
    int             iCount;

    (void)hInstance; (void)hWindow;

    if ( gs_bInited )
    {
        return 1;
    }

    SDL_memset(gs_a_stSlot, 0, sizeof(gs_a_stSlot));
    gs_wNbPadPort = 0;
    gs_xWheel     = 0.0f;
    SDL_SetAtomicInt(&gs_stPadAdded, 0);

    /* Without the gamepad subsystem the keyboard and the mouse still work */
    if ( SDL_InitSubSystem(SDL_INIT_GAMEPAD) )
    {
        iCount = 0;
        p_xId  = SDL_GetGamepads(&iCount);
        SDL_free(p_xId);
        /* One port per gamepad present, at least one for a gamepad plugged in later;
           the keyboard and the mouse take a slot each */
        gs_wNbPadPort = (short)(iCount < 1 ? 1 : iCount);
        if ( gs_wNbPadPort > INO_C_wNbMaxDevice - 2 )
        {
            gs_wNbPadPort = INO_C_wNbMaxDevice - 2;
        }
    }

    SDL_AddEventWatch(fn_bWatchEvent, NULL);
    gs_bInited = 1;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Everything INO_fn_bInitSDLInput took, given back
 ----------------------------------------------------------------------------------------
 */
void __cdecl INO_fn_vReleaseSDLInput(void)
{
    short wSlot;

    if ( !gs_bInited )
    {
        return;
    }
    for ( wSlot = 0; wSlot < INO_C_wNbMaxDevice; wSlot++ )
    {
        if ( gs_a_stSlot[wSlot].p_stDevice != NULL )
        {
            INO_PC_wReleaseDeviceSlot(gs_a_stSlot[wSlot].p_stDevice);
        }
    }
    SDL_RemoveEventWatch(fn_bWatchEvent, NULL);
    if ( SDL_WasInit(SDL_INIT_GAMEPAD) )
    {
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }
    gs_wNbPadPort = 0;
    gs_bInited    = 0;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Number of devices of a type: one keyboard, one mouse (DirectInput's
                  system keyboard and mouse), the pad ports
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_fn_wGetNbDevices(unsigned short uwType)
{
    if ( !gs_bInited )
    {
        return 0;
    }
    switch ( uwType & 0xFFFF )
    {
        case INO_C_uwKeyboard:
        case INO_C_uwMouse:
            return 1;
        case INO_C_uwJoystick:
            return gs_wNbPadPort;
        default:
            return 0;
    }
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Keyboard: active key list and layout as in the PC setup
                  (INO_PC_wSetupKeyboardDI)
 ----------------------------------------------------------------------------------------
 */
static short fn_wSetupKeyboard(INO_tdstDevice *pDevice)
{
    short          wKey;
    unsigned int   uiIndex;
    unsigned char  ucProbe;

    pDevice->m_p_stState->m_ucStatus |= INO_C_ucConnected;

    for ( uiIndex = 0; uiIndex < C_wMaxActiveKey; uiIndex++ )
    {
        INO_g_a_wActiveKey[uiIndex] = 0;
    }
    INO_PC_g_uwActiveKeyCount = 0;

    for ( wKey = 1; wKey < 0x58; wKey++ )
    {
        INO_fn_wAddActiveKey(wKey);
    }
    INO_fn_wAddActiveKey(0x69);
    INO_fn_wAddActiveKey(0x9C);
    INO_fn_wAddActiveKey(0x9D);
    INO_fn_wAddActiveKey(0xB5);
    INO_fn_wAddActiveKey(0xB7);
    INO_fn_wAddActiveKey(0xB8);
    INO_fn_wAddActiveKey(0xC7);
    INO_fn_wAddActiveKey(0xC5);
    INO_fn_wAddActiveKey(0xC8);
    INO_fn_wAddActiveKey(0xC9);
    INO_fn_wAddActiveKey(0xCB);
    INO_fn_wAddActiveKey(0xCD);
    INO_fn_wAddActiveKey(0xCF);
    INO_fn_wAddActiveKey(0xD0);
    INO_fn_wAddActiveKey(0xD1);
    INO_fn_wAddActiveKey(0xD2);
    INO_fn_wAddActiveKey(0xD3);
    INO_fn_wAddActiveKey(0xDB);
    INO_fn_wAddActiveKey(0xDC);
    INO_fn_wAddActiveKey(0xDD);

    /* AZERTY when the key at Q's place gives an 'a' */
    ucProbe = (unsigned char)INO_PC_wTranslateScanCodeToAscii(0x10, pDevice);
    ((INO_tdstKeyboardCaps *)pDevice->m_p_stCaps)->wIsAzerty =
        (unsigned short)(ucProbe == 0x61 || ucProbe == 0x41);
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Mouse: no axis ranges (a relative device), GLD link cleared as in the
                  PC setup
 ----------------------------------------------------------------------------------------
 */
static short fn_wSetupMouse(INO_tdstDevice *pDevice)
{
    pDevice->m_p_stState->m_ucStatus |= INO_C_ucConnected;
    pDevice->m_p_stCaps->m_ucNbButtons = C_ucNbMouseButton;
    pDevice->m_p_stState->m_ucStatus &= (unsigned char)~INO_C_ucGLDLink;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Pad port: caps as for DirectInput's view of an XInput gamepad, the
                  next gamepad that no port has yet opened in it. The port is connected
                  with or without a gamepad (it reads as a pad at rest without one).
 ----------------------------------------------------------------------------------------
 */
static short fn_wSetupJoystick(INO_tdstDevice *pDevice)
{
    INO_PC_tdstAxisDeviceCaps *pCaps;
    short                      wAxis;

    pDevice->m_p_stState->m_ucStatus |= INO_C_ucConnected;
    fn_vOpenGamepadsInFreePorts();

    pCaps = (INO_PC_tdstAxisDeviceCaps *)pDevice->m_p_stCaps;
    pCaps->stDev.m_ucNbButtons = C_ucNbPadButton + C_ucNbPadTrigger;
    pCaps->ucNbAxes = 5;
    pCaps->ucNbPOVs = 1;
    /* X, Y, Z, Rx, Ry; Rz absent. Range 0..65535: centre, half range, quarter range
       as INO_PC_wSetupJoystickDI derives them */
    for ( wAxis = 0; wAxis < 5; wAxis++ )
    {
        pCaps->a_stAxis[wAxis].m_lCenter    = C_lAxisMax >> 1;
        pCaps->a_stAxis[wAxis].m_lRange     = C_lAxisMax >> 1;
        pCaps->a_stAxis[wAxis].m_lThreshold = C_lAxisMax >> 2;
        pCaps->stDev.m_ulCapsFlags |= 1UL << wAxis;
    }
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A device to a free slot: read function, caps, status
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_PC_wAssignDeviceSlot(INO_tdstDevice *pDevice)
{
    short wSlot;
    short wSetup;

    wSlot = fn_wFindSlot(NULL);
    if ( wSlot < 0 )
    {
        return -1;
    }
    gs_a_stSlot[wSlot].p_stDevice = pDevice;

    switch ( pDevice->m_uwType & 0xFF )
    {
        case INO_C_uwMouse:
            pDevice->m_pfnRead = INO_PC_ReadMouse;
            wSetup = fn_wSetupMouse(pDevice);
            break;
        case INO_C_uwKeyboard:
            pDevice->m_pfnRead = INO_PC_ReadKeyboard;
            wSetup = fn_wSetupKeyboard(pDevice);
            break;
        case INO_C_uwJoystick:
            pDevice->m_pfnRead = INO_PC_ReadJoystick;
            wSetup = fn_wSetupJoystick(pDevice);
            break;
        default:
            wSetup = 0;
            break;
    }

    if ( wSetup == 0 )
    {
        gs_a_stSlot[wSlot].p_stDevice = NULL;
        return -1;
    }

    if ( fn_bHasFocus() )
    {
        pDevice->m_p_stState->m_ucStatus |= INO_C_ucAcquired;
    }
    else
    {
        pDevice->m_p_stState->m_ucStatus &= (unsigned char)~INO_C_ucAcquired;
    }
    return wSlot;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : The slot of a device freed
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_PC_wReleaseDeviceSlot(INO_tdstDevice *pDevice)
{
    short wSlot = fn_wFindSlot(pDevice);

    if ( wSlot < 0 )
    {
        return 0;
    }
    if ( gs_a_stSlot[wSlot].p_stGamepad != NULL )
    {
        SDL_CloseGamepad(gs_a_stSlot[wSlot].p_stGamepad);
    }
    gs_a_stSlot[wSlot].p_stDevice  = NULL;
    gs_a_stSlot[wSlot].p_stGamepad = NULL;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Connected status: keyboard, mouse and pad ports always (a port's
                  gamepad comes and goes in the gamepad read)
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_PC_wRefreshDeviceCaps(INO_tdstDevice *pDevice)
{
    if ( fn_wFindSlot(pDevice) < 0 )
    {
        return 0;
    }
    pDevice->m_p_stState->m_ucStatus |= INO_C_ucConnected;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Character of a key, no modifier applied (the PC reader passes an
                  empty modifier state as well). Keypad digits and decimal with NumLock
                  on, keypad operators always; other keys from SDL's keymap.
 ----------------------------------------------------------------------------------------
 */
unsigned int __cdecl INO_PC_wTranslateScanCodeToAscii(unsigned int uiKey, INO_tdstDevice *pDevice)
{
    SDL_Scancode eScancode;
    SDL_Keycode  xKey;
    int          bNumLock;

    (void)pDevice;

    if ( uiKey >= 256 || gs_a_uwKeyToSDLScancode[uiKey] == 0 )
    {
        return 0;
    }
    eScancode = (SDL_Scancode)gs_a_uwKeyToSDLScancode[uiKey];
    bNumLock  = (SDL_GetModState() & SDL_KMOD_NUM) != 0;

    switch ( eScancode )
    {
        case SDL_SCANCODE_KP_DIVIDE:   return '/';
        case SDL_SCANCODE_KP_MULTIPLY: return '*';
        case SDL_SCANCODE_KP_MINUS:    return '-';
        case SDL_SCANCODE_KP_PLUS:     return '+';
        case SDL_SCANCODE_KP_PERIOD:   return bNumLock ? '.' : 0;
        case SDL_SCANCODE_KP_0:        return bNumLock ? '0' : 0;
        default:
            if ( eScancode >= SDL_SCANCODE_KP_1 && eScancode <= SDL_SCANCODE_KP_9 )
            {
                return bNumLock ? (unsigned int)('1' + (eScancode - SDL_SCANCODE_KP_1)) : 0;
            }
            break;
    }

    /* Characters of the Latin-1 range only (the PC reader returns one ANSI byte);
       0x7F is the delete key, which gives no character on PC */
    xKey = SDL_GetKeyFromScancode(eScancode, SDL_KMOD_NONE, false);
    if ( xKey == 0 || xKey >= 0x100 || xKey == 0x7F )
    {
        return 0;
    }
    return (unsigned int)xKey;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Keyboard read (INO_fn_wReadKeyboard): the other key buffer becomes the
                  current one and takes the keys down now
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_fn_wReadKeyboard(INO_tdstDevice *hDevice)
{
    INO_tdstKeyboardState *pState = (INO_tdstKeyboardState *)hDevice->m_p_stState;
    const bool            *p_bKeys;
    unsigned char         *pBuf;
    int                    iKey;

    if ( (pState->m_ucStatus & INO_C_ucConnected) == 0 || fn_wFindSlot(hDevice) < 0 )
    {
        return 0;
    }

    hDevice->m_ulLastTimeCount += 1;
    pState->wCurrentTab = (unsigned short)(1 - (short)pState->wCurrentTab);

    if ( !fn_bHasFocus() )
    {
        pState->m_ucStatus &= (unsigned char)~INO_C_ucAcquired;
        return 0;
    }
    pState->m_ucStatus |= INO_C_ucAcquired;
    pState->m_ucStatus &= (unsigned char)~INO_C_ucAccessError;

    p_bKeys = SDL_GetKeyboardState(NULL);
    pBuf    = pState->a_ucTabKey[pState->wCurrentTab];
    for ( iKey = 0; iKey < 256; iKey++ )
    {
        pBuf[iKey] = (gs_a_uwKeyToSDLScancode[iKey] != 0
                      && p_bKeys[gs_a_uwKeyToSDLScancode[iKey]]) ? INO_C_ucKeyDown : 0;
    }
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A mouse axis scaled by the mouse's axis factor, within +-255
                  (as the PC reader clamps it)
 ----------------------------------------------------------------------------------------
 */
static long fn_lClampMouseAxis(INO_tdstDevice *pDevice, long lAxis)
{
    long lValue = (long)(INO_PC_xGetMouseAxis(pDevice) * lAxis);

    if ( lValue > 0xFF )
    {
        return 0xFF;
    }
    if ( lValue < -0xFF )
    {
        return -0xFF;
    }
    return lValue;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Mouse read: motion since the last read, wheel, buttons
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_fn_wReadMouseSDL(INO_tdstDevice *pDevice)
{
    INO_PC_tdstMouseState *pstMouse = (INO_PC_tdstMouseState *)pDevice->m_p_stState;
    SDL_MouseButtonFlags   ulSdlButtons;
    float                  xDx;
    float                  xDy;
    long                   lWheel;

    if ( (pstMouse->m_ucStatus & INO_C_ucConnected) == 0 || fn_wFindSlot(pDevice) < 0 )
    {
        return 0;
    }

    /* Read always, so that motion while unfocused is not handed out later */
    ulSdlButtons = SDL_GetRelativeMouseState(&xDx, &xDy);
    lWheel = (long)(gs_xWheel * C_lWheelDelta);
    gs_xWheel = 0.0f;

    if ( !fn_bHasFocus() )
    {
        pstMouse->m_ucStatus &= (unsigned char)~INO_C_ucAcquired;
        return 0;
    }
    pstMouse->m_ucStatus = (unsigned char)((pstMouse->m_ucStatus & ~INO_C_ucAccessError) | INO_C_ucAcquired);

    pstMouse->lRawX = fn_lClampMouseAxis(pDevice, (long)xDx);
    pstMouse->lRawY = fn_lClampMouseAxis(pDevice, (long)xDy);
    pstMouse->lRawZ = fn_lClampMouseAxis(pDevice, lWheel);

    pstMouse->ulButtons = 0;
    if ( ulSdlButtons & SDL_BUTTON_LMASK )  pstMouse->ulButtons |= 1u << 0;
    if ( ulSdlButtons & SDL_BUTTON_RMASK )  pstMouse->ulButtons |= 1u << 1;
    if ( ulSdlButtons & SDL_BUTTON_MMASK )  pstMouse->ulButtons |= 1u << 2;
    if ( ulSdlButtons & SDL_BUTTON_X1MASK ) pstMouse->ulButtons |= 1u << 3;
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : A gamepad axis (-32768..32767) as a DirectInput axis (0..65535)
 ----------------------------------------------------------------------------------------
 */
static long fn_lPadAxis(SDL_Gamepad *p_stGamepad, SDL_GamepadAxis eAxis)
{
    return (long)SDL_GetGamepadAxis(p_stGamepad, eAxis) + 32768;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Gamepad read: axes relative to their centre, buttons. A gamepad
                  unplugged is closed, a port without one takes the next one added;
                  without a gamepad the port reads as a pad at rest.
 ----------------------------------------------------------------------------------------
 */
short __cdecl INO_fn_wReadJoystickSDL(INO_tdstDevice *pDevice)
{
    INO_PC_tdstJoyState       *pstJoy = (INO_PC_tdstJoyState *)pDevice->m_p_stState;
    INO_PC_tdstAxisDeviceCaps *pstCaps = (INO_PC_tdstAxisDeviceCaps *)pDevice->m_p_stCaps;
    SDL_Gamepad               *p_stGamepad;
    short                      wSlot;
    int                        i;

    if ( (pstJoy->m_ucStatus & INO_C_ucConnected) == 0 )
    {
        return 0;
    }
    wSlot = fn_wFindSlot(pDevice);
    if ( wSlot < 0 )
    {
        return 0;
    }

    if ( !fn_bHasFocus() )
    {
        pstJoy->m_ucStatus &= (unsigned char)~INO_C_ucAcquired;
        return 0;
    }
    pstJoy->m_ucStatus = (unsigned char)((pstJoy->m_ucStatus & ~INO_C_ucAccessError) | INO_C_ucAcquired);

    if ( gs_a_stSlot[wSlot].p_stGamepad != NULL
         && !SDL_GamepadConnected(gs_a_stSlot[wSlot].p_stGamepad) )
    {
        SDL_CloseGamepad(gs_a_stSlot[wSlot].p_stGamepad);
        gs_a_stSlot[wSlot].p_stGamepad = NULL;
    }
    if ( gs_a_stSlot[wSlot].p_stGamepad == NULL && SDL_SetAtomicInt(&gs_stPadAdded, 0) != 0 )
    {
        fn_vOpenGamepadsInFreePorts();
    }
    p_stGamepad = gs_a_stSlot[wSlot].p_stGamepad;
    if ( p_stGamepad == NULL )
    {
        for ( i = 0; i < INO_C_wNbMaxAxis; i++ )
        {
            pstJoy->a_lAxis[i] = 0;
        }
        pstJoy->ulButtons = 0UL;
        return 1;
    }

    pstJoy->a_lAxis[0] = fn_lPadAxis(p_stGamepad, SDL_GAMEPAD_AXIS_LEFTX) - pstCaps->a_stAxis[0].m_lCenter;
    pstJoy->a_lAxis[1] = fn_lPadAxis(p_stGamepad, SDL_GAMEPAD_AXIS_LEFTY) - pstCaps->a_stAxis[1].m_lCenter;
    pstJoy->a_lAxis[2] = 0;
    pstJoy->a_lAxis[3] = fn_lPadAxis(p_stGamepad, SDL_GAMEPAD_AXIS_RIGHTX) - pstCaps->a_stAxis[3].m_lCenter;
    pstJoy->a_lAxis[4] = fn_lPadAxis(p_stGamepad, SDL_GAMEPAD_AXIS_RIGHTY) - pstCaps->a_stAxis[4].m_lCenter;
    pstJoy->a_lAxis[5] = 0;

    /* D-pad: the left stick's axes at their ends while the stick is at rest */
    if ( pstJoy->a_lAxis[0] > -pstCaps->a_stAxis[0].m_lThreshold
         && pstJoy->a_lAxis[0] < pstCaps->a_stAxis[0].m_lThreshold
         && pstJoy->a_lAxis[1] > -pstCaps->a_stAxis[1].m_lThreshold
         && pstJoy->a_lAxis[1] < pstCaps->a_stAxis[1].m_lThreshold )
    {
        if ( SDL_GetGamepadButton(p_stGamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) )
        {
            pstJoy->a_lAxis[0] = -pstCaps->a_stAxis[0].m_lRange;
        }
        else if ( SDL_GetGamepadButton(p_stGamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) )
        {
            pstJoy->a_lAxis[0] = pstCaps->a_stAxis[0].m_lRange;
        }
        if ( SDL_GetGamepadButton(p_stGamepad, SDL_GAMEPAD_BUTTON_DPAD_UP) )
        {
            pstJoy->a_lAxis[1] = -pstCaps->a_stAxis[1].m_lRange;
        }
        else if ( SDL_GetGamepadButton(p_stGamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) )
        {
            pstJoy->a_lAxis[1] = pstCaps->a_stAxis[1].m_lRange;
        }
    }

    pstJoy->ulButtons = 0UL;
    for ( i = 0; i < C_ucNbPadButton && i < pDevice->m_p_stCaps->m_ucNbButtons; i++ )
    {
        if ( SDL_GetGamepadButton(p_stGamepad, gs_a_eSDLGamepadButton[i]) )
        {
            pstJoy->ulButtons |= 1UL << i;
        }
    }
    /* Triggers: buttons 10 and 11 */
    if ( SDL_GetGamepadAxis(p_stGamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > C_lTriggerPressed )
    {
        pstJoy->ulButtons |= 1UL << C_ucNbPadButton;
    }
    if ( SDL_GetGamepadAxis(p_stGamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > C_lTriggerPressed )
    {
        pstJoy->ulButtons |= 1UL << (C_ucNbPadButton + 1);
    }
    if ( (pstJoy->uwDirection & C_ulJoyZDown) == C_ulJoyZDown )
    {
        pstJoy->ulButtons |= 0x10UL;
    }
    return 1;
}

/*
 ----------------------------------------------------------------------------------------
  Description   : Motors of every pad port's gamepad (IPT reads every pad port)
 ----------------------------------------------------------------------------------------
 */
void INO_fn_vRumble(unsigned short uwLow, unsigned short uwHigh, unsigned long ulDuration)
{
    short wSlot;

    for ( wSlot = 0; wSlot < INO_C_wNbMaxDevice; wSlot++ )
    {
        if ( gs_a_stSlot[wSlot].p_stGamepad != NULL )
        {
            SDL_RumbleGamepad(gs_a_stSlot[wSlot].p_stGamepad, uwLow, uwHigh, (Uint32)ulDuration);
        }
    }
}

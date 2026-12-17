/* Exercise the actual foreground gate and merged input path against a virtual
 * SDL controller and a DirectInput device which loses acquisition. */
typedef struct { unsigned char ucStatus; unsigned short wCurrentTab; unsigned char a_ucTabKey[2][256]; } INO_tdstKeyboardState;
typedef struct { INO_tdstKeyboardState *p_stState; } INO_tdstDevice;
static INO_tdstKeyboardState keyboard,test_mouse;
static INO_tdstDevice devices[]={{&keyboard},{&test_mouse}};
static HWND INO_PC_g_hWnd=(HWND)(UINT_PTR)1;
static int released[2],background,fail_read,held_key,alt_enter;
#define INO_C_wNbMaxDevice 2
#define INO_C_ucAcquired 2
#define INO_C_ucAccessError 4
#define INO_PC_SLOT_RECORD(i) (&devices[i])
#define INO_PC_SLOT_SELECTOR(i) (i)
#define IDirectInputDevice_Unacquire(x) (++released[0])
#define IDirectInputDevice2_Unacquire(x) (++released[1])
#define DIK_LMENU 0x38
#define DIK_RMENU 0xb8
#define DIK_NUMPADENTER 0x9c
#define IsIconic(window) 0
#define GetAsyncKeyState(vk) ((vk)=='A' && held_key ? 0x8000 : 0)
void oso_input_focus(int active)
{
    background=!active;
    if (!active) oso_pad_blur();
}
static short INO_fn_wReadKeyboard(INO_tdstDevice *device)
{
    INO_tdstKeyboardState *s=device->p_stState;
    unsigned char *buf;
    s->wCurrentTab^=1;
    if (fail_read) { s->ucStatus=INO_C_ucAccessError; return 0; }
    s->ucStatus=INO_C_ucAcquired;
    buf=s->a_ucTabKey[s->wCurrentTab];
    memset(buf,0,256);
    buf[0x1e]=held_key ? 128 : 0;
    buf[DIK_LMENU]=buf[0x1c]=alt_enter ? 128 : 0;
    return 1;
}
#include "oso_input.inc"

static void check_focus(SDL_Joystick *joy)
{
    int before;
    unsigned char *keys;
    _putenv_s("OSO_PROFILE","fixture");
    _putenv_s("R2_REGRESS_OUT","");
    test_foreground=INO_PC_g_hWnd;
    assert(oso_read_interactive(devices) && oso_input_active(devices+1,1));
    before=released[1];
    held_key=1;
    assert(oso_read_interactive(devices) && keyboard.a_ucTabKey[keyboard.wCurrentTab][0x1e]);
    test_foreground=NULL; /* click out, with no activation message */
    assert(!oso_read_interactive(devices) && background);
    assert(!oso_input_active(devices+1,1) && released[1]>before);
    assert(!keyboard.a_ucTabKey[0][0x1e] && !keyboard.a_ucTabKey[1][0x1e]);
    test_foreground=INO_PC_g_hWnd;
    fail_read=1;
    assert(oso_read_interactive(devices) && !background);
    assert(oso_input_active(devices+1,1));
    assert(oso_mouse_buttons(1)==0 && oso_mouse_buttons(3)==2);
    assert(oso_mouse_buttons(0)==0 && oso_mouse_buttons(1)==1);
    assert(!keyboard.a_ucTabKey[keyboard.wCurrentTab][0x1e]);
    held_key=0;
    assert(oso_read_interactive(devices));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_WEST,true));
    held_key=1;
    assert(oso_read_interactive(devices));
    keys=keyboard.a_ucTabKey[keyboard.wCurrentTab];
    assert(keys[0x39] && keys[0x1e]); /* fallback keyboard and real virtual pad */
    before=released[0];
    oso_input_focus(0); oso_input_focus(1); /* rapid switch between polls */
    fail_read=0;
    assert(oso_read_interactive(devices) && released[0]>before);
    keys=keyboard.a_ucTabKey[keyboard.wCurrentTab];
    assert(!keys[0x39] && !keys[0x1e]);
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_WEST,false));
    held_key=0;
    assert(oso_read_interactive(devices));
    alt_enter=1;
    assert(oso_read_interactive(devices) && !keyboard.a_ucTabKey[keyboard.wCurrentTab][0x1c]);
    alt_enter=0;
    held_key=1;
    assert(oso_read_interactive(devices) && keyboard.a_ucTabKey[keyboard.wCurrentTab][0x1e]);
    puts("PASS focus loss, rapid refocus, mouse release, foreground fallback, pad and Alt+Enter");
}

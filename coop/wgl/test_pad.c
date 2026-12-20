/* Real x86 SDL virtual devices. No hardware controls or global input events. */
#define OSO_PAD_FIXTURE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static HWND test_foreground;
#define GetForegroundWindow() test_foreground
#include "oso_pad.c"
#include <assert.h>
#include <stdio.h>
int oso_pad_context(void) { return PLAY; }
extern unsigned pad_guest_sample(const unsigned char *,int,int *);
static int votes;
#include "test_focus.inc"

static SDL_Joystick *attach(int mapped)
{
    SDL_VirtualJoystickDesc d;
    SDL_JoystickID id;
    SDL_INIT_INTERFACE(&d);
    d.type=mapped ? SDL_JOYSTICK_TYPE_GAMEPAD : SDL_JOYSTICK_TYPE_UNKNOWN;
    d.name=mapped ? "OSO Virtual Controller" : "OSO Unmapped HID";
    d.nbuttons=16;
    d.naxes=6;
    d.nhats=1;
    id=SDL_AttachVirtualJoystick(&d);
    assert(id && SDL_IsGamepad(id)==mapped);
    next_scan=0;
    return SDL_OpenJoystick(id);
}

static void detach(SDL_Joystick *joy)
{
    SDL_JoystickID id=SDL_GetJoystickID(joy);
    SDL_CloseJoystick(joy);
    assert(SDL_DetachVirtualJoystick(id));
}

static unsigned tab(int mode,unsigned char keys[256])
{
    unsigned mask;
    memset(keys,0,256);
    keys[0x2a]=128; /* physical Shift */
    merge_keys(keys,sample(mode),mode);
    assert(keys[0x2a]==128);
    mask=pad_guest_sample(keys,mode==MOVIE,&votes);
    if (mode==MOVIE) {
        assert(!mask);
        return 0;
    }
    assert(mask&128);
    return mask^128;
}

static void check_south_vote(SDL_Joystick *joy,int button)
{
    unsigned char keys[256];
    int start=votes;
    assert(SDL_SetJoystickVirtualButton(joy,button,false));
    assert(!tab(PLAY,keys));
    assert(SDL_SetJoystickVirtualButton(joy,button,true));
    assert(tab(PLAY,keys)==16 && !keys[0x1c]);
    assert(!tab(MOVIE,keys) && !keys[0x1c] && votes==start);
    assert(SDL_SetJoystickVirtualButton(joy,button,false));
    assert(!tab(MOVIE,keys));
    assert(SDL_SetJoystickVirtualButton(joy,button,true));
    assert(!tab(MOVIE,keys) && keys[0x1c] && !keys[0x1e] && votes==start+1);
    assert(!tab(MOVIE,keys) && votes==start+1);
    oso_pad_blur();
    assert(!tab(MOVIE,keys) && !keys[0x1c] && votes==start+1);
    assert(SDL_SetJoystickVirtualButton(joy,button,false));
    assert(!tab(MOVIE,keys));
    assert(SDL_SetJoystickVirtualButton(joy,button,true));
    assert(!tab(MOVIE,keys) && votes==start+2);
    assert(!tab(PLAY,keys) && !keys[0x1e] && votes==start+2);
}

static void check_prompt(SDL_Joystick *joy)
{
    unsigned char keys[256]={0};
    int i;
    const SDL_GamepadType types[]={SDL_GAMEPAD_TYPE_PS3,SDL_GAMEPAD_TYPE_PS4,
        SDL_GAMEPAD_TYPE_PS5,SDL_GAMEPAD_TYPE_XBOX360,SDL_GAMEPAD_TYPE_XBOXONE,
        SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO,SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR};
    const char *expected[]={"CROSS","CROSS","CROSS","A","A","B","B"};
    for (i=0;i<SDL_arraysize(types);++i)
        assert(!strcmp(south_label(SDL_GetGamepadButtonLabelForType(types[i],
                       SDL_GAMEPAD_BUTTON_SOUTH)),expected[i]));
    assert(!strcmp(oso_vote_button(),"ENTER"));
    held_key=0;
    assert(oso_read_interactive(devices));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,true));
    assert(oso_read_interactive(devices));
    assert(strcmp(oso_vote_button(),"ENTER"));
    keys[0x1c]=0x80;
    physical_keys(keys);
    assert(!strcmp(oso_vote_button(),"ENTER"));
    assert(sample(PLAY)==SOUTH && !strcmp(oso_vote_button(),"ENTER"));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,false));
    assert(!sample(PLAY));
    assert(SDL_SetJoystickVirtualAxis(joy,0,5000));
    assert(!sample(PLAY) && !strcmp(oso_vote_button(),"ENTER"));
    assert(SDL_SetJoystickVirtualAxis(joy,0,24000));
    assert(sample(PLAY)==RIGHT);
    physical_keys(keys);
    assert(strcmp(oso_vote_button(),"ENTER"));
    assert(SDL_SetJoystickVirtualAxis(joy,0,0));
    assert(!sample(PLAY) && !sample(MOVIE) && strcmp(oso_vote_button(),"ENTER"));
    assert(!sample(PLAY));
    puts("PASS physical device edges, stick dead zone, held keys, scene entry, PS/Xbox/Switch labels");
}

int main(void)
{
    SDL_Joystick *joy,*raw;
    unsigned char keys[256];
    int i;
    assert(start_pads());
    joy=attach(1);
    assert(joy && !tab(PLAY,keys));
    check_focus(joy);
    check_prompt(joy);
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,true));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_WEST,true));
    assert(SDL_SetJoystickVirtualAxis(joy,0,22000));
    assert(SDL_SetJoystickVirtualAxis(joy,1,-21000));
    for (i=0;i<20;++i) assert(tab(PLAY,keys)==(16|32|8|1));
    oso_pad_blur();
    assert(!tab(PLAY,keys) && !tab(PLAY,keys));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,false));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_WEST,false));
    assert(SDL_SetJoystickVirtualAxis(joy,0,5000));
    assert(SDL_SetJoystickVirtualAxis(joy,1,-5000));
    assert(!tab(PLAY,keys));
    assert(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767));
    assert(tab(PLAY,keys)==576);
    assert(SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,-32768));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_EAST,true));
    assert(tab(PLAY,keys)==576 && !keys[1]);
    assert(!tab(PAUSE,keys) && !keys[1]); /* Held gameplay action cannot dismiss pause. */
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_EAST,false));
    assert(!tab(PAUSE,keys));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_EAST,true));
    assert(!tab(PAUSE,keys) && keys[1] && !keys[0x0e]);
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_EAST,false));
    assert(!tab(PLAY,keys));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_START,true));
    assert(!tab(PLAY,keys) && keys[1] && !keys[0x1c]);
    assert(!tab(MOVIE,keys) && !keys[0x1c] && !votes);
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_START,false));
    assert(!tab(MOVIE,keys));
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_START,true));
    assert(!tab(MOVIE,keys) && keys[0x1c] && !keys[1] && votes==1);
    assert(!tab(MOVIE,keys) && keys[0x1c] && votes==1);
    assert(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_START,false));
    check_south_vote(joy,SDL_GAMEPAD_BUTTON_SOUTH);
    detach(joy);
    assert(!tab(MOVIE,keys) && !keys[0x1c]);
    raw=attach(0);
    assert(raw && SDL_SetJoystickVirtualButton(raw,0,true));
    assert(!tab(PLAY,keys)); /* replug while held */
    assert(SDL_SetJoystickVirtualButton(raw,0,false));
    assert(!tab(PLAY,keys));
    assert(SDL_SetJoystickVirtualButton(raw,0,true));
    assert(SDL_SetJoystickVirtualHat(raw,0,SDL_HAT_LEFTDOWN));
    assert(tab(PLAY,keys)==(4|2|16));
    assert(!tab(FRONT,keys) && !keys[0x1c]);
    assert(SDL_SetJoystickVirtualButton(raw,0,false));
    assert(SDL_SetJoystickVirtualHat(raw,0,SDL_HAT_CENTERED));
    assert(!tab(FRONT,keys));
    assert(SDL_SetJoystickVirtualButton(raw,0,true));
    assert(!tab(FRONT,keys) && keys[0x1c]);
    assert(SDL_SetJoystickVirtualButton(raw,0,false));
    assert(SDL_SetJoystickVirtualButton(raw,1,true));
    assert(!tab(FRONT,keys) && keys[1] && !keys[0x0e] && !keys[0x1c]);
    assert(SDL_SetJoystickVirtualButton(raw,1,false));
    check_south_vote(raw,0);
    assert(!strcmp(oso_vote_button(),"BTN 1"));
    detach(raw);
    puts("PASS South vote: mapped and raw, held Jump, release, re-press, blur and handback");
    assert(!tab(FRONT,keys) && !keys[0x1c]);
    assert(!strcmp(oso_vote_button(),"ENTER"));
    puts("PASS SDL3 mapped and generic controllers, keyboard, menu, scene, focus, unplug and rearm");
    return 0;
}

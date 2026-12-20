/* SDL owns controllers only. Merge into the freshly acquired DirectInput
 * keyboard tab, before native action history and multiplayer sampling. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_gamepad.h>

extern int oso_pad_context(void);
enum { PLAY, FRONT, PAUSE, MOVIE };
enum {
    UP=1, DOWN=2, LEFT=4, RIGHT=8, SOUTH=16, WEST=32, EAST=64, NORTH=128,
    LB=256, RB=512, RT=1024, START=2048, BACK=4096, R3=8192, L3=16384
};
typedef struct {
    SDL_JoystickID id;
    SDL_Joystick *joy;
    SDL_Gamepad *pad;
    int armed;
    unsigned previous;
} Pad;
static Pad pads[8];
static SDL_JoystickID owner;
static Uint64 next_scan;
static LONG volatile lost;
static LONG volatile blur_generation;
static int initialized, context=-1;

/* Track actual presses before merge_keys synthesizes keyboard scans.
 * The last device survives neutral frames and changes of input context. */
static SDL_JoystickID prompt_pad;
static const char *prompt_button;

static const char *south_label(SDL_GamepadButtonLabel label)
{
    switch (label) {
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "CROSS";
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "CIRCLE";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "SQUARE";
    default: return "SOUTH";
    }
}

const char *oso_vote_button(void)
{
    return prompt_pad ? prompt_button : "ENTER";
}

static void physical_keys(const unsigned char *keys)
{
    static unsigned char previous[256];
    int i;
    for (i=0;i<256;++i) {
        if (keys[i] & ~previous[i] & 0x80) prompt_pad=0;
        previous[i]=keys[i];
    }
}

int oso_pad_enabled(void)
{
    /* play.py gives only interactive clients a profile. No physical input
     * on the hidden host, automated clients or scripted replay. */
    return getenv("OSO_PROFILE") != NULL && !getenv("R2_REGRESS_OUT");
}

void oso_pad_blur(void)
{
    InterlockedIncrement(&blur_generation);
    InterlockedExchange(&lost,1);
}

LONG oso_blur_generation(void)
{
    return InterlockedCompareExchange(&blur_generation,0,0);
}

static void release(Pad *p)
{
    if (p->pad) SDL_CloseGamepad(p->pad);
    else if (p->joy) SDL_CloseJoystick(p->joy);
    if (owner==p->id) owner=0;
    if (prompt_pad==p->id) prompt_pad=0;
    memset(p,0,sizeof *p);
}

static void shutdown_pads(void)
{
    int i;
    for (i=0;i<SDL_arraysize(pads);++i) release(&pads[i]);
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

static int start_pads(void)
{
    if (initialized) return initialized>0;
    initialized=-1;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1"); /* No SDL window. */
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) return 0;
    SDL_SetGamepadEventsEnabled(false);
    SDL_SetJoystickEventsEnabled(false);
    if (GetFileAttributesA("controllers.txt")!=INVALID_FILE_ATTRIBUTES)
        SDL_AddGamepadMappingsFromFile("controllers.txt");
    atexit(shutdown_pads);
    initialized=1;
    return 1;
}

static void discover(void)
{
    SDL_JoystickID *ids;
    int count=0,i,j;
    ids=SDL_GetJoysticks(&count);
    for (i=0;ids && i<count;++i) {
        Pad *slot=NULL;
#ifdef OSO_PAD_FIXTURE
        if (!SDL_IsJoystickVirtual(ids[i])) continue;
#endif
        for (j=0;j<SDL_arraysize(pads);++j) {
            if (pads[j].id==ids[i]) break;
            if (!slot && !pads[j].id) slot=&pads[j];
        }
        if (j<SDL_arraysize(pads) || !slot) continue;
        if (SDL_IsGamepad(ids[i])) slot->pad=SDL_OpenGamepad(ids[i]);
        slot->joy=slot->pad ? SDL_GetGamepadJoystick(slot->pad) : SDL_OpenJoystick(ids[i]);
        if (slot->joy) slot->id=ids[i];
        else release(slot);
    }
    SDL_free(ids);
}

static unsigned buttons(Pad *p)
{
    int x,y,rx=0;
    unsigned b=0;
    if (p->pad) {
        SDL_Gamepad *g=p->pad;
        x=SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFTX);
        y=SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFTY);
        rx=SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_RIGHTX);
        if (SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>8192) b|=RT;
#define BUTTON(name,flag) if (SDL_GetGamepadButton(g,SDL_GAMEPAD_BUTTON_##name)) b|=flag
        BUTTON(SOUTH,SOUTH); BUTTON(WEST,WEST); BUTTON(NORTH,NORTH); BUTTON(EAST,EAST);
        BUTTON(BACK,BACK); BUTTON(START,START);
        BUTTON(LEFT_SHOULDER,LB); BUTTON(RIGHT_SHOULDER,RB);
        BUTTON(LEFT_STICK,L3); BUTTON(RIGHT_STICK,R3);
        BUTTON(DPAD_UP,UP); BUTTON(DPAD_DOWN,DOWN);
        BUTTON(DPAD_LEFT,LEFT); BUTTON(DPAD_RIGHT,RIGHT);
#undef BUTTON
    } else {
        /* Unmapped HID: never infer a trigger or right stick from Z.
         * A per-GUID SDL mapping supersedes these generic defaults. */
        static const unsigned raw[]={SOUTH,EAST,WEST,NORTH,LB,RB,BACK,START,L3,R3,0,RT};
        int i,n=SDL_GetNumJoystickButtons(p->joy);
        int axes=SDL_GetNumJoystickAxes(p->joy);
        int hat=SDL_GetNumJoystickHats(p->joy)>0 ? SDL_GetJoystickHat(p->joy,0) : 0;
        x=axes>0 ? SDL_GetJoystickAxis(p->joy,0) : 0;
        y=axes>1 ? SDL_GetJoystickAxis(p->joy,1) : 0;
        if (hat&SDL_HAT_UP) b|=UP;
        if (hat&SDL_HAT_DOWN) b|=DOWN;
        if (hat&SDL_HAT_LEFT) b|=LEFT;
        if (hat&SDL_HAT_RIGHT) b|=RIGHT;
        for (i=0;i<n && i<SDL_arraysize(raw);++i)
            if (raw[i] && SDL_GetJoystickButton(p->joy,i)) b|=raw[i];
    }
    if (!(b&(LEFT|RIGHT|UP|DOWN))) {
        if (x<=-11500) b|=LEFT;
        if (x>=11500) b|=RIGHT;
        if (y<=-11500) b|=UP;
        if (y>=11500) b|=DOWN;
    }
    if (rx<=-16384) b|=LB;
    if (rx>=16384) b|=RB;
    return b;
}

static unsigned sample(int mode)
{
    unsigned b=0;
    int i,reset=InterlockedExchange(&lost,0) || context!=mode || mode<0;
    Uint64 now=GetTickCount64();
    context=mode;
    if (reset) owner=0;
    SDL_UpdateJoysticks();
    for (i=0;i<SDL_arraysize(pads);++i) {
        Pad *p=&pads[i];
        if (reset) p->armed=0;
        if (p->id && !SDL_JoystickConnected(p->joy)) {
            release(p);
            next_scan=0;
        }
    }
    if (mode<0) return 0;
    if (now>=next_scan) {
        next_scan=now+500;
        discover();
    }
    for (i=0;i<SDL_arraysize(pads);++i) {
        Pad *p=&pads[i];
        unsigned value;
        if (!p->id) continue;
        value=buttons(p);
        if (!value) {
            p->armed=1;
            if (p->id==owner) owner=0;
        } else if (owner && owner!=p->id) p->armed=0;
        else if (p->armed) {
            owner=p->id;
            b=value;
            if (value & ~p->previous) {
                prompt_button=p->pad ? south_label(SDL_GetGamepadButtonLabel(
                    p->pad,SDL_GAMEPAD_BUTTON_SOUTH)) : "BTN 1";
                prompt_pad=p->id;
            }
        }
        p->previous=value;
    }
    return b;
}

static void merge_keys(unsigned char *keys,unsigned b,int mode)
{
    /* sample() requires neutral input on entry, so held Jump cannot vote. */
#define PRESS(flag,scan) if (b&(flag)) keys[scan]|=0x80
    PRESS(UP,0xc8); PRESS(DOWN,0xd0); PRESS(LEFT,0xcb); PRESS(RIGHT,0xcd);
    if (mode==FRONT || mode==PAUSE) {
        /* Escape leaves the page. Backspace edits the selected address. */
        PRESS(SOUTH,0x1c); PRESS(EAST,0x01);
        if (mode==PAUSE) { PRESS(START,0x01); }
    } else if (mode==MOVIE) {
        PRESS(START|SOUTH,0x1c); PRESS(WEST,0x39);
    } else {
        PRESS(SOUTH,0x1e); PRESS(WEST,0x39); PRESS(START,0x01);
        PRESS(BACK,0x24); PRESS(R3,0x40); PRESS(L3,0x1c);
        PRESS(RT|EAST,0x1d); PRESS(RT|EAST,0x2c);
        if ((b&(LB|RB))==(LB|RB)) keys[0x52]|=0x80;
        else { PRESS(LB,0x10); PRESS(RB,0x11); }
        PRESS(NORTH,0x52);
    }
#undef PRESS
}

void oso_pad_read(HWND window,unsigned char *keys)
{
    int mode;
    if (!oso_pad_enabled()) return;
    if (!window || GetForegroundWindow()!=window) {
        oso_pad_blur();
        return;
    }
    physical_keys(keys);
    if (!start_pads()) return;
    mode=oso_pad_context();
    merge_keys(keys,sample(mode),mode);
}

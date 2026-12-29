/* Called on the engine thread. An activation message may be late or absent
 * (overlays, a click on another window, or rapid Alt+Tab). Reconcile against
 * the real foreground window, without pausing the network or injecting keys. */
extern void oso_input_focus(int);
extern int oso_pad_enabled(void);
extern void oso_pad_read(HWND,unsigned char *);
extern LONG oso_blur_generation(void);

static int oso_input_active(INO_tdstDevice *device,int mouse)
{
    static int active[2];
    static LONG observed[2];
    LONG generation=oso_blur_generation();
    int current=INO_PC_g_hWnd && GetForegroundWindow()==INO_PC_g_hWnd && !IsIconic(INO_PC_g_hWnd);
    if (active[mouse]!=current || observed[mouse]!=generation) {
        int i;
        for (i=0;i<INO_C_wNbMaxDevice;++i) {
            if (INO_PC_SLOT_RECORD(i)!=device) continue;
            if (INO_PC_SLOT_SELECTOR(i)) IDirectInputDevice2_Unacquire(INO_PC_SLOT_DIDEV_B(i));
            else IDirectInputDevice_Unacquire(INO_PC_SLOT_DIDEV_A(i));
            break;
        }
        device->p_stState->ucStatus &= (unsigned char)~INO_C_ucAcquired;
        if (!mouse && !current && active[0]) oso_input_focus(0);
        observed[mouse]=oso_blur_generation();
        active[mouse]=current;
    }
    if (current && !mouse) oso_input_focus(1);
    return current;
}

/* A click used to restore focus must not fire in the game. Keep masking
 * only those buttons until they are physically released. */
static unsigned long oso_mouse_buttons(unsigned long buttons)
{
    static LONG generation;
    static unsigned long held;
    LONG blur=oso_blur_generation();
    if (generation!=blur) {
        generation=blur;
        held=buttons;
    }
    held&=buttons;
    return buttons&~held;
}

#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
int oso_vote_foreground(void)
{
    return INO_PC_g_hWnd && GetForegroundWindow()==INO_PC_g_hWnd && !IsIconic(INO_PC_g_hWnd);
}
#endif

static short oso_read_interactive(INO_tdstDevice *device)
{
    INO_tdstKeyboardState *state=(INO_tdstKeyboardState *)device->p_stState;
    static unsigned char held[256];
    static LONG generation;
    static int retry;
    unsigned char *keys;
    int i, foreground=oso_input_active(device,0);
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
    extern void oso_vote_sample(void *,int,LONG);
    static int vote_down;
    int raw_enter;
#endif
    LONG blur=oso_blur_generation();
    if (!foreground || generation!=blur) {
        memset(state->a_ucTabKey,0,sizeof state->a_ucTabKey);
        memset(held,0x80,sizeof held);
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
        oso_vote_sample(NULL,0,blur);
        vote_down=0;
#endif
        generation=blur;
    }
    if (!foreground) return 0;
    if (retry) state->ucStatus &= (unsigned char)~INO_C_ucAcquired;
    /* A failed native poll may or may not have flipped the tab. Never
     * expose an old tab or lose the SDL pad while DirectInput recovers. */
    i=state->wCurrentTab;
    retry=!INO_fn_wReadKeyboard(device);
    state->wCurrentTab=(unsigned short)(1-i);
    keys=state->a_ucTabKey[1-i];
    if (retry) {
        memset(keys,0,sizeof state->a_ucTabKey[0]);
        if (GetForegroundWindow()!=INO_PC_g_hWnd) {
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
            oso_vote_sample(NULL,0,blur);
            oso_input_focus(0);
#endif
            return 0;
        }
        for (i=1;i<256;++i) {
            UINT scan=(i&128) ? (0xe000|(i&127)) : i;
            /* Windows maps both scan pairs to Up/Page Up. During fallback,
             * only explicit numeric virtual keys may add jump or dive. */
            UINT vk=i==0x48 ? VK_NUMPAD8 : i==0x49 ? VK_NUMPAD9 :
                    MapVirtualKeyA(scan,MAPVK_VSC_TO_VK_EX);
            if (vk && (GetAsyncKeyState(vk)&0x8000)) keys[i]=0x80;
        }
        state->ucStatus |= INO_C_ucAcquired;
        state->ucStatus &= (unsigned char)~INO_C_ucAccessError;
    }
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
    raw_enter=keys[0x1c]&0x80;
#endif
    if (keys[DIK_LMENU] || keys[DIK_RMENU]) keys[0x1c]=keys[DIK_NUMPADENTER]=0;
    for (i=0;i<256;++i) {
        held[i]&=keys[i];
        keys[i]&=(unsigned char)~held[i];
    }
    oso_pad_read(INO_PC_g_hWnd,keys);
#if defined(OSO_WGL_GAMEPAD) && defined(OSO_CONTACT_GUEST)
    /* Preserve native tabs. Releasing Alt before Enter is not a press. */
    oso_vote_sample(INO_M_bDeviceReady(device) && !(state->ucStatus&INO_C_ucAccessError)
                    ? device : NULL,(keys[0x1c]&0x80) && !vote_down,blur);
    vote_down=(raw_enter && !held[0x1c]) || (keys[0x1c]&0x80);
#endif
    return 1;
}

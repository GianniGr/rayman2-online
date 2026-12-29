/* Included once in GAM_advset.c, immediately after the stock Port Options page.
 * The menu actor invokes the refresh action for the selected row on logic steps.
 * All menu and socket state stays on that thread, including keyboard edges. */
#include "../oso_net.h"
#include "oso_destination.h"
#include "INO/INO.h"
#include "GAM/Basic.h"
#include "oso_host_menu.h"
extern INO_tdhDevice INO_PC_g_a_hDevices[INO_C_wNbMaxDevice];

#define OSO_TITLE 19027
#define OSO_IP    19028
#define OSO_PORT  19029
#define OSO_JOIN  19030
#define OSO_INFO  19031
#define OSO_NAME  19032
#define OSO_LABEL 19033
#define OSO_HOST_GAME 19034
#define OSO_JOIN_GAME 19035
#define OSO_ADDRESS 19036
#define OSO_SLOT1 19037
#define OSO_SLOT2 19038
#define OSO_SLOT3 19039
#define OSO_BACK 19040
#define OSO_HOST_TITLE 19041
#define OSO_JOIN_TITLE 19042
#define OSO_CAPACITY 19043
#if OSO_CAPACITY >= 19000 + GAM_C_lNbAdvancedSettingsTexts
#error Multiplayer menu text outside native settings range
#endif

extern int oso_online_save_lock;
extern void oso_text_select(int row);
extern int oso_text_take(void);
static int oso_field;
static int oso_returning, oso_editing_name;
static char oso_draft[16];

static char oso_ip[16] = "127.0.0.1", oso_port[6] = "28772";
static char oso_note[48] = "/C:CHOOSE HOST OR JOIN";
enum { OSO_HOME, OSO_HOSTING, OSO_JOINING, OSO_LOBBY };
static int oso_panel, oso_starting, oso_slot_selected;
static int oso_disconnect_note, oso_preview;
static int oso_waiting, oso_replace[3] = {1, 1, 1};
static char oso_refresh[][18] = {
    "OSO:Refresh1", "OSO:Refresh2", "OSO:Refresh3", "OSO:Refresh4", "OSO:Refresh5",
    "OSO:Refresh6", "OSO:Refresh7"
};
static ACP_tdxBool oso_disabled(void) { return FALSE; }
static tdstPage oso_page;
static const tdstPageEntry oso_host_entries[] = {
    { OSO_SLOT1, "OSO:Slot1", NULL, NULL },
    { OSO_SLOT2, "OSO:Slot2", NULL, NULL },
    { OSO_SLOT3, "OSO:Slot3", NULL, NULL },
    { OSO_CAPACITY, "OSO:Capacity", NULL, NULL },
    { OSO_NAME, "OSO:Name", NULL, NULL },
    { OSO_BACK, "OSO:Back", NULL, &oso_page },
    { OSO_INFO, "OSO:Info", oso_disabled, NULL }
};
static tdstPage oso_host_page = { oso_host_entries, 7, OSO_HOST_TITLE, TRUE };
static const tdstPageEntry oso_join_entries[] = {
    { OSO_IP, "OSO:IP", NULL, NULL },
    { OSO_PORT, "OSO:Port", NULL, NULL },
    { OSO_JOIN, "OSO:Join", NULL, NULL },
    { OSO_LABEL, "OSO:Labels", NULL, NULL },
    { OSO_NAME, "OSO:Name", NULL, NULL },
    { OSO_BACK, "OSO:Back", NULL, &oso_page },
    { OSO_INFO, "OSO:Info", oso_disabled, NULL }
};
static tdstPage oso_join_page = { oso_join_entries, 7, OSO_JOIN_TITLE, TRUE };
static const tdstPageEntry oso_entries[] = {
    { OSO_HOST_GAME, "OSO:HostGame", NULL, &oso_host_page },
    { OSO_JOIN_GAME, "OSO:JoinGame", NULL, &oso_join_page },
    { OSO_ADDRESS, "OSO:HostAddress", NULL, NULL },
    { GAM_C_hAdvancedSettingsTitle, "OSO:Options", NULL, &gs_stPortOptions },
    { OSO_NAME, "OSO:Name", NULL, NULL },
    { OSO_LABEL, "OSO:Labels", NULL, NULL },
    { OSO_INFO, "OSO:Info", oso_disabled, NULL }
};
static tdstPage oso_page = { oso_entries, 7, OSO_TITLE, TRUE };

static int oso_multiplayer_page(const tdstPage *page)
{
    return page == &oso_page || page == &oso_host_page || page == &oso_join_page;
}

static const char *oso_hint(void)
{
    if (oso_panel==OSO_LOBBY) return !oso_lobby.port ? "SERVER OFFLINE" :
                                    oso_lobby.started ? "GAME IN PROGRESS" : "JOIN WHEN READY";
    return oso_panel == OSO_JOINING ? "TYPE IP OR PORT" :
           oso_panel == OSO_HOSTING ? "CHOOSE A CO-OP SAVE" :
           oso_lobby.port ? "OPEN YOUR LOBBY" : "CHOOSE HOST OR JOIN";
}

static void oso_menu_debug(const char *event)
{
#ifdef RAYMAN2_REGRESS
    const char *path = getenv("OSO_MENU_TRACE");
    if (path && REGRESS_fn_bActive()) {
        FILE *out = fopen(path, "a");
        if (out) {
            fprintf(out, "%lu %s %s %s %s\n", GAM_g_ulEngineTrameNumber, event,
                    oso_ip, oso_port, oso_note + 3);
            fclose(out);
        }
    }
#endif
}

/* Only pass known glyphs to the native text parser, never markup from a peer. */
static void oso_display_name(char out[16], const char *name)
{
    int n = 0;
    while (name && *name && n < 15) {
        unsigned char c = (unsigned char)*name++;
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        out[n++] = ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                    || c == '-' || c == ' ' || c == '_') ? (char)c : '-';
    }
    out[n] = 0;
}

static int oso_in_lobby(void)
{
    return oso_waiting && oso_lobby_status.capacity && oso_seat()>0;
}

void *oso_online_pause_page(void)
{
    return oso_online_save_lock && !oso_returning && !oso_waiting && oso_panel==OSO_HOME
        ? &oso_page.stComport : NULL;
}

/* Keep the stock page, font, camera and Back rule. A refusal must never
 * dispatch Connect, start a host or edit a field underneath the message. */
static int oso_version_panel;
static int oso_version_return;
static DWORD oso_version_since;

static int oso_incompatible(const char *reason)
{
    return !strcmp(reason,OSO_JOIN_VERSION) || !strcmp(reason,OSO_JOIN_PROTOCOL);
}

static char *oso_version_text(long handle)
{
    switch (handle) {
    case OSO_JOIN_TITLE: case OSO_HOST_TITLE: return "/C:CANNOT JOIN";
    case OSO_IP: case OSO_SLOT1: return "/C:YOU AND THE HOST";
    case OSO_PORT: case OSO_SLOT2: return "/C:ARE USING DIFFERENT";
    case OSO_JOIN: case OSO_SLOT3: return "/C:MOD VERSIONS";
    case OSO_LABEL: case OSO_CAPACITY: return "/C:UPDATE BOTH GAMES";
    case OSO_NAME: return "/C:TO THE SAME VERSION";
    case OSO_BACK: return "/C:BACK";
    default: return "/C: ";
    }
}

/* A refused automatic RESUME can arrive during gameplay. Let the usual
 * teardown finish. Start the notice clock only on the returned Menu. */
/* Stock Menu intelligence (PLAN, "Menu (measured)"): I0/I1 set up the
 * front end; I2 owns its confirm rule. Bind only the actor found by the
 * native website-call scan, before the stock rules are patched. */
static AI_tdstMind *oso_notice_mind;
static AI_tdstComport *oso_notice_pages;

static void oso_notice_detach(void)
{
    /* 1 is the pending reason, still crossing the online teardown. */
    if (oso_version_return>=2) oso_version_return=0;
    oso_notice_mind=NULL;
    oso_notice_pages=NULL;
}

int oso_version_return_notice(void)
{
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *script;
    AI_tdstComport *first=oso_notice_pages;
    if (oso_version_return<2) return 0;
    if (GetTickCount()-oso_version_since<7000u && !oso_online_save_lock &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        !_stricmp(fn_p_szGetLevelName(),"Menu") && first && oso_notice_mind &&
        (ai=oso_notice_mind->p_stIntelligence) && ai->p_p_stScriptAI &&
        (script=*ai->p_p_stScriptAI) && script->p_stComport==first && script->ulNbComport>2) {
        void *page=ai->p_stCurrentComport, *prev=ai->p_stPrevComport;
        /* Even a round trip between draws leaves the last comport in prev. */
        /* The PC return observed in route39-91d4b551 is I0 -> I11.
         * Options is I3, then I1 -> I11 on Back. Never rearm on Back.
         * Stay on the same initial page until dismissal or expiry. */
        if (script->ulNbComport==27 && page==first+11 && prev==first &&
            (oso_version_return==2 || oso_version_return==4)) {
            oso_version_return=4;
            return 1;
        }
        if (oso_version_return!=4 && (!prev || prev==first || prev==first+1 || prev==first+2)) {
            if (page==first+2) {
                oso_version_return=3;
                return 1;
            }
            if (oso_version_return==2 && (page==first || page==first+1)) return 0;
        }
    }
    oso_notice_detach();
    return 0;
}

static int oso_info_row(const tdstPage *page,long row)
{
    if (!oso_multiplayer_page(page)) return 0;
    if (oso_version_panel && (page==&oso_join_page || page==&oso_host_page))
        return row!=6;
    if (row==7) return 1;
    if (page==&oso_page) return row==3 && oso_lobby.port && !oso_online_save_lock;
    if (page==&oso_host_page && oso_panel==OSO_LOBBY) return row>1 && row<6;
    if (page==&oso_join_page && oso_in_lobby()) return row!=3 && row!=6;
    return 0;
}

static char *oso_lobby_text(long handle)
{
    static char lines[4][40], title[40];
    int seat, connected=oso_in_lobby();
    char clean[16];
    if (handle==OSO_JOIN_TITLE) return "/C:SERVER LOBBY";
    if (handle==OSO_HOST_TITLE) {
        if (!oso_lobby.port) return "/C:SERVER OFFLINE";
        if (oso_lobby.story>=1 && oso_lobby.story<=3)
            snprintf(title,sizeof title,"/C:LOBBY - STORY %u",oso_lobby.story);
        else strcpy(title,oso_lobby.story ? "/C:STORY LOBBY" : "/C:QUICK PLAY LOBBY");
        oso_menu_debug(title+3);
        return title;
    }
    if (handle==OSO_SLOT1 || handle==OSO_JOIN) {
        if (!connected) return oso_waiting ? "/C:CANCEL" : oso_lobby.port ? "/C:JOIN" : "/C:RETRY";
        if (oso_lobby_status.can_start && oso_lobby_status.owner==(unsigned)oso_seat()) {
            oso_menu_debug("start-button");
            return "/C:START GAME";
        }
        return (oso_lobby_status.ready & (1u<<(oso_seat()-1))) ? "/C:UNREADY" : "/C:READY";
    }
    if (handle==OSO_SLOT2 || handle==OSO_IP) seat=0;
    else if (handle==OSO_SLOT3 || handle==OSO_PORT) seat=1;
    else if (handle==OSO_CAPACITY || handle==OSO_LABEL) seat=2;
    else if (handle==OSO_NAME) seat=3;
    else return NULL;
    if ((unsigned)seat>=(connected ? oso_lobby_status.capacity : oso_lobby.capacity)) return "/C: ";
    if (connected || !oso_lobby.started) {
        int present=connected ? (oso_roster() & (1u<<seat))!=0 : oso_lobby.players[seat][0]!=0;
        unsigned ready=connected ? oso_lobby_status.ready : oso_lobby.ready;
        oso_display_name(clean,!present ? "OPEN" : connected ? oso_name(seat+1) : oso_lobby.players[seat]);
        snprintf(lines[seat],sizeof lines[seat],"/C:P%d %.12s%s",seat+1,clean,
                 !present ? "" : (ready & (1u<<seat)) ? " READY" : " WAIT");
    } else {
        oso_display_name(clean,oso_lobby.players[seat]);
        snprintf(lines[seat],sizeof lines[seat],"/C:P%d - %s",seat+1,*clean ? clean : "OPEN");
    }
    oso_menu_debug(lines[seat]+3);
    return lines[seat];
}

/* The offline Host and Join actions have no subpage during a live game.
 * The same two selectable rows become personal recovery controls. */
static unsigned oso_destination_seat;
static unsigned long oso_destination_generation;

static unsigned oso_next_destination(unsigned previous,int step)
{
    int i=(int)previous;
    for (unsigned j=0;j<4;j++) {
        i=step<0 ? (i<=1 ? 4 : i-1) : (i>=4 ? 1 : i+1);
        if (oso_rescue_generation(i)) return (unsigned)i;
    }
    return 0;
}

static int oso_destination_keys(void)
{
    for (unsigned d=0;d<INO_C_wNbMaxDevice;d++) {
        INO_tdhDevice dev=INO_PC_g_a_hDevices[d];
        INO_tdstKeyboardState *state;
        if (!dev || !dev->p_stState || INO_M_uwType(dev)!=INO_C_uwKeyboard ||
            !INO_M_bDeviceReady(dev)) continue;
        state=(INO_tdstKeyboardState *)dev->p_stState;
        if (state->wCurrentTab>1 || (state->ucStatus&INO_C_ucAccessError)) continue;
        const unsigned char *a=state->a_ucTabKey[state->wCurrentTab];
        const unsigned char *b=state->a_ucTabKey[1-state->wCurrentTab];
        int right=!!(a[0xcd]&~b[0xcd]&INO_C_ucKeyDown);
        int left=!!(a[0xcb]&~b[0xcb]&INO_C_ucKeyDown);
        if (left!=right) {
            oso_destination_seat=oso_next_destination(oso_destination_seat,right-left);
            return 1;
        }
    }
    return 0;
}

static char *oso_rescue_label(void)
{
    static char line[52];
    char clean[16];
    if (!oso_rescue_generation(oso_destination_seat))
        oso_destination_seat=oso_next_destination(0,1);
    oso_destination_generation=oso_rescue_generation(oso_destination_seat);
    if (!oso_destination_generation) return "/C:TELEPORT - NO TEAMMATE";
    oso_display_name(clean,oso_name(oso_destination_seat));
    snprintf(line,sizeof line,"/C:TELEPORT TO P%u %.12s",oso_destination_seat,clean);
    return line;
}


static char *oso_text(long handle)
{
    static char ip[40], port[32], name[48], players[2][64], slots[3][64], address[64];
    char clean[16];
    if (oso_version_panel) return oso_version_text(handle);
    if (oso_panel==OSO_LOBBY || oso_in_lobby()) {
        char *line=oso_lobby_text(handle);
        if (line) return line;
    }
    if (handle==OSO_HOST_GAME && !oso_online_save_lock) {
        if (oso_lobby.port) return "/C:MY SERVER";
    }
    if (handle == OSO_HOST_GAME || handle == OSO_JOIN_GAME) {
        if (!oso_online_save_lock || oso_returning)
            return handle == OSO_HOST_GAME ? "/C:HOST GAME" : "/C:JOIN GAME";
        return handle==OSO_HOST_GAME ? "/C:I AM STUCK" : oso_rescue_label();
    }
    if (handle == OSO_ADDRESS && oso_online_save_lock && !oso_returning)
        return "/C:DISCONNECT";
    if (handle==OSO_ADDRESS && oso_lobby.port && !oso_online_save_lock) {
        snprintf(address,sizeof address,"/C:LOCAL PORT - %u",oso_lobby.port);
        return address;
    }
    if (handle==OSO_INFO && oso_online_save_lock && !oso_returning &&
        !oso_editing_name && !oso_reconnecting()) {
        const char *move=oso_rescue_notice();
        if (move) return (char *)move;
    }
    if (handle == OSO_ADDRESS || (handle == OSO_INFO && oso_online_save_lock &&
            !oso_returning && !oso_editing_name && !oso_reconnecting() && oso_host_active())) {
        snprintf(address, sizeof address, "%s", oso_host_address());
        oso_menu_debug(address + 3);
        return address;
    }
    if (handle >= OSO_SLOT1 && handle <= OSO_SLOT3) {
        int i = (int)(handle - OSO_SLOT1);
        if (oso_waiting && oso_slot_selected == i + 1) return "/C:CANCEL";
        snprintf(slots[i], sizeof slots[i], "%s", oso_host_slot(i + 1, 0));
        oso_menu_debug(slots[i] + 3);
        return slots[i];
    }
    if (oso_online_save_lock && !oso_returning && (handle == OSO_IP || handle == OSO_PORT)) {
        int slot = handle == OSO_IP ? 1 : 2;
        char *line = players[slot - 1];
        if (oso_roster() & 12u) {
            int col;
            size_t used=0;
            for (col=0;col<2;++col) {
                int id=(slot-1)*2+col+1;
                int mine=oso_seat()==id;
                const char *label=(oso_roster() & (1u<<(id-1))) ? oso_name(id) : "EMPTY";
                oso_display_name(clean,label);
                used+=(size_t)snprintf(line+used,64-used,"%sP%d %.15s%s",
                    col ? "   " : "/C:",id,clean,mine ? " YOU" : "");
            }
            oso_menu_debug(line+3);
            return line;
        }
        oso_display_name(clean, oso_name(slot));
        if (oso_roster() & (1u << (slot - 1)))
            sprintf(line, "/C:P%d - %s%s", slot, clean, oso_seat() == slot ? " - YOU" : "");
        else sprintf(line, "/C:P%d - EMPTY", slot);
        oso_menu_debug(line + 3);
        return line;
    }
    switch (handle) {
    case OSO_TITLE: oso_menu_debug("title"); return "/C:MULTIPLAYER";
    case OSO_HOST_TITLE: oso_menu_debug("host-title"); return "/C:HOST GAME";
    case OSO_JOIN_TITLE: oso_menu_debug("join-title"); return "/C:JOIN GAME";
    case OSO_CAPACITY: {
        static char limit[32];
        snprintf(limit, sizeof limit, "/C:MAX PLAYERS - %u", oso_host_capacity);
        oso_menu_debug(limit + 3);
        return limit;
    }
    case OSO_BACK: return "/C:BACK";
    case OSO_IP: sprintf(ip, "/C:%sIP - %s", oso_field==1 ? "EDIT " : "", *oso_ip ? oso_ip : "..."); return ip;
    case OSO_PORT: sprintf(port, "/C:%sPORT - %s", oso_field==2 ? "EDIT " : "", *oso_port ? oso_port : "..."); return port;
    case OSO_JOIN: return oso_waiting ? "/C:CANCEL" : oso_online_save_lock ? "/C:DISCONNECT" : "/C:CONNECT";
    case OSO_NAME:
        oso_display_name(clean, oso_editing_name ? oso_draft : oso_name(0));
        sprintf(name, "/C:%s - %s", strlen(clean)>6 ? "NAME" : "DISPLAY NAME", clean[0] ? clean : "...");
        oso_menu_debug(name + 3);
        return name;
    case OSO_LABEL:
        oso_menu_debug(oso_labels() ? "labels-on" : "labels-off");
        return oso_labels() ? "/C:NAMEPLATES - ON" : "/C:NAMEPLATES - OFF";
    case OSO_INFO:
        if (oso_online_save_lock && !oso_returning && !oso_editing_name && oso_reconnecting()) {
            static char recovery[40];
            snprintf(recovery,sizeof recovery,"/C:%s",oso_recovery_notice());
            return recovery;
        }
        if (oso_online_save_lock && !oso_returning && !oso_editing_name)
            return "/C:ONLINE - SAVING OFF";
        return oso_note;
    default: return oso_note;
    }
}

/* Restrict engine text to a short alphabet. Slashes introduce font commands. */
static void oso_note_set(const char *text)
{
    oso_disconnect_note=0;
    int n = 3;
    if (!text || !text[0]) text = "CONNECTION FAILED";
    while (*text && n < 32) {
        int c = (unsigned char)*text++;
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        oso_note[n++] = ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                         || c == '-' || c == '.' || c == '%') ? (char)c : ' ';
    }
    oso_note[n] = 0;
}

int oso_valid_ip(const char *s)
{
    int i, nonzero = 0;
    for (i = 0; i < 4; ++i) {
        const char *part = s;
        int n = 0;
        while (*s >= '0' && *s <= '9') {
            n = n * 10 + *s++ - '0';
            if (n > 255 || s - part > 3) return 0;
        }
        if (s == part || (s - part > 1 && part[0] == '0')) return 0;
        if (i < 3 && *s++ != '.') return 0;
        nonzero |= n;
    }
    return !*s && nonzero;
}

/* Only the interactive Windows client uses the launcher's per-user INI.
 * Read once so backing out and reopening Join Game keeps unfinished edits. */
static void oso_join_preference(int save)
{
#if defined(_WIN32) && defined(OSO_WGL_GAMEPAD)
    static int loaded;
    WCHAR path[1024], value[sizeof oso_ip + 1];
    char candidate[sizeof oso_ip];
    DWORD length, i;
    if (!save && loaded) return;
    if (getenv("R2_REGRESS_OUT") || getenv("R2_REGRESS_INPUT") ||
        getenv("OSO_DEMO_WINDOW") || getenv("OSO_DIR")) return;
#ifdef RAYMAN2_REGRESS
    if (REGRESS_fn_bActive()) return;
#endif
    length = GetEnvironmentVariableW(L"OSO_SETTINGS", path, 1024);
    if (length < 3 || length >= 1024 || path[1] != L':' ||
        (path[2] != L'\\' && path[2] != L'/')) return;
    if (save) {
        /* Connect has already checked the complete address and port. */
        for (i = 0; oso_ip[i]; ++i) value[i] = oso_ip[i];
        value[i] = 0;
        WritePrivateProfileStringW(L"Client", L"LastJoinIP", value, path);
        return;
    }
    loaded = 1;
    /* One extra character distinguishes a full-length IP from truncation. */
    length = GetPrivateProfileStringW(L"Client", L"LastJoinIP", L"", value,
                                      sizeof value / sizeof value[0], path);
    if (!length || length >= sizeof candidate) return;
    for (i = 0; i < length; ++i) {
        if (value[i] > 127) return;
        candidate[i] = (char)value[i];
    }
    candidate[length] = 0;
    if (oso_valid_ip(candidate)) strcpy(oso_ip, candidate);
#endif
}

static void oso_commit_name(void)
{
    if (oso_editing_name) {
        size_t n = strlen(oso_draft);
        while (n && oso_draft[n-1] == ' ') oso_draft[--n] = 0;
        oso_set_name(oso_draft);
        oso_editing_name = 0;
        oso_replace[2] = 1;
        oso_note_set(oso_hint());
    }
}

static int oso_edit(int row, char ch)
{
    int isname = row == 5;
    int field = isname ? 2 : row - 1;
    char *value = isname ? oso_draft : row == 1 ? oso_ip : oso_port;
    size_t n, cap = row == 2 ? sizeof(oso_port) : sizeof(oso_ip);
    if (oso_waiting || (!isname && (oso_panel != OSO_JOINING || row < 1 || row > 2 || oso_online_save_lock))) return 0;
    if (isname && !oso_editing_name) snprintf(oso_draft, sizeof(oso_draft), "%.15s", oso_name(0));
    n = strlen(value);
    if (ch == '\b') {
        if (n) value[n - 1] = 0;
    } else if (ch == 127) {
        value[0] = 0;
    } else if ((ch >= '0' && ch <= '9') || (row == 1 && ch == '.') ||
               (isname && ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                ch == ' ' || ch == '-' || ch == '_'))) {
        if (oso_replace[field]) n = 0;
        if (!n && ch == ' ') return 0;
        if (n + 1 >= cap) return 0;
        value[n] = ch;
        value[n + 1] = 0;
    } else return 0;
    oso_replace[field] = 0;
    if (isname) oso_editing_name = 1;
    oso_note_set(isname ? "ENTER TO APPLY" : "DOWN TO CONNECT");
    oso_menu_debug("edit");
    return 1;
}

static int oso_read_keys(int row)
{
    static const unsigned char keys[] = {
        2,3,4,5,6,7,8,9,10,11,0x34,0x0e,0xd3,
        0x4f,0x50,0x51,0x4b,0x4c,0x4d,0x47,0x48,0x49,0x52,0x53
    };
    static const char chars[] = "1234567890.\b\1771234567890.";
    int d, changed = 0;
    if (row > 2 && row != 5) return 0;
    if (row != 5 && (oso_panel != OSO_JOINING || oso_online_save_lock)) return 0;
    if (row==1 || row==2) {
        int ch;
        while ((ch=oso_text_take())!=0) changed |= oso_edit(row,(char)ch);
        /* Scripted tests can provide DirectInput without window messages.
         * Real typing uses only the window queue to avoid double digits. */
#ifdef RAYMAN2_REGRESS
        if (!REGRESS_fn_bActive() || changed) return changed;
#else
        return changed;
#endif
    }
    for (d = 0; d < INO_C_wNbMaxDevice; ++d) {
        INO_tdhDevice dev = INO_PC_g_a_hDevices[d];
        INO_tdstKeyboardState *state;
        unsigned int i, cur;
        if (!dev || !dev->p_stState || INO_M_uwType(dev) != INO_C_uwKeyboard) continue;
        state = (INO_tdstKeyboardState *)dev->p_stState;
        cur = state->wCurrentTab;
        if (cur > 1 || !(state->ucStatus & INO_C_ucConnected)) continue;
        for (i = 0; i < sizeof(keys); ++i) {
            if ((state->a_ucTabKey[cur][keys[i]] & INO_C_ucKeyDown)
                && !(state->a_ucTabKey[1 - cur][keys[i]] & INO_C_ucKeyDown))
                changed |= oso_edit(row, chars[i]);
        }
        if (row == 5) {
            static const unsigned char codes[] = {
                16,17,18,19,20,21,22,23,24,25,30,31,32,33,34,35,36,37,38,
                44,45,46,47,48,49,50,57,12
            };
            const unsigned char *now = state->a_ucTabKey[cur];
            const unsigned char *before = state->a_ucTabKey[1 - cur];
            int shift = (now[42] | now[54]) & INO_C_ucKeyDown;
            const char *input = shift ? "QWERTYUIOPASDFGHJKLZXCVBNM _" : "qwertyuiopasdfghjklzxcvbnm -";
            for (i = 0; i < sizeof(codes); ++i)
                if ((now[codes[i]] & INO_C_ucKeyDown) && !(before[codes[i]] & INO_C_ucKeyDown))
                    changed |= oso_edit(5, input[i]);
        }
        break;
    }
    return changed;
}

static void oso_menu_cancel(void)
{
    oso_text_select(0);
    oso_field = 0;
    oso_commit_name();
    if (oso_waiting) {
        oso_leave();
        if (oso_slot_selected) oso_host_stop();
        oso_starting = oso_slot_selected = 0;
        oso_waiting = 0;
    }
    oso_replace[0] = oso_replace[1] = oso_replace[2] = 1;
    oso_note_set(oso_hint());
}

static void oso_host_failed(const char *reason)
{
    char note[48];
    snprintf(note, sizeof note, "HOST - %.22s", reason && *reason ? reason : "START FAILED");
    oso_menu_cancel();
    oso_note_set(note);
    oso_menu_debug("host-failed");
}

static void oso_exit_online(void)
{
    if (!oso_online_save_lock || oso_returning) return;
    oso_returning = 1;
    oso_menu_debug("disconnect");
    oso_leave();
    if (oso_host_active()) oso_host_stop();
    oso_panel = OSO_HOME;
    oso_starting = oso_slot_selected = oso_waiting = 0;
    oso_menu_cancel();
    GAM_fn_vAskToChangeLevel("Menu", FALSE);
}

/* The transport validates campaign names. Use a mutable local copy for the
 * engine API, which immediately copies it into szNextLevelName. */
static void oso_load_host_level(const char *event)
{
    const char *level = oso_level();
    const char *request = oso_level_request();
    char name[GAM_C_MAX_NAME_LEVEL];
    if (!oso_destination_valid(level, request, sizeof name) || !_stricmp(level, "Menu")) {
        oso_menu_debug("invalid-level");
        oso_exit_online();
        return;
    }
    strcpy(name, request);
    oso_menu_debug(event);
    oso_menu_debug(name);
    oso_entry(&g_stEngineStructure.ucPreviousLevel, &g_stEngineStructure.ucExitIdToQuitPrevLevel,
              &g_stEngineStructure.ucLevelGlobalCounter);
    if (!_stricmp(fn_p_szGetLevelName(),level) && strchr(name,'$')) {
        /* A suffixed request on the current map takes the in-place shortcut
         * or silently returns. Host reloads need a fresh client world even
         * on reconnect, so ask for the load before restoring the link. */
        char bare[GAM_C_MAX_NAME_LEVEL];
        strcpy(bare,level);
        GAM_fn_vAskToChangeLevel(bare,FALSE);
        fn_vSetNextLevelName(name);
    } else GAM_fn_vAskToChangeLevel(name, FALSE);
}

/* Preserve the save guard through the last online frame and level teardown. */
void oso_menu_frame(void)
{
    static int retries;
#ifdef OSO_CONTACT_GUEST
    /* A hidden frame or invalid viewport can skip the HUD entirely. */
    if (oso_version_return>=2) oso_version_return_notice();
#endif
    if (!oso_online_save_lock || g_stEngineStructure.eEngineMode != E_EM_ModePlaying) return;
    if (!_stricmp(fn_p_szGetLevelName(), "Menu")) {
        retries = 0;
        oso_leave();
        if (oso_host_active()) oso_host_stop();
        oso_panel = OSO_HOME;
        oso_starting = oso_slot_selected = oso_waiting = 0;
        oso_returning = oso_online_save_lock = 0;
        if (oso_version_return==1) {
            oso_version_return=2;
            oso_version_since=GetTickCount();
        }
        oso_menu_debug("offline");
    } else if (oso_returning) return;
    else if (oso_reconnecting()) return;
    else if (!oso_seat()) {
        /* Leaving clears the transport status. Keep the final reason for
         * the next Multiplayer visit, until an edit or explicit action. */
        char reason[48];
        snprintf(reason,sizeof reason,"%s",oso_status());
        oso_version_return=oso_incompatible(reason);
        oso_exit_online();
        oso_note_set(reason);
        oso_disconnect_note=1;
    }
    else {
        /* Allow the newly loaded map to finish its first gameplay update.
         * Leave both pending edges queued until the next frame. */
        if (GAM_g_ulEngineTrameNumber <= 1) return;
        /* Consume both edges even when restart and transition arrive in one
         * snapshot. A repeated level announcement alone never restarts it. */
        int changed = oso_level_changed();
        int restart = oso_restarted();
        int different = _stricmp(fn_p_szGetLevelName(), oso_level()) != 0;
        if (changed && (different || strchr(oso_level_request(),'$') || fn_lGetSubMapNumber())) {
            retries = different ? 3 : 0;
            oso_load_host_level("campaign-level");
        } else if (restart)
            oso_load_host_level("team-restart");
        else if (oso_retry_destination(oso_snapshot_tick()!=0, different, &retries))
            oso_load_host_level("campaign-retry");
    }
}

static int oso_menu_tick(int row)
{
    static int last;
    static char prev[80];
    int changed = 0;
    int field = oso_panel == OSO_JOINING && !oso_online_save_lock && !oso_waiting &&
                (row==1 || row==2) ? row : 0;
    if (oso_version_panel) return 0;
    oso_notice_detach();
    if (!oso_online_save_lock && oso_panel!=OSO_JOINING && oso_lobby_refresh(0)) {
        if (!oso_waiting && !oso_editing_name && !oso_disconnect_note)
            oso_note_set(oso_panel==OSO_HOSTING && oso_lobby.port ? "BACK FOR MY SERVER" : oso_hint());
        changed=1;
    }
    /* Read the launcher preview only on selection changes. Preserve any
     * launch failure until the host deliberately changes rows. */
    if (oso_panel == OSO_HOSTING && !oso_online_save_lock && !oso_waiting) {
        int selected = row>=1 && row<=3 ? row : 0;
        if (selected != oso_preview) {
            oso_preview = selected;
            oso_note_set(selected ? oso_host_slot(selected, 1) + 3 : oso_hint());
            if (selected) oso_menu_debug(oso_note + 3);
            changed = 1;
        }
    }
    if (oso_field != field) {
        oso_field = field;
        oso_text_select(field);
        if (field) {
            oso_replace[field-1] = 1;
            if (!oso_disconnect_note)
                oso_note_set(field==1 ? "TYPE IP - DOWN FOR PORT" : "TYPE PORT - DOWN TO CONNECT");
        }
        changed = 1;
    }
    if (last != row && row >= 1 && row <= 7) { last = row; oso_menu_debug(oso_refresh[row - 1]); }
    if (row != 5 && oso_editing_name) { oso_commit_name(); changed = 1; }
    if (!oso_waiting) {
        if (oso_online_save_lock && !oso_returning) {
            static const char *notice;
            const char *next=oso_rescue_notice();
            if (row==2 && oso_destination_keys()) changed=1;
            if (notice!=next || oso_destination_generation!=oso_rescue_generation(oso_destination_seat) ||
                (!oso_destination_seat && oso_next_destination(0,1)))
                changed=1;
            notice=next;
            char current[80];
            snprintf(current, sizeof(current), "%u:%.15s:%.15s:%.15s:%.15s",
                     oso_roster(), oso_name(1), oso_name(2), oso_name(3), oso_name(4));
            if (oso_reconnecting()) snprintf(current,sizeof current,"%s",oso_recovery_notice());
            if (strcmp(prev, current)) { strcpy(prev, current); changed = 1; }
        }
        return changed | (oso_panel==OSO_LOBBY ? 0 : oso_read_keys(row));
    }
    if (oso_starting) {
        char ip[16] = {0}, port[6] = {0}, error[48] = {0};
        int ready = oso_host_poll(ip, port, error);
        if (!ready) return changed;
        if (ready < 0) {
            oso_host_failed(error);
            return 1;
        }
        oso_starting = 0;
        if (!oso_valid_ip(ip) || atoi(port) < 1 || atoi(port) > 65535) {
            oso_host_failed("BAD ADDRESS OR PORT");
            return 1;
        }
        if (!oso_join(ip, (unsigned short)atoi(port))) {
            oso_host_failed(oso_status());
            return 1;
        }
        oso_note_set("HOST - CONNECTING");
        oso_menu_debug("host-join");
        return 1;
    }
    oso_poll();
    if (oso_in_lobby()) {
        static char old[128];
        char current[128];
        unsigned mine=1u<<(oso_seat()-1);
        const char *hint=!(oso_lobby_status.ready & mine) ? "SELECT READY" :
            oso_lobby_status.can_start ? (oso_lobby_status.owner==(unsigned)oso_seat() ?
                                         "ALL PLAYERS READY" : "WAITING FOR HOST") :
            "WAITING FOR PLAYERS";
        snprintf(current,sizeof current,"%u:%u:%u:%u:%u:%.15s:%.15s:%.15s:%.15s",oso_roster(),
                 oso_lobby_status.owner,oso_lobby_status.ready,oso_lobby_status.can_start,mine,
                 oso_name(1),oso_name(2),oso_name(3),oso_name(4));
        if (strcmp(current,old) || strcmp(oso_note+3,hint)) {
            strcpy(old,current);
            oso_note_set(hint);
            changed=1;
        }
        return changed;
    }
    if (oso_reconnecting()) {
        const char *notice=oso_recovery_notice();
        if (!strcmp(oso_note+3,notice)) return changed;
        oso_note_set(notice);
        return 1;
    }
    if (oso_seat() > 0) {
        float positions[2][3];
        if (!oso_client_snapshot(positions)) {
            const char *waiting = oso_slot_selected ? "HOST - LOADING GAME" :
                                  oso_panel==OSO_LOBBY && oso_lobby.started ? "LOADING GAME" : "WAITING FOR HOST";
            if (strcmp(oso_note + 3, waiting) == 0) return changed;
            oso_note_set(waiting);
            return 1;
        }
        oso_waiting = 0;
        oso_panel = OSO_HOME;
        oso_slot_selected = 0;
        oso_online_save_lock = 1;
        oso_note_set("CONNECTED");
        /* Multiple host frames may arrive during the handshake. The initial
         * load uses the latest complete frame, superseding all older edges. */
        (void)oso_level_changed();
        (void)oso_restarted();
        oso_load_host_level("start-session");
        return 0;
    }
    if (oso_pending()) return changed;
    if (oso_incompatible(oso_status())) {
        oso_menu_cancel();
        oso_version_panel=1;
        oso_note_set(OSO_JOIN_VERSION);
        oso_menu_debug("version-refused");
        return 1;
    }
    if (oso_slot_selected) {
        oso_host_failed(oso_status());
        return 1;
    }
    oso_waiting = 0;
    oso_note_set(oso_status());
    return 1;
}

static void oso_action(const char *action)
{
    if (strcmp(action,"OSO:IP") && strcmp(action,"OSO:Port")) {
        oso_text_select(0);
        oso_field = 0;
    }
    oso_menu_debug(action);
    oso_notice_detach();
    if (oso_version_panel) {
        oso_version_panel=0;
        if (strcmp(action,"OSO:Back")) {
            oso_menu_cancel();
            return;
        }
    }
    if (!strcmp(action, "OSO:Back")) {
        oso_panel = OSO_HOME;
        oso_menu_cancel();
    } else if (oso_in_lobby()) {
        if (!strcmp(action,"OSO:Join") || !strcmp(action,"OSO:Slot1")) oso_lobby_confirm();
    } else if (oso_waiting) {
        if ((oso_panel==OSO_LOBBY && !strcmp(action,"OSO:Slot1")) ||
            !strcmp(action,"OSO:Join") || (!strncmp(action,"OSO:Slot",8) &&
            action[8] == '0' + oso_slot_selected)) oso_menu_cancel();
    } else if (!strcmp(action,"OSO:HostGame") || !strcmp(action,"OSO:JoinGame")) {
        if (oso_online_save_lock) {
            if (!oso_returning && !oso_reconnecting()) {
                if (!strcmp(action,"OSO:HostGame")) oso_request_rescue(0,0);
                else oso_request_rescue(oso_destination_seat ? oso_destination_seat : 5,
                                        oso_destination_generation);
            }
            return;
        }
        oso_preview = 0;
        oso_lobby_refresh(1);
        oso_panel = !strcmp(action,"OSO:JoinGame") ? OSO_JOINING :
                    oso_lobby.port ? OSO_LOBBY : OSO_HOSTING;
        if (oso_panel == OSO_JOINING) oso_join_preference(0);
        oso_menu_cancel();
    } else if (oso_panel==OSO_LOBBY) {
        if (strcmp(action,"OSO:Slot1")) return;
        oso_lobby_refresh(1);
        if (!oso_lobby.port) oso_note_set("SERVER OFFLINE");
        else if (oso_join("127.0.0.1",oso_lobby.port)) {
            oso_waiting=1;
            oso_note_set("CONNECTING");
            oso_menu_debug("lobby-join");
        } else oso_note_set(oso_status());
    } else if (!strcmp(action,"OSO:HostAddress")) {
        if (oso_online_save_lock) oso_exit_online();
        else if (oso_lobby.port) oso_note_set("OPEN MY SERVER TO JOIN");
        else {
            oso_host_next_address();
            oso_note_set("HOST - SHARE THIS IP");
        }
    } else if (!strcmp(action,"OSO:Capacity")) {
        if (oso_panel==OSO_HOSTING && !oso_online_save_lock) {
            oso_host_capacity=oso_host_capacity==4 ? 2 : oso_host_capacity+1;
            oso_note_set("SELECT A SAVE TO HOST");
        }
    } else if (!strncmp(action,"OSO:Slot",8)) {
        int slot = action[8] - '0';
        if (oso_panel != OSO_HOSTING || oso_online_save_lock || slot < 1 || slot > 3) return;
        oso_lobby_refresh(1);
        if (oso_lobby.port) { oso_note_set("BACK FOR MY SERVER"); return; }
        oso_waiting = oso_starting = 1;
        oso_slot_selected = slot;
        oso_note_set("HOST - STARTING GAME");
        oso_menu_debug("host-start");
        if (!oso_host_begin(slot)) oso_host_failed("UNAVAILABLE");
    } else if (strcmp(action, "OSO:Join") == 0) {
        long port = atol(oso_port);
        if (oso_online_save_lock) oso_exit_online();
        else if (!oso_valid_ip(oso_ip)) oso_note_set("INVALID IP ADDRESS");
        else if (port < 1 || port > 65535) oso_note_set("PORT 1 TO 65535");
        else {
            if (oso_panel == OSO_JOINING) oso_join_preference(1);
            if (oso_join(oso_ip, (unsigned short)port)) {
                oso_waiting = 1;
                oso_note_set("CONNECTING");
            } else oso_note_set(oso_status());
        }
    } else if (!strcmp(action, "OSO:Name")) {
        if (oso_editing_name) oso_commit_name();
        else { oso_replace[2] = 1; oso_note_set("TYPE TO REPLACE"); }
    } else if (!strcmp(action, "OSO:Labels")) {
        oso_commit_name();
        oso_set_labels(!oso_labels());
    } else if (!strcmp(action, "OSO:IP") || !strcmp(action, "OSO:Port")) {
        if (!oso_waiting && !oso_online_save_lock) {
            oso_replace[action[4] == 'P'] = 1;
            oso_note_set(!strcmp(action,"OSO:IP") ? "TYPE IP - DOWN FOR PORT" : "TYPE PORT - DOWN TO CONNECT");
        }
    } else oso_menu_cancel();
}

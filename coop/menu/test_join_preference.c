/* Offline fixture: compile against the installed menu with /O2 /Gy /link /OPT:REF.
 * Run from an empty scratch directory. Each invocation is a fresh client. */
#include <assert.h>
#include "AI/AI_types.h"
#include "GAM/GAM_types.h"
#include "GAM/GAM_advset.h"
#include "app/regress.h"

typedef struct Page tdstPage;
typedef struct {
    long id;
    char *action;
    ACP_tdxBool (*enabled)(void);
    tdstPage *sub;
} tdstPageEntry;
struct Page { const tdstPageEntry *entries; long count, title; int own; AI_tdstComport stComport; };
static tdstPage gs_stPortOptions;
#include <oso_menu.h>
#include <oso_text_input.h>

GAM_tdstEngineStructure g_stEngineStructure;
INO_tdhDevice INO_PC_g_a_hDevices[INO_C_wNbMaxDevice];
int oso_online_save_lock;
OsoLobbyStatus oso_lobby_status;
static int calls, active, connecting;
static char destination[16];
int REGRESS_fn_bActive(void) { return active; }
int oso_join(const char *ip, unsigned short port)
{
    assert(port);
    ++calls;
    strcpy(destination, ip);
    return connecting;
}
int oso_seat(void) { return 0; }
void oso_leave(void) {}
void oso_lobby_confirm(void) { assert(0); }
const char *oso_name(int slot) { return ""; }
void oso_set_name(const char *name) {}
int oso_labels(void) { return 0; }
void oso_set_labels(int enabled) {}
const char *oso_status(void) { return "Offline"; }
void GAM_fn_vAskToChangeLevel(char *name, ACP_tdxBool autosave) { assert(0); }
char *fn_p_szGetLevelName(void) { return ""; }
void fn_vSetNextLevelName(char *name) { assert(0); }
long fn_lGetSubMapNumber(void) { return 0; }
const char *oso_level(void) { return ""; }
const char *oso_level_request(void) { return ""; }
int oso_entry(unsigned char *a, unsigned char *b, unsigned char *c) { return 0; }
int oso_level_changed(void) { return 0; }
int oso_restarted(void) { return 0; }
int oso_reconnecting(void) { return 0; }
unsigned long oso_snapshot_tick(void) { return 0; }

static void type_ip(const char *digits)
{
    oso_text_select(1);
    while (*digits) oso_text_message(WM_CHAR, *digits++);
    assert(oso_read_keys(1));
}

int wmain(int argc, wchar_t **argv)
{
    WCHAR path[1024], before[128], after[128];
    DWORD n = GetFullPathNameW(L"test-join-\x03a9.ini", 1024, path, NULL);
    assert(n && n < 1024 && argc >= 2);
    assert(SetEnvironmentVariableW(L"OSO_SETTINGS", path));
    if (!wcscmp(argv[1], L"active")) active = 1;
    if (!wcscmp(argv[1], L"missing")) assert(SetEnvironmentVariableW(L"OSO_SETTINGS", NULL));
    GetPrivateProfileStringW(L"Client", L"LastJoinIP", L"", before, 128, path);
    if (!wcscmp(argv[1], L"host")) {
        oso_lobby.port = 28772;
        oso_action("OSO:HostGame");
        oso_action("OSO:Slot1");
        assert(calls == 1 && !strcmp(destination, "127.0.0.1"));
        oso_action("OSO:Back");
    }
    oso_action("OSO:JoinGame");
    assert(!strcmp(oso_port, "28772"));
    if (!wcscmp(argv[1], L"manual-loopback")) {
        assert(!strcmp(oso_ip, "192.168.100.200"));
        type_ip("127.0.0.1");
        connecting = 1;
        oso_action("OSO:Join");
        assert(oso_waiting && calls == 1 && !strcmp(destination, "127.0.0.1"));
        oso_action("OSO:Join"); /* Cancel while waiting. */
        assert(!oso_waiting && calls == 1);
        return 0;
    }
    if (!wcscmp(argv[1], L"submit")) {
        assert(!strcmp(oso_ip, "127.0.0.1"));
        type_ip("192,168.100.200");
        assert(!strcmp(oso_ip, "192.168.100.200"));
        assert(oso_edit(2, '9'));
        oso_action("OSO:Join");
        assert(calls == 1 && !strcmp(destination, "192.168.100.200"));
        return 0;
    }
    if (!wcscmp(argv[1], L"host") || !wcscmp(argv[1], L"edit")) {
        assert(!strcmp(oso_ip, "192.168.100.200"));
        if (!wcscmp(argv[1], L"edit")) {
            type_ip("\b");
            assert(!strcmp(oso_ip, "192.168.100.20"));
            oso_action("OSO:IP");
            type_ip("10.0.0.8");
            oso_action("OSO:Back");
            oso_action("OSO:JoinGame");
            assert(!strcmp(oso_ip, "10.0.0.8"));
            assert(oso_edit(2, '0'));
            oso_action("OSO:Join");
            assert(!calls);
            oso_action("OSO:Port");
            assert(oso_edit(2, '1'));
            assert(oso_edit(1, 127));
            type_ip("1.2.3.256");
            oso_action("OSO:Join");
            assert(!calls);
        }
    } else {
        assert(!strcmp(oso_ip, "127.0.0.1"));
        if (wcscmp(argv[1], L"invalid")) {
            type_ip("10.0.0.77");
            oso_action("OSO:Join");
            assert(calls == 1);
        }
    }
    GetPrivateProfileStringW(L"Client", L"LastJoinIP", L"", after, 128, path);
    assert(!wcscmp(before, after));
    return 0;
}

void oso_request_rescue(unsigned t,unsigned long g) { assert(0); }

/* Optional standalone Windows console tool. Run from the kit root. */
#define SDL_MAIN_HANDLED
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <conio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

static const struct {
    const char *field, *label;
    int stick_axis;
} steps[] = {
    {"a",             "South (bottom face button)", 0},
    {"b",             "East (right face button)", 0},
    {"x",             "West (left face button)", 0},
    {"y",             "North (top face button)", 0},
    {"leftshoulder",  "Left shoulder / LB", 0},
    {"rightshoulder", "Right shoulder / RB", 0},
    {"dpup",          "D-pad UP", 0},
    {"dpdown",        "D-pad DOWN", 0},
    {"dpleft",        "D-pad LEFT", 0},
    {"dpright",       "D-pad RIGHT", 0},
    {"leftx",         "Left stick fully RIGHT", 1},
    {"lefty",         "Left stick fully DOWN", 1},
    {"rightx",        "Right stick fully RIGHT", 1},
    {"righty",        "Right stick fully DOWN", 1},
    {"righttrigger",  "Right trigger / RT (fully pressed)", 0},
    {"back",          "Back / Select", 0},
    {"start",         "Start / Menu", 0},
    {"leftstick",     "Left stick click / L3", 0},
    {"rightstick",    "Right stick click / R3", 0}
};

enum { COUNT = SDL_arraysize(steps), CAP = 512, LINE_SIZE = 1024 };
typedef struct {
    int axes, buttons, hats;
    Sint16 rest[CAP];
    Uint8 latched_button[CAP], latched_hat[10];
} Pad;
typedef struct {
    Sint16 axis[CAP];
    Uint8 button[CAP], hat[10]; /* SDL 3.4 parses h<single digit>.<mask>. */
} Sample;

/* Full axes include both signs. A centered axis can alternatively supply
   two independent half-axis inputs (e.g. D-pad left/right or a split RT). */
enum Kind { NONE, BUTTON, HAT, HALF, FULL };
typedef struct {
    enum Kind kind;
    int index, direction;
} Input;

static int overlaps(Input a, Input b)
{
    if (a.index != b.index) return 0;
    if (a.kind >= HALF && b.kind >= HALF && (a.kind == FULL || b.kind == FULL)) return 1;
    return a.kind == b.kind && a.direction == b.direction;
}

static void token(char out[24], Input in)
{
    switch (in.kind) {
    case BUTTON: snprintf(out, 24, "b%d", in.index); break;
    case HAT:    snprintf(out, 24, "h%d.%d", in.index, in.direction); break;
    case HALF:   snprintf(out, 24, "%ca%d", in.direction < 0 ? '-' : '+', in.index); break;
    case FULL:   snprintf(out, 24, "a%d%s", in.index, in.direction < 0 ? "~" : ""); break;
    default:     strcpy_s(out, 24, "(skipped)"); break;
    }
}

typedef struct {
    Input choices[9];
    int count, held;
    const char *problem;
    Uint64 since, released;
} Gesture;

static void offer(Gesture *g, enum Kind kind, int index, int direction)
{
    Input in = {kind, index, direction};
    int i;
    for (i = 0; i < g->count; ++i) {
        Input old = g->choices[i];
        if (old.kind == in.kind && old.index == index && old.direction == direction) return;
    }
    if (g->count < 9) g->choices[g->count++] = in;
    else g->problem = "Too many inputs at once.";
}

/* Accumulate the entire gesture, not just the first event. This catches
   staggered presses and pads that expose a trigger as both button and axis. */
static int observe(Gesture *g, Pad *p, const Sample *s, Uint64 now)
{
    int i, active = 0, quiet = 1;
    for (i = 0; i < p->buttons; ++i) {
        /* Some joysticks report mode switches as permanently held buttons. */
        if (!s->button[i]) p->latched_button[i] = 0;
        else if (!p->latched_button[i]) {
            active = 1;
            offer(g, BUTTON, i, 0);
        }
    }
    for (i = 0; i < p->hats; ++i) {
        int h = s->hat[i];
        if (!h) p->latched_hat[i] = 0;
        if (!h || p->latched_hat[i]) continue;
        active = 1;
        if (h & (h - 1)) g->problem = "Diagonal hat: use one direction.";
        else offer(g, HAT, i, h);
    }
    for (i = 0; i < p->axes; ++i) {
        int delta = s->axis[i] - p->rest[i];
        int center = abs(p->rest[i]) <= 9000;
        if (abs(delta) > 8000) quiet = 0;
        if (abs(delta) < (abs(p->rest[i]) >= 24000 ? 36000 : 18000)) continue;
        active = 1;
        if (!center && abs(p->rest[i]) < 24000)
            g->problem = "Unclear axis rest position. Recalibrate with R.";
        else offer(g, center ? HALF : FULL, i, delta < 0 ? -1 : 1);
    }
    if (active) {
        if (!g->since) g->since = now;
        if (now - g->since >= 100) g->held = 1;
    } else {
        g->since = 0;
    }
    if (active || !quiet) g->released = 0;
    else if (!g->released) g->released = now;
    return g->released && now - g->released >= 160;
}

static int bind_input(Input *map, int step, Input in)
{
    int i;
    if (steps[step].stick_axis) {
        if (in.kind != HALF) {
            puts("Use a centered stick axis, or S to skip.");
            return 0;
        }
        /* RIGHT and DOWN are positive in SDL. Reverse a negative raw axis. */
        in.kind = FULL;
    }
    for (i = 0; i < step; ++i) {
        if (overlaps(in, map[i])) {
            printf("Already used by %s. Try another input or go back.\n", steps[i].label);
            return 0;
        }
    }
    map[step] = in;
    return 1;
}

/* Device names are untrusted console text and SDL comma-delimited fields. */
static void clean_name(char out[96], const char *name)
{
    int n = 0;
    while (name && *name && n < 95) {
        unsigned char c = (unsigned char)*name++;
        if (c < 32 || c > 126 || c == ',' || c == ':' || c == '*' || c == '#') c = '_';
        out[n++] = (char)c;
    }
    out[n] = 0;
    if (!n) strcpy_s(out, 96, "Custom controller");
}

static int mapping(char *line, const char *guid, const char *name, const Input *map)
{
    int i, used = snprintf(line, LINE_SIZE, "%s,%s,", guid, name);
    if (used < 0 || used >= LINE_SIZE || !map[0].kind) return 0;
    for (i = 0; i < COUNT; ++i) {
        char value[24];
        int n;
        if (!map[i].kind) continue;
        token(value, map[i]);
        n = snprintf(line + used, LINE_SIZE - used, "%s:%s,", steps[i].field, value);
        if (n < 0 || n >= LINE_SIZE - used) return 0;
        used += n;
    }
    return strcat_s(line, LINE_SIZE, "platform:Windows,") == 0;
}

/* Only replace this exact GUID's Windows or unqualified entries. */
static int same_pad(const char *s, size_t len, const char *guid)
{
    const char *end = s + len;
    while (s < end && (*s == ' ' || *s == '\t')) ++s;
    if (end - s < 33 || s[32] != ',' || _strnicmp(s, guid, 32)) return 0;
    for (s += 32; end - s >= 10; ++s) {
        if (!_strnicmp(s, ",platform:", 10)) {
            s += 10;
            return end - s >= 7 && !_strnicmp(s, "Windows", 7) &&
                   (s + 7 == end || strchr(",\r\n", s[7]) != NULL);
        }
    }
    return 1;
}

static int write_bytes(HANDLE file, const char *data, size_t n)
{
    DWORD done;
    return WriteFile(file, data, (DWORD)n, &done, NULL) && done == n;
}

static int merge(HANDLE file, const char *data, size_t size, const char *line)
{
    const char *end = data + size, *p = data, *start;
    int newline = 1;
    if (size >= 3 && !memcmp(data, "\xef\xbb\xbf", 3)) {
        if (!write_bytes(file, data, 3)) return 0;
        p += 3;
        newline = 0;
    }
    start = p;
    while (p < end) {
        const char *nl = memchr(p, '\n', end - p);
        const char *next = nl ? nl + 1 : end;
        if (same_pad(p, next - p, line)) {
            if (p > start && !write_bytes(file, start, p - start)) return 0;
            start = next;
        } else {
            newline = nl != NULL;
        }
        p = next;
    }
    return (start == end || write_bytes(file, start, end - start)) &&
           (newline || write_bytes(file, "\r\n", 2)) &&
           write_bytes(file, line, strlen(line)) && write_bytes(file, "\r\n", 2);
}

/* Stage in the same directory. Keep the original read-locked while merging
   and copying; never truncate the destination or overwrite an older backup. */
static int save(const char *line)
{
    const WCHAR path[] = L"controllers.txt", temp[] = L"controllers.txt.map.tmp";
    WCHAR backup[64] = L"controllers.txt.bak";
    HANDLE src, dst;
    char *data = NULL;
    DWORD size = 0, got, flags = MOVEFILE_WRITE_THROUGH;
    int ok = 0, i;
    dst = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (dst == INVALID_HANDLE_VALUE) {
        printf("Cannot create controllers.txt.map.tmp (Windows error %lu).\n", GetLastError());
        return 0;
    }
    src = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (src == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) goto done;
    } else {
        LARGE_INTEGER length;
        if (!GetFileSizeEx(src, &length)) goto done;
        if (length.QuadPart > 32 * 1024 * 1024) {
            puts("Existing controllers.txt exceeds 32 MiB.");
            goto done;
        }
        size = length.LowPart;
        data = malloc(size + 1);
        if (!data || !ReadFile(src, data, size, &got, NULL) || got != size) goto done;
        if (memchr(data, 0, size)) {
            puts("Existing controllers.txt contains NUL bytes. Use plain UTF-8 text.");
            goto done;
        }
        flags |= MOVEFILE_REPLACE_EXISTING;
    }
    if (!merge(dst, data ? data : "", size, line) || !FlushFileBuffers(dst)) goto done;
    CloseHandle(dst);
    dst = INVALID_HANDLE_VALUE;
    if (src != INVALID_HANDLE_VALUE) {
        for (i = 1; !CopyFileW(path, backup, TRUE); ++i) {
            if (GetLastError() != ERROR_FILE_EXISTS || i > 9999) {
                puts("Could not back up controllers.txt.");
                goto done;
            }
            swprintf_s(backup, SDL_arraysize(backup), L"controllers.txt.bak.%d", i);
        }
        printf("Backup: %ls\n", backup);
        CloseHandle(src);
        src = INVALID_HANDLE_VALUE;
    }
    ok = MoveFileExW(temp, path, flags);
done:
    if (src != INVALID_HANDLE_VALUE) CloseHandle(src);
    if (dst != INVALID_HANDLE_VALUE) CloseHandle(dst);
    free(data);
    if (!ok) {
        DeleteFileW(temp);
        puts("Save failed. Check file permissions and whether another program has the file open.");
    }
    return ok;
}

/* Console controls are local to this process; only poll the selected instance. */
static int tick(SDL_Joystick *joy)
{
    SDL_Event event;
    int key;
    SDL_Delay(10);
    while (SDL_PollEvent(&event)) if (event.type == SDL_EVENT_QUIT) return -1;
    if (joy && !SDL_JoystickConnected(joy)) {
        puts("Controller disconnected.");
        return -1;
    }
    if (!_kbhit()) return 0;
    key = _getch();
    if (key == 0 || key == 224) {
        _getch();
        return 0;
    }
    key = SDL_tolower(key);
    return (key == 27 || key == 'q' || key == 3) ? -1 : key;
}

static SDL_JoystickID select_pad(SDL_JoystickID *ids, int count)
{
    int i, number = 0;
    for (i = 0; i < count; ++i) {
        char name[96], guid[33];
        clean_name(name, SDL_GetJoystickNameForID(ids[i]));
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof guid);
        printf("  %d. %s  (ID %u, %s)\n", i + 1, name, ids[i], guid);
    }
    printf("Controller number, then Enter (Q cancels): ");
    for (;;) {
        int key = tick(NULL);
        if (key < 0) return 0;
        if (key == '\r') {
            if (number && number <= count) {
                puts("");
                return ids[number - 1];
            }
            printf("\nEnter 1 through %d: ", count);
            number = 0;
        } else if (key == '\b' && number) {
            number /= 10;
            printf("\b \b");
        } else if (key >= '0' && key <= '9' && (key != '0' || number) && number < 1000000) {
            number = number * 10 + key - '0';
            putchar(key);
        }
    }
}

static void sample(SDL_Joystick *joy, const Pad *p, Sample *s)
{
    int i;
    for (i = 0; i < p->axes; ++i) s->axis[i] = SDL_GetJoystickAxis(joy, i);
    for (i = 0; i < p->buttons; ++i) s->button[i] = SDL_GetJoystickButton(joy, i);
    for (i = 0; i < p->hats; ++i) s->hat[i] = SDL_GetJoystickHat(joy, i);
}

static int calibrate(SDL_Joystick *joy, Pad *p)
{
    Sample s;
    int key, i, held = 0;
    puts("Move both sticks and squeeze the triggers once. Release everything, then press Enter.");
    do {
        key = tick(joy);
        if (key < 0) return 0;
    } while (key != '\r');
    sample(joy, p, &s);
    memcpy(p->rest, s.axis, p->axes * sizeof(Sint16));
    memcpy(p->latched_button, s.button, p->buttons);
    memcpy(p->latched_hat, s.hat, p->hats);
    for (i = 0; i < p->buttons; ++i) if (s.button[i]) ++held;
    for (i = 0; i < p->hats; ++i) if (s.hat[i]) ++held;
    if (held) printf("%d active buttons/hats at rest; ignored until released.\n", held);
    return 1;
}

static int choose_signal(SDL_Joystick *joy, const Gesture *g)
{
    int i;
    if (g->count == 1) return 1;
    puts("Several signals detected (b=button, h=hat, a=axis).");
    puts("Enter to retry, or press a number if your pad reports multiple signals:");
    for (i = 0; i < g->count; ++i) {
        char value[24];
        token(value, g->choices[i]);
        printf("  %d. %s\n", i + 1, value);
    }
    for (;;) {
        int key = tick(joy);
        if (key < 0) return -1;
        if (key == '\r') return 0;
        if (key >= '1' && key <= '0' + g->count) return key - '0';
    }
}

static int wizard(SDL_Joystick *joy)
{
    char guid[33], name[96], line[LINE_SIZE];
    Input map[COUNT] = {0};
    Pad pad = {0};
    int step = 0, key;
    SDL_GUIDToString(SDL_GetJoystickGUID(joy), guid, sizeof guid);
    clean_name(name, SDL_GetJoystickName(joy));
    pad.axes = SDL_GetNumJoystickAxes(joy);
    pad.buttons = SDL_GetNumJoystickButtons(joy);
    pad.hats = SDL_GetNumJoystickHats(joy);
    if (pad.axes < 0 || pad.buttons < 0 || pad.hats < 0 ||
        !strcmp(guid, "00000000000000000000000000000000") ||
        !(pad.axes || pad.buttons || pad.hats)) {
        puts("Unsupported joystick GUID or control count.");
        return 1;
    }
    printf("%s: %d buttons, %d axes, %d hats. GUID: %s\n", name, pad.buttons, pad.axes, pad.hats, guid);
    if (pad.axes > CAP || pad.buttons > CAP || pad.hats > 10) {
        printf("Only the first %d buttons, %d axes and 10 hats are available.\n", CAP, CAP);
        pad.axes = SDL_min(pad.axes, CAP);
        pad.buttons = SDL_min(pad.buttons, CAP);
        pad.hats = SDL_min(pad.hats, 10);
    }
    puts("Hold each input for half a second, then release. Use one direction at a time.\n"
         "S skips after South. Backspace goes back. R recalibrates. Q or Esc cancels.");
    if (!calibrate(joy, &pad)) return 2;
    for (;;) {
        Gesture g = {0};
        int armed = 0;
        if (step == COUNT) {
            int i;
            if (!mapping(line, guid, name, map)) return 1;
            printf("\nReview: %s (%s)\n", name, guid);
            for (i = 0; i < COUNT; ++i) {
                char value[24];
                token(value, map[i]);
                printf("  %-36s %s\n", steps[i].label, value);
            }
            puts("Replace the Windows mapping for ALL pads with this GUID in .\\controllers.txt?\n"
                 "Y saves with backup. Backspace goes back. N, Q or Esc cancels.");
            do {
                key = tick(joy);
                if (key < 0 || key == 'n') return 2;
                if (key == 'y') return save(line) ? 0 : 1;
            } while (key != '\b');
            --step;
        }
        printf("[%d/%d] %s: release controls ... ", step + 1, COUNT, steps[step].label);
        for (;;) {
            Sample s;
            int choice;
            char value[24];
            key = tick(joy);
            if (key < 0) return 2;
            if (key == 'r') {
                puts("");
                if (!calibrate(joy, &pad)) return 2;
                break;
            }
            if (key == '\b' && step) {
                puts("back");
                --step;
                break;
            }
            if (key == 's' && step) {
                puts("skipped");
                map[step++].kind = NONE;
                break;
            }
            sample(joy, &pad, &s);
            if (!observe(&g, &pad, &s, SDL_GetTicks())) continue;
            if (!armed) {
                SDL_zero(g);
                armed = 1;
                printf("ready: ");
                continue;
            }
            if (!g.count && !g.problem) continue;
            if (g.problem || !g.held) {
                puts(g.problem ? g.problem : "Hold a little longer, then release.");
                break;
            }
            choice = choose_signal(joy, &g);
            if (choice < 0) return 2;
            if (choice && bind_input(map, step, g.choices[choice - 1])) {
                token(value, map[step++]);
                puts(value);
            }
            break;
        }
    }
}

int main(void)
{
    SDL_JoystickID *ids, selected;
    SDL_Joystick *joy;
    DWORD mode;
    int count, result = 1;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode)) {
        puts("Run this wizard in an interactive Windows console.");
        return 1;
    }
    SDL_SetMainReady();
    if (!SDL_Init(SDL_INIT_JOYSTICK)) {
        printf("SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    ids = SDL_GetJoysticks(&count);
    if (!ids || !count) {
        puts("No SDL joysticks found. Connect a controller and run again.");
    } else {
        selected = select_pad(ids, count);
        if (!selected) result = 2;
        else if ((joy = SDL_OpenJoystick(selected)) != NULL) {
            result = wizard(joy);
            SDL_CloseJoystick(joy);
        } else {
            printf("Could not open controller: %s\n", SDL_GetError());
        }
    }
    SDL_free(ids);
    SDL_Quit();
    puts(result ? "\nNo mapping saved." : "Saved controllers.txt. Restart the game to use it.");
    return result;
}

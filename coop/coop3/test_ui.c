/* Build with oso_ui.c. Synthetic host snapshots and controller samples. */
#include "oso_ui.h"
#include <assert.h>
#include <limits.h>
#include <string.h>

static OsoUiFrame snapshot(void)
{
    OsoUiFrame f;
    unsigned i;
    memset(&f, 0, sizeof f);
    f.session = 4;
    f.revision = f.tick = f.serial = 1;
    f.connected = f.loaded = 15;
    f.phase = OSO_UI_PLAY;
    for (i = 0; i < 4; ++i) {
        f.player[i].generation = 10 + i;
        f.player[i].hp = 3;
        f.player[i].max_hp = 5;
    }
    strcpy(f.player[0].name, "Sam");
    return f;
}

static void lobby(void)
{
    OsoUi u;
    OsoUiFrame f = snapshot();
    OsoUiRow rows[4];
    f.connected = 7;
    f.loaded = 6;
    f.ready = 2;
    f.phase = OSO_UI_LOBBY;
    assert(!oso_ui_bind(&u, 4, 5, 10));
    assert(oso_ui_bind(&u, 4, 1, 10));
    assert(oso_ui_sync(&u, &f));
    oso_ui_rows(&u, rows);
    assert(!strcmp(rows[0].status, "Loading"));
    assert(!strcmp(rows[1].status, "Ready"));
    assert(!strcmp(rows[2].status, "Not ready"));
    assert(!strcmp(rows[3].status, "Open") && !rows[3].hp);
    assert(!oso_ui_pad(&u, OSO_UI_A, 7));
    f.loaded = 7;
    ++f.serial;
    assert(oso_ui_sync(&u, &f));
    assert(!oso_ui_pad(&u, OSO_UI_A, 7));
    oso_ui_pad(&u, 0, 7);
    assert(oso_ui_pad(&u, OSO_UI_A, 7) == OSO_UI_READY);
    f.ready = 3;
    ++f.serial;
    assert(oso_ui_sync(&u, &f));
    assert(oso_ui_pad(&u, OSO_UI_B, 7) == OSO_UI_UNREADY);
    f.phase = OSO_UI_SCENE;
    ++f.serial;
    assert(oso_ui_sync(&u, &f));
    assert(oso_ui_pad(&u, OSO_UI_A, 7) == OSO_UI_SKIP);
    assert(!oso_ui_can_play(&u));
}

static void pause_and_spectate(void)
{
    OsoUi u;
    OsoUiFrame f = snapshot();
    assert(oso_ui_bind(&u, 4, 1, 10));
    assert(!oso_ui_frozen(&u));
    assert(oso_ui_sync(&u, &f) && oso_ui_can_play(&u));
    assert(oso_ui_pad(&u, OSO_UI_START, 15) == OSO_UI_PAUSE);
    assert(!oso_ui_can_play(&u) && !oso_ui_frozen(&u));
    f.paused = 1;
    ++f.serial;
    assert(oso_ui_sync(&u, &f) && !oso_ui_frozen(&u));
    assert(!oso_ui_pad(&u, OSO_UI_START, 15));
    f.paused = 15;
    ++f.serial;
    assert(oso_ui_sync(&u, &f) && oso_ui_frozen(&u));
    oso_ui_pad(&u, 0, 15);
    assert(oso_ui_pad(&u, OSO_UI_START, 15) == OSO_UI_RESUME);
    assert(!oso_ui_can_play(&u));
    f.paused = 14;
    ++f.serial;
    assert(oso_ui_sync(&u, &f) && oso_ui_can_play(&u));
    assert(!oso_ui_frozen(&u));
    f.paused = 0;
    f.watching = 1;
    f.dead = 4;
    ++f.serial;
    assert(oso_ui_sync(&u, &f) && !oso_ui_can_play(&u));
    oso_ui_pad(&u, 0, 15);
    assert(u.follow == 2);
    oso_ui_pad(&u, OSO_UI_LB, 15);
    assert(u.follow == 4);
    oso_ui_pad(&u, OSO_UI_LB, 15);
    assert(u.follow == 4);
    oso_ui_pad(&u, OSO_UI_RB, 15);
    assert(u.follow == 2);
    oso_ui_pad(&u, 0, 8);
    assert(u.follow == 4);
    ++f.player[3].generation;
    ++f.serial;
    assert(oso_ui_sync(&u, &f) && !u.follow);
    oso_ui_pad(&u, 0, 1);
    assert(!u.follow);
    ++f.player[0].generation;
    f.watching = 0;
    ++f.serial;
    assert(oso_ui_sync(&u, &f) && !oso_ui_can_play(&u));
    assert(!oso_ui_pad(&u, OSO_UI_START, 15));
}

static void labels(void)
{
    OsoUi u;
    OsoUiFrame f = snapshot();
    OsoUiHead head[4];
    OsoUiPlate out[3];
    unsigned i, j;
    assert(oso_ui_bind(&u, 4, 1, 10));
    assert(oso_ui_sync(&u, &f));
    for (i = 0; i < 4; ++i) {
        head[i].generation = 10 + i;
        head[i].x = INT_MIN;
        head[i].y = INT_MAX;
        head[i].projected = 1;
    }
    assert(oso_ui_plates(&u, head, 320, 180, 90, 20, out) == 3);
    for (i = 0; i < 3; ++i) {
        assert(out[i].seat == i + 2);
        assert(out[i].edge == (OSO_UI_LEFT | OSO_UI_DOWN));
        assert(out[i].x >= 0 && out[i].x <= 230 && out[i].y >= 0 && out[i].y <= 160);
        for (j = 0; j < i; ++j)
            assert(out[j].x + 90 <= out[i].x || out[i].x + 90 <= out[j].x ||
                   out[j].y + 20 <= out[i].y || out[i].y + 20 <= out[j].y);
    }
    assert(oso_ui_plates(&u, head, 90, 20, 90, 20, out) == 1);
    assert(!oso_ui_plates(&u, head, 89, 20, 90, 20, out));
    head[1].projected = 0;
    ++head[2].generation;
    head[3].x = 160;
    head[3].y = 120;
    assert(oso_ui_plates(&u, head, 320, 180, 90, 20, out) == 1);
    assert(out[0].seat == 4 && !out[0].edge && out[0].x == 115 && out[0].y == 100);
}

static void messages(void)
{
    OsoUi u;
    OsoUiFrame f = snapshot();
    char line[80];
    unsigned i;
    assert(oso_ui_bind(&u, 4, 1, 10));
    assert(oso_ui_sync(&u, &f));
    assert(!oso_ui_sync(&u, &f) && u.count == 4);
    assert(oso_ui_pop(&u, line) && !strcmp(line, "Sam joined"));
    f.connected = 31;
    ++f.serial;
    assert(!oso_ui_sync(&u, &f));
    f.connected = 15;
    f.revision = 2;
    assert(oso_ui_sync(&u, &f));
    assert(!oso_ui_pop(&u, line));
    assert(!oso_ui_event(&u, 4, 1, 1, "old"));
    for (i = 1; i <= 9; ++i)
        assert(oso_ui_event(&u, 4, 2, i, i == 1 ? "discard" : "Checkpoint"));
    assert(!oso_ui_event(&u, 4, 2, 9, "duplicate"));
    assert(u.count == 8);
    assert(oso_ui_pop(&u, line) && !strcmp(line, "Checkpoint"));
    ++f.serial;
    f.revision = 1;
    assert(!oso_ui_sync(&u, &f) && u.frame.revision == 2);
}

int main(void)
{
    lobby();
    pause_and_spectate();
    labels();
    messages();
    return 0;
}

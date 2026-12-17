#include "oso_ui.h"
#include <stdio.h>
#include <string.h>

static unsigned bit(unsigned seat)
{
    return seat && seat <= 4 ? 1u << (seat - 1) : 0;
}

static unsigned self(const OsoUi *u)
{
    unsigned b = bit(u->local) & u->frame.connected;
    return b && u->lease == u->frame.player[u->local - 1].generation ? b : 0;
}

static unsigned living(const OsoUiFrame *f)
{
    return f->loaded & ~(f->dead | f->watching);
}

static void sanitize(char *s, unsigned limit)
{
    unsigned i;
    for (i = 0; i < limit && s[i]; ++i)
        if ((unsigned char)s[i] < 32 || (unsigned char)s[i] > 126) s[i] = '?';
    s[i] = 0;
}

static void push(OsoUi *u, const char *name, const char *message)
{
    char line[80];
    snprintf(line, sizeof line, "%.24s%.55s", name, message);
    sanitize(line, 79);
    if (u->count == 8) {
        memmove(u->notice, u->notice + 1, 7 * sizeof line);
        --u->count;
    }
    strcpy(u->notice[u->count++], line);
}

int oso_ui_pop(OsoUi *u, char line[80])
{
    if (!u->count || !line) return 0;
    strcpy(line, u->notice[0]);
    memmove(u->notice, u->notice + 1, --u->count * sizeof u->notice[0]);
    return 1;
}

int oso_ui_event(OsoUi *u, uint64_t session, uint64_t revision,
                 uint64_t id, const char *text)
{
    if (!revision || session != u->frame.session || revision != u->frame.revision ||
        !text || !*text || id <= u->event_id) return 0;
    u->event_id = id;
    push(u, "", text);
    return 1;
}

int oso_ui_bind(OsoUi *u, uint64_t session, unsigned seat, uint64_t generation)
{
    if (!u || !session || !bit(seat) || !generation) return 0;
    memset(u, 0, sizeof *u);
    u->frame.session = session;
    u->local = seat;
    u->lease = generation;
    return 1;
}

int oso_ui_sync(OsoUi *u, const OsoUiFrame *f)
{
    unsigned i;
    OsoUiFrame next;
    const OsoUiFrame *old = &u->frame;
    if (!f || !f->session || f->session != old->session ||
        !f->revision || !f->tick || f->revision < old->revision ||
        f->serial <= old->serial ||
        (f->revision == old->revision && f->tick < old->tick) ||
        (unsigned)f->phase > OSO_UI_WIPE || (f->connected & ~15u) ||
        ((f->loaded | f->dead | f->watching | f->paused) & ~f->connected) ||
        (f->ready & ~f->loaded)) return 0;
    next = *f;
    for (i = 0; i < 4; ++i) {
        OsoUiPlayer *p = &next.player[i];
        if (!(f->connected & (1u << i))) {
            memset(p, 0, sizeof *p);
            continue;
        }
        if (!p->generation || p->hp > p->max_hp) return 0;
        sanitize(p->name, 24);
        if (!*p->name) snprintf(p->name, sizeof p->name, "Player %u", i + 1);
    }
    if (old->revision != f->revision) {
        u->count = u->follow = 0;
        u->pause_pending = 0;
    }
    for (i = 0; i < 4; ++i) {
        unsigned b = 1u << i;
        const OsoUiPlayer *before = &old->player[i], *after = &next.player[i];
        if (before->generation != after->generation) {
            if (before->generation) push(u, before->name, " left");
            if (after->generation) push(u, after->name, " joined");
        } else if (after->generation && old->revision == f->revision) {
            if ((old->dead ^ f->dead) & b)
                push(u, after->name, (f->dead & b) ? " died" : " returned");
            if ((old->paused ^ f->paused) & b)
                push(u, after->name, (f->paused & b) ? " paused" : " resumed");
        }
    }
    u->frame = next;
    if (!self(u) || (self(u) & f->paused) || f->phase != OSO_UI_PLAY)
        u->pause_pending = 0;
    if (f->phase != OSO_UI_PLAY || !(self(u) & f->loaded & (f->dead | f->watching)) ||
        !(living(f) & bit(u->follow)) ||
        f->player[u->follow - 1].generation != u->following_generation)
        u->follow = 0;
    return 1;
}

int oso_ui_frozen(const OsoUi *u)
{
    const OsoUiFrame *f = &u->frame;
    return f->connected && f->paused == f->connected;
}

int oso_ui_can_play(const OsoUi *u)
{
    const OsoUiFrame *f = &u->frame;
    return f->phase == OSO_UI_PLAY && !u->pause_pending &&
           (self(u) & living(f) & ~f->paused);
}

void oso_ui_rows(const OsoUi *u, OsoUiRow rows[4])
{
    unsigned i;
    const OsoUiFrame *f = &u->frame;
    for (i = 0; i < 4; ++i) {
        unsigned b = 1u << i;
        OsoUiRow *r = &rows[i];
        r->seat = i + 1;
        r->hp = f->player[i].hp;
        r->max_hp = f->player[i].max_hp;
        strcpy(r->name, f->player[i].name);
        r->paused = !!(f->paused & b);
        if (!(f->connected & b)) r->status = "Open";
        else if (!(f->loaded & b)) r->status = "Loading";
        else if (f->dead & b) r->status = "Dead";
        else if (f->watching & b) r->status = "Spectating";
        else if (f->phase == OSO_UI_LOBBY)
            r->status = (f->ready & b) ? "Ready" : "Not ready";
        else if (f->phase == OSO_UI_WIPE) r->status = "Regrouping";
        else if (f->phase == OSO_UI_SCENE) r->status = "Cutscene";
        else r->status = r->paused ? "Paused" : "Playing";
    }
}

unsigned oso_ui_pad(OsoUi *u, unsigned buttons, unsigned placed)
{
    const OsoUiFrame *f = &u->frame;
    unsigned b = self(u), press = buttons & ~u->held;
    unsigned result = (buttons & OSO_UI_BACK) ? OSO_UI_ROSTER : 0;
    unsigned candidates = living(f) & placed;
    u->held = buttons;
    if (!b) return 0;
    if (f->phase == OSO_UI_SCENE)
        return result | ((press & OSO_UI_A) ? OSO_UI_SKIP : 0);
    if (f->phase == OSO_UI_LOBBY && (b & living(f))) {
        if ((press & OSO_UI_B) && (f->ready & b)) return result | OSO_UI_UNREADY;
        if ((press & OSO_UI_A) && !(f->ready & b)) return result | OSO_UI_READY;
    }
    if (f->phase != OSO_UI_PLAY) return result;
    if ((press & OSO_UI_START) && !u->pause_pending) {
        if (f->paused & b) result |= OSO_UI_RESUME;
        else {
            u->pause_pending = 1;
            result |= OSO_UI_PAUSE;
        }
    }
    if ((b & f->loaded & (f->dead | f->watching)) && candidates) {
        unsigned step, i, move = press & (OSO_UI_LB | OSO_UI_RB);
        if ((f->paused & b) || u->pause_pending) move = 0;
        if (move == (OSO_UI_LB | OSO_UI_RB)) move = 0;
        step = move == OSO_UI_LB ? 3 : 1;
        if (move || !(bit(u->follow) & candidates)) {
            unsigned start = u->follow ? u->follow - 1 : (step == 3 ? 0 : 3);
            for (i = 1; i <= 4; ++i) {
                unsigned seat = 1 + ((start + i * step) % 4);
                if (bit(seat) & candidates) {
                    u->follow = seat;
                    u->following_generation = f->player[seat - 1].generation;
                    break;
                }
            }
        }
    } else u->follow = 0;
    return result;
}

static int clamp_axis(int anchor, int offset, int last)
{
    if (anchor <= offset) return 0;
    return anchor - offset > last ? last : anchor - offset;
}

unsigned oso_ui_plates(const OsoUi *u, const OsoUiHead head[4],
                       int w, int h, int bw, int bh, OsoUiPlate out[3])
{
    const OsoUiFrame *f = &u->frame;
    unsigned friends = living(f) & ~self(u), n = 0, i;
    if (!head || !out || !(self(u) & f->loaded) || f->phase != OSO_UI_PLAY ||
        bw <= 0 || bh <= 0 || w < bw || h < bh) return 0;
    for (i = 0; i < 4; ++i) {
        const OsoUiHead *a = &head[i];
        unsigned j, k, m, edge = 0;
        int xs[7], ys[7], nx = 1, ny = 1, x, y;
        int64_t best = -1;
        if (!(friends & (1u << i)) || !a->projected ||
            a->generation != f->player[i].generation) continue;
        if (a->x < 0) edge |= OSO_UI_LEFT;
        if (a->x >= w) edge |= OSO_UI_RIGHT;
        if (a->y < 0) edge |= OSO_UI_UP;
        if (a->y >= h) edge |= OSO_UI_DOWN;
        xs[0] = clamp_axis(a->x, bw / 2, w - bw);
        ys[0] = clamp_axis(a->y, bh, h - bh);
        /* Closest free rectangle can touch any previous box on either axis. */
        for (j = 0; j < n; ++j) {
            if (out[j].x >= bw) xs[nx++] = out[j].x - bw;
            if (out[j].x + bw <= w - bw) xs[nx++] = out[j].x + bw;
            if (out[j].y >= bh) ys[ny++] = out[j].y - bh;
            if (out[j].y + bh <= h - bh) ys[ny++] = out[j].y + bh;
        }
        for (j = 0; j < (unsigned)nx; ++j) for (k = 0; k < (unsigned)ny; ++k) {
            int64_t dx, dy, distance;
            x = xs[j];
            y = ys[k];
            for (m = 0; m < n; ++m)
                if (x < out[m].x + bw && x + bw > out[m].x &&
                    y < out[m].y + bh && y + bh > out[m].y) break;
            if (m < n) continue;
            dx = x - xs[0];
            dy = y - ys[0];
            distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if (best < 0 || distance < best) {
                best = distance;
                out[n].seat = i + 1;
                out[n].edge = edge;
                out[n].x = x;
                out[n].y = y;
            }
        }
        if (best >= 0) ++n; /* Omit the label if the viewport is full. */
    }
    return n;
}

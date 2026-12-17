/* cc -std=c99 -Wall -Wextra -pedantic abilities/test_movement.c -o test_movement
   No arguments runs synthetic tests. See MOVEMENT.md for live trace checks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../actors/oso_controls.h"

enum { GROUND=1, SWIM=2, HANG=4, PLATFORM=8, PARENT=16 };
enum { HOVER, GRAPPLE, WATER, RIDE };
typedef struct {
    unsigned long tick;
    unsigned seat;
    unsigned long long generation;
    char map[96];
    unsigned wanted, bound, active, duplicates, flags, anim;
    double x, y, z;
} Sample;

typedef struct {
    Sample last, begin;
    unsigned count, run, observed, duplicates, clip;
    unsigned long first_up;
    int pressed, released;
} Trial;

static int decode(const char *line, Sample *s)
{
    char extra;
    if (sscanf(line, "MOVE1 %lu %u %llu %95s %u %u %u %u %u %u %lf %lf %lf %c",
        &s->tick, &s->seat, &s->generation, s->map, &s->wanted, &s->bound,
        &s->active, &s->duplicates, &s->flags, &s->anim, &s->x, &s->y,
        &s->z, &extra) != 13) return 0;
    return s->seat >= 2 && s->seat <= 4 && s->generation && s->tick &&
        (s->wanted | s->bound | s->active | s->duplicates) <= OSO_BUTTONS &&
        !(s->duplicates & ~s->bound) && !(s->active & ~s->bound) &&
        s->flags <= 31 && fabs(s->x) <= 100000 && fabs(s->y) <= 100000 &&
        fabs(s->z) <= 100000;
}

static double distance2(const Sample *a, const Sample *b)
{
    double x = a->x-b->x, y = a->y-b->y, z = a->z-b->z;
    return x*x + y*y + z*z;
}

/* Evidence only. A platform can also be a moving floor, and hanging can
   involve a ledge. Never name an action from its physical key alone. */
static const char *observe(Trial *t, const Sample *s, int mode, unsigned key)
{
    const Sample *p = &t->last;
    int signal;
    if (t->count && (s->tick != p->tick+1 || s->seat != p->seat ||
        s->generation != p->generation || strcmp(s->map, p->map)))
        return "gap, duplicate, seat replacement or map change";
    if (t->count && distance2(s, p) > 64.0) return "position discontinuity";
    if (s->wanted & ~s->bound) return "requested key missing from active IPT bindings";
    if (s->wanted != s->active) return "host and injected IPT masks differ";
    t->duplicates |= s->duplicates & s->wanted;
    if (!t->count && (s->wanted & key)) return "start the trial with the selected key up";
    if (t->count && (s->wanted & key) && !(p->wanted & key)) {
        if (t->pressed) return "multiple attempts in one trial";
        t->pressed = 1;
    }
    if (t->pressed && !t->released && !(s->wanted & key)) {
        t->released = 1;
        t->first_up = s->tick;
    }
    if (mode == WATER) signal = !!(s->flags & SWIM);
    else if (mode == GRAPPLE) signal = !!(s->flags & HANG);
    else if (mode == RIDE) signal = !!(s->flags & (PLATFORM | PARENT));
    else signal = !(s->flags & (GROUND | SWIM | HANG | PLATFORM | PARENT));
    /* Inputs affect subsequent samples. Require a moving run of at least
       four samples with the same clip and a live native animation frame. */
    /* A MOVE1 sample precedes its input. Count evidence only after the
       initial press. Allow 30 steps after release for delayed attachment,
       but never credit unrelated motion later in a long trace. */
    if (!t->count || !t->pressed || (!(p->wanted & key) && !t->released) ||
        (t->released && s->tick-t->first_up>30) || !signal ||
        !(s->anim & 65535u)) t->run = 0;
    else {
        if (!t->run || (s->anim >> 16) != (p->anim >> 16) ||
            (mode == HOVER && s->z > p->z)) {
            t->begin = *s;
            t->run = 0;
        }
        ++t->run;
        if (t->run >= 4 && s->anim != t->begin.anim &&
            distance2(s, &t->begin) >= 0.0001 &&
            (mode != HOVER || s->z < t->begin.z)) {
            t->observed = t->run;
            t->clip = s->anim >> 16;
        }
    }
    t->last = *s;
    ++t->count;
    return NULL;
}

static int self_test(void)
{
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "failure at %d\n", __LINE__); return 1; } } while (0)
    Sample s;
    Trial t = {0};
    unsigned flags[] = {0, HANG, SWIM, PLATFORM};
    CHECK(!decode("MOVE1 1 2 7 map 0 32 0 0 0 4 nan 0 0", &s));
    CHECK(!decode("MOVE1 1 2 7 map 0 32 0 0 0 4 0 0 0 tail", &s));
    CHECK(decode("MOVE1 1 2 7 map 0 32 0 0 0 4 0 0 0", &s));
    for (int mode=HOVER; mode<=RIDE; ++mode) {
        t = (Trial){0};
        for (unsigned i=1; i<=7; ++i) {
            s.tick = i;
            s.anim = 65536u + i;
            s.z = 8.0-i;
            s.flags = flags[mode];
            s.wanted = s.active = (i >= 2 && i <= 5) ? 32u : 0u;
            CHECK(!observe(&t, &s, mode, 32));
        }
        CHECK(t.observed >= 4 && t.clip == 1 && t.released);
    }
    CHECK(observe(&t, &s, WATER, 32)); /* duplicate */
    ++s.tick; ++s.generation;
    CHECK(observe(&t, &s, WATER, 32));
    --s.generation; s.wanted = 64;
    CHECK(observe(&t, &s, WATER, 32)); /* unbound */
    s.wanted = 32;
    CHECK(observe(&t, &s, WATER, 32)); /* lost input */
    s.wanted = 0;
    s.z += 50;
    CHECK(observe(&t, &s, WATER, 32));
    t = (Trial){0};
    for (unsigned i = 1; i <= 8; ++i) {
        s.tick = i; s.wanted = s.active = i == 2 ? 32u : 0u;
        s.flags = GROUND; s.z = i; s.anim = i;
        CHECK(!observe(&t, &s, WATER, 32));
    }
    CHECK(!t.observed && t.released);
    for (unsigned i=9; i<=48; ++i) {
        s.tick=i; s.z=i; s.anim=i; s.flags=i>36 ? SWIM : GROUND;
        CHECK(!observe(&t,&s,WATER,32));
    }
    CHECK(!t.observed);
    s.tick=49;
    s.wanted=s.active=32;
    CHECK(observe(&t,&s,WATER,32)); /* second attempt */
    t=(Trial){0};
    CHECK(observe(&t,&s,WATER,32)); /* initially held */
    puts("Synthetic movement checks passed");
    return 0;
}

static unsigned long number(const char *s)
{
    char *end;
    unsigned long n = strtoul(s, &end, 10);
    return !*s || *end || *s == '-' ? 0 : n;
}

int main(int argc, char **argv)
{
    const char *names[] = {"hover", "grapple", "swim", "ride"};
    unsigned long seat, first, last, key;
    char line[512];
    int mode;
    FILE *f;
    Trial t = {0};
    if (argc == 1) return self_test();
    if (argc != 7) {
        fputs("usage: test_movement LOG SEAT FIRST LAST MODE KEY_BIT\n", stderr);
        return 2;
    }
    seat = number(argv[2]); first = number(argv[3]); last = number(argv[4]);
    key = number(argv[6]);
    for (mode=0; mode<4 && strcmp(argv[5], names[mode]); ++mode) {}
    if (seat < 2 || seat > 4 || !first || last <= first || last-first > 3600 ||
        mode == 4 || !key || key > OSO_BUTTONS || (key & (key-1))) return 2;
    f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    while (fgets(line, sizeof line, f)) {
        Sample s;
        const char *error;
        if (!decode(line, &s)) { fclose(f); fputs("Invalid MOVE1 row\n", stderr); return 2; }
        if (s.seat != seat || s.tick < first || s.tick > last) continue;
        error = observe(&t, &s, mode, (unsigned)key);
        if (error) {
            fprintf(stderr, "step %lu: %s\n", s.tick, error);
            fclose(f);
            return 1;
        }
    }
    if (ferror(f)) { fclose(f); return 2; }
    fclose(f);
    if (t.count != last-first+1 || !t.pressed || !t.released || !t.observed) {
        fprintf(stderr, "Inconclusive: samples=%u press=%d release=%d signal=%u\n",
                t.count, t.pressed, t.released, t.observed);
        return 1;
    }
    printf("Candidate %s on %s, seat %lu, clip %u, %u samples. Verify visually.\n",
           names[mode], t.last.map, seat, t.clip, t.observed);
    if (t.duplicates) {
        fprintf(stderr, "Multiple active entries share bits %u. Inspect bindings.\n", t.duplicates);
        return 1;
    }
    return 0;
}

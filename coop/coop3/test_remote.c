#include "oso_remote.h"
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "line %d failed: %s\n", __LINE__, #x); return 1; \
} } while (0)

static int close_to(double a, double b) { return fabs(a - b) < 1e-5; }

int main(void)
{
    OsoRemote r = {0};
    OsoRemoteFrame f = {0}, bad;
    OsoRemoteView v = {0};
    OsoRemotePose out;
    int actor[4] = {0};
    CHECK(!oso_remote_open(&r, 1, 2, 0, 10, 4));
    CHECK(oso_remote_open(&r, 1, 2, 1, 10, 4));
    f.session = v.session = 1;
    f.revision = v.revision = 2;
    f.tick = v.tick = 10;
    f.occupied = f.visible = 15;
    v.hero = &actor[0];
    for (unsigned i = 0; i < 4; ++i) {
        f.id[i] = (OsoRemoteId){10 + i, 100 + i, 1};
        v.slot[i] = (OsoRemoteBinding){&actor[i], f.id[i], i != 0};
        f.pose[i].xyzw[3] = 1;
        f.pose[i].animation_seq = f.pose[i].action_seq = f.pose[i].motion_seq = 1;
    }
    OsoRemotePose *p = &f.pose[1];
    /* +170 to -170 degrees goes through 180 degrees. */
    p->xyzw[2] = 0.9961947f;
    p->xyzw[3] = 0.0871557f;
    p->seconds = 0.95;
    CHECK(oso_remote_push(&r, &f));
    CHECK(!oso_remote_push(&r, &f));
    CHECK(!oso_remote_sample(&r, &v, 1, 0, &out));
    CHECK(!oso_remote_sample(&r, &v, 5, 0, &out));
    for (unsigned i = 2; i <= 4; ++i)
        CHECK(oso_remote_sample(&r, &v, i, 0, &out) == &actor[i-1]);

    f.tick = v.tick = 12;
    p->xyz[0] = 8; p->xyzw[2] *= -1; p->seconds = 1.05;
    p->action = 7; ++p->action_seq;
    CHECK(oso_remote_push(&r, &f));
    CHECK(oso_remote_sample(&r, &v, 2, .5, &out));
    CHECK(close_to(out.xyz[0], 4) && close_to(out.seconds, 1));
    CHECK(close_to(fabs(out.xyzw[2]), 1) && close_to(out.xyzw[3], 0));
    CHECK(!out.action && out.action_seq == 1);
    CHECK(oso_remote_sample(&r, &v, 2, 2, &out) && out.action == 7 &&
          out.action_seq == 2 && out.xyz[0] == 8);
    CHECK(!oso_remote_sample(&r, &v, 2, NAN, &out));

    f.tick = v.tick = 13;
    p->clip = 9; p->state = 3; p->seconds = 0;
    CHECK(!oso_remote_push(&r, &f));
    ++p->animation_seq;
    CHECK(oso_remote_push(&r, &f));
    CHECK(oso_remote_sample(&r, &v, 2, .5, &out) && !out.clip &&
          close_to(out.seconds, 1.05));
    CHECK(oso_remote_sample(&r, &v, 2, 1, &out) && out.clip == 9 &&
          out.state == 3 && out.seconds == 0);

    f.tick = v.tick = 15;
    ++p->motion_seq; p->xyz[0] = 900;
    CHECK(oso_remote_push(&r, &f));
    CHECK(oso_remote_sample(&r, &v, 2, 0, &out) && out.xyz[0] == 900);
    v.cinematic = 1;
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    v.cinematic = 0;
    v.slot[1].actor = v.hero;
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    v.slot[1].actor = &actor[2];
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    v.slot[1].actor = &actor[1];
    v.slot[1].extra = 0;
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    v.slot[1].extra = 1;

    f.tick = 16;
    bad = f; ++bad.session; CHECK(!oso_remote_push(&r, &bad));
    bad = f; ++bad.revision; CHECK(!oso_remote_push(&r, &bad));
    bad = f; ++bad.id[0].lease; CHECK(!oso_remote_push(&r, &bad));
    bad = f; bad.id[2] = bad.id[3]; CHECK(!oso_remote_push(&r, &bad));
    bad = f; bad.pose[3].xyzw[3] = 0; CHECK(!oso_remote_push(&r, &bad));
    bad = f; bad.pose[3].xyz[0] = NAN; CHECK(!oso_remote_push(&r, &bad));
    bad = f; --bad.pose[1].action_seq; CHECK(!oso_remote_push(&r, &bad));
    CHECK(r.now.tick == 15);
    f.cinematic = 1; v.tick = f.tick;
    CHECK(oso_remote_push(&r, &f));
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    f.cinematic = 0; f.visible &= ~2u; f.tick = v.tick = 17;
    CHECK(oso_remote_push(&r, &f));
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    f.visible = 15; f.tick = v.tick = 18;
    bad = f; --bad.pose[1].motion_seq; CHECK(!oso_remote_push(&r, &bad));
    p->xyz[0] = 14;
    CHECK(oso_remote_push(&r, &f));
    CHECK(oso_remote_sample(&r, &v, 2, 0, &out) && out.xyz[0] == 14);

    f.tick = v.tick = 30; p->xyz[0] = 25;
    CHECK(oso_remote_push(&r, &f));
    CHECK(oso_remote_sample(&r, &v, 2, .5, &out) && out.xyz[0] == 25);
    f.tick = v.tick = 31; ++f.id[1].spawn;
    CHECK(oso_remote_push(&r, &f));
    CHECK(!oso_remote_sample(&r, &v, 2, 1, &out));
    f.tick = v.tick = 32;
    bad = f; --bad.id[1].spawn; CHECK(!oso_remote_push(&r, &bad));
    bad = f; bad.occupied = bad.visible = 13; bad.id[1] = (OsoRemoteId){0};
    CHECK(oso_remote_push(&r, &bad));
    f.tick = v.tick = 33;
    CHECK(!oso_remote_push(&r, &f));
    f.id[1].lease = 20; f.id[1].spawn = 1;
    CHECK(oso_remote_push(&r, &f));
    CHECK(!oso_remote_sample(&r, &v, 2, 0, &out));
    v.slot[1].id = f.id[1];
    CHECK(oso_remote_sample(&r, &v, 2, 0, &out) == &actor[1]);
    for (unsigned a = 0; a <= 4; ++a)
        for (unsigned b = 0; b <= 4; ++b)
            CHECK(oso_remote_allow_contact(a, b) == (!a || !b));
    puts("remote pose checks passed");
    return 0;
}

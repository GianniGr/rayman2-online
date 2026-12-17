#include "oso_abilities.h"
#include <assert.h>
#ifndef _MSC_VER
#include <strings.h>
#define _stricmp strcasecmp
#endif
#include "oso_grapple_progress.h"

static int registered;
static unsigned word;
int oso_world_cell_value(unsigned index,unsigned *value)
{
    assert(index==34 && value);
    if (!registered) return 0;
    *value=word;
    return 1;
}

static void rescue(unsigned first,unsigned second,unsigned third)
{
    /* Actor order observed in rescue-85gh_pr1. No completion or award
       is implicit in this sequence. The last two events are simulated. */
    oso_grapple_progress_edge("Bast_22",45,29,35,0,1,6);
    oso_grapple_progress_edge("Bast_22",48,32,38,0,1,2);
    oso_grapple_progress_edge("Bast_22",first,14,18,0,2,3);
    oso_grapple_progress_edge("Bast_22",second,14,18,0,2,3);
    oso_grapple_progress_edge("Bast_22",third,14,18,0,2,3);
    oso_grapple_progress_edge("Bast_22",48,32,38,0,2,3);
    oso_grapple_progress_edge("Bast_22",45,29,35,0,6,4);
}

static void progression(void)
{
    unsigned scenario;
    for (scenario=0;scenario<10;scenario++) {
        oso_grapple_progress_reset();
        registered=scenario!=1;
        word=scenario==2 ? 64 : 0;
        rescue(23,22,scenario==3 ? 22 : scenario==4 ? 20 : 19);
        assert(!oso_grapple_checkpoint_due());
        registered=1;
        if (scenario==5) oso_grapple_progress_reset();
        oso_grapple_progress_edge(scenario==6 ? "Bast_20" : "bast_22",
            45,29,scenario==7 ? 34 : 35,scenario==8,scenario==9 ? 5 : 4,2);
        assert(!oso_grapple_checkpoint_due());
        word=0x80000040u;
        assert(oso_grapple_checkpoint_due()==(scenario==0));
    }
    oso_grapple_progress_reset();
    word=8;
    rescue(19,22,23);
    oso_grapple_progress_edge("Bast_22",45,29,35,0,4,2);
    oso_grapple_checkpoint_saved(); /* No registered award yet. */
    assert(!oso_grapple_checkpoint_due());
    word|=64;
    assert(oso_grapple_checkpoint_due());
    /* Scene cleanup or a delayed stable footing must not lose the save. */
    oso_grapple_progress_edge("Bast_22",45,29,35,0,2,1);
    registered=0;
    assert(oso_grapple_world()==-1 && !oso_grapple_checkpoint_due());
    registered=1;
    assert(oso_grapple_checkpoint_due());
    oso_grapple_checkpoint_saved();
    assert(!oso_grapple_checkpoint_due() && word==72);
    oso_grapple_progress_reset();
    assert(oso_grapple_world()==1 && !oso_grapple_checkpoint_due());
    word=8;
    assert(!oso_grapple_world() && !oso_grapple_checkpoint_due());
}

int main(void)
{
    OaHost h = {0};
    OaSender q = {0};
    OaRule r[4] = {
        {OA_ALL, 9, 1}, {OA_ALL, 9, 1},
        {OA_MOVE, 0, 0}, {OA_ALL, 11, 1}
    };
    OaSample b = {1, OA_RIDE | OA_STRAFE, -62, 16};
    OaSample c = {1, OA_GRAPPLE | OA_SWIM, 0, -180};
    OaSample d = {1, OA_RIDE, 0, 0};
    const OaSample *in[4] = {0, &b, &c, &d};
    OaFrame *one = &h.seat[0].out, *two = &h.seat[1].out;
    OaFrame *three = &h.seat[2].out, *four = &h.seat[3].out;
    unsigned i;
    progression();
    assert(oa_push(&q, OA_RIDE | OA_FIRE, 400, 0));
    assert(oa_push(&q, 0, 0, 0)); /* tap between network polls */
    in[0] = &q.q[q.first];
    oa_tick(&h, 15, 15, r, in);
    assert(one->x == 127 && two->x == -62 && three->y == -127);
    assert(one->vehicle == 9 && !two->vehicle && four->vehicle == 11);
    assert(!three->held && (two->pressed & OA_STRAFE));
    assert(one->charge_ticks == 1);
    r[2].allowed = OA_ALL;
    oa_tick(&h, 15, 15, r, in); /* duplicate */
    assert(!one->pressed && !three->pressed && one->charge_ticks == 2);
    oa_ack(&q, h.seat[0].raw.serial);
    assert(q.count == 1);
    in[0] = &q.q[q.first];
    b.serial = 3; /* gap */
    b.buttons = 0;
    oa_tick(&h, 15, 15, r, in);
    assert(one->fired_ticks == 2 && (one->released & OA_FIRE));
    assert(two->held & OA_STRAFE);
    oa_ack(&q, h.seat[0].raw.serial);
    assert(!q.count);
    in[0] = 0;
    b.serial = 2;
    oa_tick(&h, 15, 15, r, in);
    assert(!one->fired_ticks && !two->held);
    b.serial = 3;
    b.buttons = OA_RIDE | OA_FIRE;
    oa_tick(&h, 6, 6, r, in); /* seat 1 dies, seat 4 disconnects */
    assert(!one->vehicle && !four->vehicle && two->vehicle == 9);
    assert(!h.seat[0].raw.serial && !h.seat[3].raw.serial);
    b.serial = 4;
    b.buttons = OA_FIRE;
    r[1].allowed &= ~(unsigned)OA_FIRE;
    oa_tick(&h, 6, 6, r, in);
    assert(two->cancelled == OA_FIRE && !two->fired_ticks);
    b.serial = 5;
    b.buttons = OA_RIDE;
    oa_tick(&h, 6, 6, r, in);
    assert(!two->vehicle); /* dismount even with same candidate */
    oa_tick(&h, 6, 4, r, in);
    assert(!two->held && !two->x && !two->y);
    for (i = 0; i < OA_QUEUE; ++i) assert(oa_push(&q, i, 0, 0));
    assert(!oa_push(&q, 0, 0, 0));
    return 0;
}

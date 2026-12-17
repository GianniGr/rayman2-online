/* Reuse the staged host/AI model and its regression cases, including
 * the real presence, life, row, placement, wipe and OHP1 implementations. */
#define main p81_tests
#define OSO_TEST_SURVIVORS 1
#include "test_death_health.c"
#undef main

static void sync_party(unsigned changed)
{
    oso_survivor_sync(changed);
    oso_death_sync();
}

static void request(void)
{
    strcpy(g_stEngineStructure.szNextLevelName,"Learn_31$2$1");
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    oso_survivor_request(roots);
    oso_survivor_clock(912);
}

static int capture(OsoHealthTransfer *out)
{
    return oso_survivor_capture(out,"Learn_31",912);
}

/* A departure is read-only, including on a bad last seat. */
static OsoHealthTransfer check(int success)
{
    OsoHealthTransfer out,prior,roundtrip;
    OsoLife life=oso_life;
    OsoHealthVisit visit=oso_health_visit;
    OsoHealthPlan plan=oso_health_plan;
    OsoReturn slots[4];
    OsoDeathProof proofs[4];
    Std actors_before[4];
    Reg regs[3];
    uint8_t bytes[OSO_HEALTH_BYTES];
    memcpy(regs,SAI_g_stInternalStructure.p_stFirstEntry,sizeof regs);
    memcpy(proofs,oso_deaths,sizeof proofs);
    memcpy(slots,oso_returns,sizeof slots);
    memcpy(actors_before,st,sizeof st);
    memset(&out,0xa5,sizeof out);
    memcpy(&prior,&out,sizeof out);
    assert(!oso_health_capture(&out)); /* full checkpoint path */
    assert(!memcmp(&out,&prior,sizeof out));
    assert(capture(&out)==success);
    assert(!memcmp(&life,&oso_life,sizeof life) && !memcmp(proofs,oso_deaths,sizeof proofs) &&
           !memcmp(slots,oso_returns,sizeof slots) && !memcmp(actors_before,st,sizeof st) &&
           !memcmp(regs,SAI_g_stInternalStructure.p_stFirstEntry,sizeof regs) &&
           !memcmp(&plan,&oso_health_plan,sizeof plan) && !memcmp(&visit,&oso_health_visit,sizeof visit));
    if (!success) {
        assert(!memcmp(&out,&prior,sizeof out));
        return (OsoHealthTransfer){0};
    }
    assert(oso_health_encode(bytes,sizeof bytes,&out));
    assert(oso_health_decode(&roundtrip,bytes,sizeof bytes));
    assert(roundtrip.continuation==roundtrip.presence && roundtrip.epoch==UINT64_MAX);
    return roundtrip;
}

static void party(unsigned mask,unsigned dead)
{
    unsigned i;
    start(mask);
    oso_survivor_reset();
    for (i=0;i<4;i++) if (dead & (1u<<i)) {
        mark(i,i&1 ? 45 : 15,1);
        st[i].ucHitPoints=(uint8_t)(i&1 ? 0 : 7+i);
        st[i].ucSaveHitPoints=(uint8_t)(16+i);
    }
    step();
    sync_party(0);
}

static void exits(void)
{
    OsoHealthTransfer data;
    OsoHealthRow rows[4];
    unsigned i,zero=9;
    for (i=0;i<4;i++) {
        party(15,15u^(1u<<i));
        assert(!oso_death_wipe(rows,&zero) && zero==9);
        check(0); /* playing */
        request();
        /* Literal SetHitPointsInit on #1 can copy the forced zero.
         * The survivor gets only its own late H/C/L/B. */
        st[0].ucSaveHitPoints=st[0].ucHitPoints;
        st[i].ucHitPointsMax=40;
        st[i].ucHitPoints=34;
        st[i].ucSaveHitPoints=23;
        data=check(1);
        assert(data.presence==15 && data.row[i].health.h==34 && data.row[i].health.c==40 &&
               data.row[i].health.b==23 && data.row[i].owner==owners[i]);
        if (i) assert(!st[0].ucHitPoints && data.fixed.h==7 && !data.fixed.b);
        if (i!=1) assert(data.row[1].health.h==17 && data.row[1].health.b==17);
        if (i!=2) assert(data.row[2].health.h==9 && data.row[2].health.b==18);
        if (i!=3) assert(data.row[3].health.h==19 && data.row[3].health.b==19);
        assert(!oso_death_wipe(rows,&zero));
    }
    party(10,2); /* vacant P1, sole P4 */
    request();
    st[0].ucHitPoints=23;
    st[0].ucSaveHitPoints=6;
    st[3].ucSaveHitPoints=st[3].ucHitPoints=4;
    data=check(1);
    assert(data.presence==10 && !data.row[0].owner && data.fixed.h==23 && data.fixed.b==6 &&
           data.row[1].health.h==17 && data.row[3].health.h==4 && data.row[3].health.b==4);
    st[0].ucHitPoints=0;
    check(0); /* no proof for an empty, zero template */
    party(9,1);
    request();
    st[0].ucHitPointsMax=40;
    st[0].ucHitPoints=32;
    st[0].ucSaveHitPoints=20;
    data=check(1);
    assert(data.fixed.h==32 && data.fixed.c==40 && data.fixed.b==20 && data.row[3].health.h==12);
    start(3);
    oso_survivor_reset();
    mark(0,22,0);
    st[0].ucHitPoints=0;
    st[0].ucSaveHitPoints=25;
    step();
    sync_party(0);
    st[0].ucSaveHitPoints=0; /* literal copy before ChangeMap */
    request();
    data=check(1);
    assert(data.fixed.h==25 && data.fixed.b==0 && !st[0].ucHitPoints);
}

static void spectators(void)
{
    unsigned i;
    for (i=0;i<2;i++) {
        unsigned b=1u<<i;
        OsoHealthTransfer out;
        start(8);
        oso_survivor_reset();
        assert(oso_life_begin(&oso_life,OSO_BOSS_FIGHT,9));
        active|=b;
        owners[i]=55;
        fresh=i ? b : 0;
        sync_party(oso_life_presence(&oso_life,oso_returns,owners,active));
        assert(oso_life.dead==b && oso_exit_party.seat[i].spectator);
        if (!i) st[0].ucHitPoints=5; /* script ran after roster sync */
        step();
        assert(!st[i].ucHitPoints && !oso_deaths[i].captured);
        fresh=0;
        assert(oso_life_finish(&oso_life,OSO_BOSS_FIGHT,9));
        sync_party(0);
        request();
        st[3].ucHitPoints=29;
        out=check(1);
        assert(out.presence==8 && out.fixed.h==(i ? 9 : 5) && !out.row[i].owner &&
               out.row[3].health.h==29 && !st[i].ucHitPoints);
        lease[i]^=UINT64_C(1)<<56;
        check(0);
    }
    start(3);
    oso_survivor_reset();
    oso_life.dead=2;
    st[1].ucHitPoints=0;
    sync_party(0);
    request();
    check(0); /* neither new spectator nor P81 proof */
    party(3,2);
    active=1;
    sync_party(oso_life_presence(&oso_life,oso_returns,owners,active));
    assert(oso_returns[1].dead);
    request();
    assert(check(1).presence==1); /* held casualty cannot supply a row */
    g_stEngineStructure.eEngineMode=E_EM_ModePlaying;
    assert(oso_life_begin(&oso_life,OSO_BOSS_FIGHT,10));
    active=3;
    sync_party(oso_life_presence(&oso_life,oso_returns,owners,active));
    request();
    check(0); /* a returning casualty is not a new spectator */
    start(8);
    oso_survivor_reset();
    assert(oso_life_begin(&oso_life,OSO_BOSS_FIGHT,11));
    active=9;
    owners[0]=58;
    sync_party(oso_life_presence(&oso_life,oso_returns,owners,active));
    st[0].ucHitPoints=0;
    step();
    sync_party(0);
    request();
    check(0); /* no positive fixed sample before spectator zero */
}

static void rejects(void)
{
    unsigned n,zero=0;
    OsoHealthRow rows[4];
    OsoHealthTransfer out;
    party(10,10);
    assert(oso_death_wipe(rows,&zero) && zero==10);
    request();
    check(0); /* all dead: no survivor transfer, even on a native request */
    assert(oso_death_wipe(rows,&zero) && zero==10);
    lease[1]^=UINT64_C(1)<<43;
    assert(!oso_death_wipe(rows,&zero));
    party(15,7);
    g_stEngineStructure.eEngineMode=E_EM_ModeChangeLevel;
    oso_survivor_clock(912);
    check(0); /* no native request */
    for (n=0;n<30;n++) {
        party(15,7);
        request();
        assert(!oso_survivor_capture(&out,"Learn_31",913));
        assert(!oso_survivor_capture(&out,"Learn_30",912));
        switch (n) {
        case 0: client=1; break;
        case 1: epoch="4294967295"; break;
        case 2: ++oso_sim; break;
        case 3: oso_new_deaths=8; break;
        case 4: oso_life.pending=OSO_RESPAWN_NEXT_TO_SURVIVOR; break;
        case 5: oso_life.recovery.id=1; break;
        case 6: ++owners[0]; oso_returns[0].owner=owners[0]; break;
        case 7: lease[3]^=UINT64_C(1)<<51; break;
        case 8: lease[1]^=UINT64_C(1)<<51; break;
        case 9: lease[3]=0; break;
        case 10: fresh=8; break;
        case 11: generator[2]=actors+1; break;
        case 12: generator[0]=NULL; break;
        case 13: ++st[1].ucSaveHitPoints; break;
        case 14: st[2].ucHitPoints=3; break;
        case 15: actors[3].terminal=1; break;
        case 16: st[3].ucHitPoints=0; break;
        case 17: SAI_g_stInternalStructure.p_stFirstEntry->p_vDataPointer=&st[0].ucHitPoints; break;
        case 18: SAI_g_stInternalStructure.p_stFirstEntry->eFlags=0; break;
        case 19: st[0].ucSaveHitPoints=31; break;
        case 20: oso_death_reset(); break;
        case 21: gp_stDynamicWorld=roots+1; break;
        case 22: oso_survivor_clock(913); break;
        case 23: strcpy(g_stEngineStructure.szNextLevelName,"Learn_31$2$2"); break;
        case 24: oso_life.token=1; oso_life.participants=7; break;
        case 25: g_stEngineStructure.g_hNextMainActor=actors+1; break;
        case 26: rides=1; break;
        case 27: g_stEngineStructure.szLevelName="Bonux"; break;
        case 28: active=11; break;
        case 29: g_stEngineStructure.szLevelName="Learn_40"; break;
        }
        check(0);
    }
}

int main(void)
{
    assert(!p81_tests());
    exits();
    spectators();
    rejects();
    puts("P99 survivor departures passed");
    return 0;
}

/* Shares the command stub and native fade hooks in test_morb_fade.c. */

static AI_tdstActionTable actions[2];
static AI_tdstActionTableEntry entries[2][3];
static int resets[2],bad_reset,drop_at,drop_entry;
static const char *row;
static unsigned oso_active_roster(void) { return active; }
static unsigned oso_campaign_deaths(void) { return dead; }
static unsigned oso_hero_terminal(void *p)
{
    unsigned i;
    for (i=0;i<4;i++) if (p==bound[i]) return terminal&(1u<<i);
    return 0;
}
static void *oso_player_actor(int seat)
{
    assert(seat>=1 && seat<=4);
    return active&(1u<<(seat-1)) ? bound[seat-1] : NULL;
}

/* Exercise the real nine-field parser, including pre-sync skew. */
FILE *oso_open_driver_snapshot(void)
{
    FILE *f;
    unsigned i;
    if (row && !*row) return NULL;
    /* The harness runs in its own empty scratch directory. MSVCRT's
     * tmpfile() may instead try the root of the current drive. */
    f=fopen("p37-fixture-drivers.tmp","w+b");
    assert(f);
    if (row) fputs(row,f);
    else {
        fprintf(f,"%u",active);
        for (i=0;i<4;i++) fprintf(f," %lu",identities[i]);
        for (i=0;i<4;i++) fprintf(f," %lu",active&(1u<<i) ? connections[i] : 0ul);
    }
    rewind(f);
    return f;
}

static void recovery_setup(void)
{
    int i;
    memset(entries,0,sizeof entries);
    for (i=0;i<2;i++) {
        actions[i]=(AI_tdstActionTable){entries[i],3,0,0};
        gates[i].ai.ulNoComportInit=(uintptr_t)c;
        gates[i].ai.p_stActionTable=actions+i;
        resets[i]=0;
    }
    row=NULL;
    oso_cp_read_restore=1;
    oso_pending_finale=waiting=scripted=far=oso_cp_opening.stage=oso_world_preview.active=0;
    oso_online_save_lock=bad_reset=drop_entry=oso_stage=GAM_g_bEngineFrozen=GAM_g_bInGameMenu=0;
    drop_at=-1;
}

static void recovery_fault(int entering,int at,void *hero)
{
    if (entering==drop_entry && at==drop_at) {
        assert(hero);
        ++connections[(HIE_tdstSuperObject *)hero-heroes];
        drop_at=-1;
    }
}

/* Stub only the native reinit, not an I2 edge or a transition. */
static void fn_vReinitComport(void *p)
{
    AI_tdstIntelligence *ai=p;
    int i=ai==&gates[0].ai ? 0 : 1;
    assert(ai==&gates[i].ai && !oso_fade_run && !oso_morb_fade_running);
    assert(!oso_fr[i].serial && !oso_fades[i].seat && !paused && !waiting && !far);
    assert(ai->p_stCurrentComport==c+2 && ai->p_stPrevComport==c+1);
    assert(ai->p_stActionTable==actions+i && actions[i].p_stEntry==entries[i]);
    assert(ai->ulNoComportInit==(uintptr_t)c && !actions[i].ucNbEntriesUsed);
    ++resets[i];
    if (bad_reset) return;
    ai->p_stPrevComport=ai->p_stCurrentComport=(AI_tdstComport *)ai->ulNoComportInit;
    memset(entries[i],0,sizeof entries[i]);
}

static void next_pass(void)
{
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_morb_fade_tick();
    oso_fr_sync();
}

static void no_rearm(void)
{
    next_pass();
    next_pass();
    assert(!resets[0] && !resets[1] && !requests);
}

static void disconnect(void)
{
    active&=~8u;
    oso_morb_fade_tick();
    oso_fr_sync();
    assert(oso_fr[0].loss==FR_ABSENT && !oso_fades[0].seat && !restores);
    assert(!resets[0] && !hp_calls && !attempts && run(0)<0);
}

static void native_init(int i)
{
    AI_tdstIntelligence *ai=&gates[i].ai;
    assert(ai->p_stCurrentComport==c && ai->p_stPrevComport==c);
    assert(run(i)==0); /* I1 stays native */
    assert(init[0].uParam.lValue==341 && init[1].uParam.lValue==8);
    ai->p_stPrevComport=ai->p_stCurrentComport;
    ai->p_stCurrentComport=init[3].uParam.pComport;
}

static void fresh_entry(void)
{
    unsigned i;
    for (i=0;i<2;i++) {
        unsigned owner=i ? 0 : 3;
        HIE_tdstSuperObject before;
        float x=i ? 100 : 0;
        setup(2u|(1u<<owner));
        heroes[owner].pos=(Vector){x,0,3};
        heroes[1].pos.x=x+25;
        assert(run(i)==1 && observed==(int)owner+1 && oso_fr[i].serial);
        if (!i) {
            assert(run(i)==1 && oso_fr[i].effect==30);
            assert(heroes[owner].fTransparenceLevel==108 && !heroes[owner].vars[515]);
        }
        before=heroes[owner];
        active=2;
        oso_morb_fade_tick();
        oso_fr_sync();
        assert(!resets[i] && run(i)<0 && !restores);
        next_pass();
        next_pass();
        assert(resets[i]==1 && !resets[1-i] && !hp_calls && !attempts);
        assert(!memcmp(&before,heroes+owner,sizeof before));
        native_init(i);
        assert(run(i)==1 && !oso_fades[i].seat);
        heroes[1].pos.x=x+20;
        assert(run(i)==1 && !oso_fades[i].seat);
        heroes[1].pos.x=x+1;
        if (i) gates[i].st.ulCustomBits|=1ul<<29;
        assert(run(i)==1 && observed==2 && run(i)==1 && requests==1 && hp_calls==1);
        assert(g_stEngineStructure.ucPreviousLevel==(i ? 210 : 118));
        assert(heroes[1].st.ucSaveHitPoints==9 && !memcmp(&before,heroes+owner,sizeof before));
        next_pass();
        assert(resets[i]==1 && !oso_fr[i].serial);
    }
    ready();
    heroes[3].pos.z=0;
    if8=0;
    assert(run(0)==1 && heroes[3].fTransparenceLevel==0 && !hp_calls);
    disconnect();
    next_pass();
    native_init(0);
    assert(run(0)==1 && observed==2 && run(0)==1 && !hp_calls);
    if8=1;
    assert(run(0)==1 && hp_calls==1 && requests==1);
}

static void losses(void)
{
    int i;
    for (i=0;i<5;i++) {
        ready();
        if (i==0) ++connections[3]; /* resumed without a sampled vacancy */
        if (i==1) identities[3]=72;
        if (i==2) leases[3]+=UINT64_C(1)<<32;
        if (i==3) dead=8;
        if (i==4) terminal=8;
        assert(run(0)<0 && !restores && !hp_calls && !attempts);
        assert(oso_fr[0].loss && !oso_fr[0].gate.hero && !oso_fr[0].gate.vars);
        next_pass();
        assert(resets[0]==1 && !resets[1]);
    }
    ready(); paused=1; next_pass(); assert(run(0)<0 && oso_fades[0].seat==4);
    ++connections[3]; next_pass(); next_pass(); assert(!resets[0] && !restores);
    paused=0; next_pass(); assert(resets[0]==1);
    ready(); active=0; next_pass(); next_pass(); assert(!resets[0]);
    active=2; fresh=2; next_pass(); assert(!resets[0]);
    fresh=0; far=1; next_pass(); assert(!resets[0]);
    far=0; next_pass(); assert(resets[0]==1);
    ready(); disconnect(); oso_morb_fade_running=1;
    next_pass(); assert(!resets[0]); oso_morb_fade_running=0;
    next_pass(); assert(resets[0]==1);
    ready(); disconnect(); bad_reset=1; next_pass(); next_pass();
    assert(resets[0]==1 && observed<0 && run(0)<0);
}

static void evidence(void)
{
    static const char *const invalid[]={"","garbage","10 42 43 44 45 0 83 0",
        "10 42 43 44 45 0 83 0 83","2 42 43 44 45 0 83 0 0"};
    unsigned i;
    for (i=0;i<sizeof invalid/sizeof *invalid;i++) {
        ready(); row=invalid[i];
        assert(run(0)<0 && !hp_calls && !restores);
        no_rearm();
        row=NULL; no_rearm();
        assert(!oso_fr[0].serial && run(0)<0);
    }
    ready(); row="2 42 43 44 45 0 83 0 0";
    oso_morb_fade_tick(); /* relay got ahead of presence */
    assert(oso_fades[0].seat==4);
    active=2; oso_fr_sync(); assert(oso_fr[0].loss==FR_ABSENT);
    next_pass(); assert(resets[0]==1);
    ready(); row=NULL; active=2; row=""; assert(run(0)<0);
    row=NULL; next_pass(); assert(!resets[0]); next_pass(); assert(resets[0]==1);
    ready(); row="8 42 43 44 45 0 0 0 85"; oso_morb_fade_tick();
    active=8; oso_fr_sync(); next_pass();
    assert(oso_fades[0].seat==4 && !resets[0] && !requests);
    ready(); heroes[3].st.ucHitPoints=0; assert(run(0)<0); no_rearm();
    ready(); bound[3]=heroes+2; assert(run(0)<0); no_rearm();
    ready(); fresh=8; assert(run(0)<0); no_rearm();
    ready(); ++connections[3]; heroes[3].fTransparenceLevel=52;
    assert(run(0)<0 && !restores); next_pass();
    assert(heroes[3].fTransparenceLevel==52 && resets[0]==1);
}

static void rejects(void)
{
    int i;
    for (i=0;i<29;i++) {
        ready(); disconnect();
        switch (i) {
        case 0: gates->ai.ulNoComportInit=(uintptr_t)(c+1); break;
        case 1: gates->st.ulCustomBits|=GAM_C_CustBitNoAI; break;
        case 2: gates->st.ucMiscFlags=0; break;
        case 3: ++oso_fr_serial[0]; break;
        case 4: gates->ai.p_stPrevComport=c; break;
        case 5: entries[0][1].bUsed=1; break;
        case 6: actions[0].ucNbEntriesUsed=1; break;
        case 7: actions[1].p_stEntry=entries[0]+1; break;
        case 8: heroes[1].ai.p_stActionTable=actions; break;
        case 9: gates[1].mind.p_stIntelligence=&gates[0].ai; break;
        case 10: gates->ai.p_stCurrentSchedule=init; break;
        case 11: ++plane[7].uParam.lValue; break;
        case 12: ++g_stEngineStructure.lSubMapNumber; break;
        case 13: gp_stDynamicWorld=NULL; break;
        case 14: g_stEngineStructure.g_hNextMainActor=heroes+1; break;
        case 15: oso_world_preview.active=1; break;
        case 16: oso_cp_read_restore=0; break;
        case 17: waiting=1; break;
        case 18: oso_online_save_lock=1; break;
        case 19: oso_morb_fade_reset(); break;
        case 20: dead=2; break;
        case 21: host=0; break;
        case 22: gates->ai.p_stActionTable=actions+1; break;
        case 23: gates->brain.p_stMind=&gates[1].mind; break;
        case 24: oso_collect=2; break;
        case 25: gates->obj.h_3dData=&gates[1].draw; break;
        case 26: gates->mind.p_stAIModel=NULL; break;
        case 27: entries[0][2].p_stNode=plane; break;
        case 28: gates[1].st.otObjectPersonalType=80; break;
        }
        no_rearm();
        assert(!oso_fr[0].serial);
    }
    setup(2); gates->ai.p_stCurrentComport=c+2; gates->ai.p_stPrevComport=c+1;
    assert(run(0)<0); ++connections[1]; no_rearm();
    setup(2); heroes[1].pos.x=1; fault=NO_EDGE; assert(run(0)<0);
    ++connections[1]; no_rearm();
    setup(2); heroes[1].pos.x=1; drop_entry=1; drop_at=8;
    assert(run(0)<0 && heroes[1].lDrawModeMask==0x18); no_rearm();
}

static void boundaries(void)
{
    static const int before[]={12,16,25,30,35,36};
    static const int after[]={37,39,49,52};
    unsigned i;
    for (i=0;i<sizeof before/sizeof *before;i++) {
        ready(); heroes[3].vars[515]=1; drop_at=before[i];
        assert(run(0)<0 && !hp_calls && !attempts && !restores);
        assert(drop_at==-1);
        if (before[i]<=25) assert(heroes[3].vars[515]);
        if (before[i]<=16) assert(heroes[3].fTransparenceLevel==108);
        next_pass(); assert(resets[0]==1);
    }
    for (i=0;i<sizeof after/sizeof *after;i++) {
        ready(); drop_at=after[i];
        assert(run(0)<0 && hp_calls==1 && !requests && !oso_fr[0].serial);
        assert(heroes[3].st.ucSaveHitPoints==7 && heroes->st.ucSaveHitPoints==1);
        assert(g_stEngineStructure.ucPreviousLevel==(after[i]==52 ? 118 : 0));
        no_rearm();
    }
    ready(); fault=NO_SETTER; heroes[3].st.ucSaveHitPoints=7;
    assert(run(0)<0); ++connections[3]; no_rearm();
    ready(); fault=NO_SETTER; heroes[3].st.ucSaveHitPoints=7; drop_at=39;
    assert(run(0)<0 && !hp_calls && !oso_fr[0].serial); no_rearm();
    ready(); fault=POLICY_VETO; assert(run(0)==1 && hp_calls==1 && !requests);
    ++connections[3]; no_rearm();
    ready(); assert(run(0)==1 && requests==1); ++connections[3]; next_pass();
    assert(!resets[0] && !oso_fr[0].serial);
}

static void independent(void)
{
    setup(10);
    heroes[1].pos=(Vector){1,0,3};
    heroes[3].pos=(Vector){99,0,4};
    assert(run(0)==1 && run(1)==1 && run(0)==1 && run(1)==1);
    active=8; next_pass(); next_pass();
    assert(resets[0]==1 && !resets[1] && oso_fades[1].seat==4);
    heroes[3].pos.z=-1;
    assert(run(1)==1 && requests==1 && observed==4);
    setup(10); gates[1].pos.x=0; heroes[1].pos=(Vector){1,0,3};
    assert(run(0)==1 && run(1)==1 && run(0)==1 && run(1)==1);
    ++connections[1]; next_pass(); next_pass();
    assert(resets[0]==1 && resets[1]==1 && !restores && !attempts);
    setup(10); gates[1].pos.x=0; heroes[1].pos=(Vector){1,0,3};
    assert(run(0)==1 && run(1)==1 && run(0)==1 && run(1)==1);
    gates[0].st.ulCustomBits|=GAM_C_CustBitNoAI;
    gates[1].st.ulCustomBits|=GAM_C_CustBitNoAI;
    no_rearm();
    assert(!restores && heroes[1].fTransparenceLevel==108);
}

int main(void)
{
    assert(base_cases()==0);
    fresh_entry();
    losses();
    evidence();
    rejects();
    boundaries();
    independent();
    puts("P37: base fade and isolated pre-save recovery cases passed");
    return 0;
}

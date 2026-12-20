/* Isolated native boundary. No behavior changes on the adapter's behalf:
 * model only StrIntel.c's reset and the engine-owned I1 traversal. */
static int eco_resets;
static const char vacancy[]="13 1 0 3 4 1 0 3 4\n";

static void eco_reinit(AI_tdstIntelligence *ai)
{
    OsoEco *pin=oso_eco_pins+(p-oso_eco_profiles);
    assert(!oso_eco_run && !oso_eco_running && !pin->who.seat &&
           !pin->retired && !pin->init && !hp_calls && !attempts);
    assert((p==oso_eco_profiles || p==oso_eco_profiles+1) &&
           ai==&gates->ai && ai->p_stCurrentComport==behaviors+1 &&
           ai->p_stPrevComport==behaviors+2 && ai->ulNoComportInit==(uintptr_t)behaviors);
    assert(ai->p_stActionTable==actions && actions->p_stEntry==entries[0] && oso_fr_idle(ai));
    assert(active==13 && !identities[1] && !leases[1] && !connections[1]);
    assert(!eco_resets);
    ++eco_resets;
    if (bad_reset) return;
    ai->p_stPrevComport=ai->p_stCurrentComport=(AI_tdstComport *)ai->ulNoComportInit;
    memset(entries[0],0,sizeof entries[0]);
}

static void poll_gate(void)
{
    ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
    oso_eco_tick();
}

static void depart(void)
{
    active=13;
    identities[1]=connections[1]=0;
    leases[1]=0;
    bound[1]=NULL;
}

static void guest_pin(int index)
{
    int i;
    start(index,15);
    eco_resets=0;
    for (i=0;i<4;i++) identities[i]=connections[i]=i+1;
    eco_script.ucActionTableNbEntry=3;
    gates->ai.p_stActionTable=actions;
    gates->ai.ulNoComportInit=(uintptr_t)behaviors;
    starts->uwNodeToSkip=2; /* cached during the original wait */
    if (index==1) gates->st.ulCustomBits=0x8a000;
    heroes[0].pos.x=index==1 ? 20 : 70.8113f;
    heroes[1].pos.x=index ? (p->outer+p->inner)/2 : 47.5816f;
    assert(evaluate(1)==1 && observed==2 && oso_eco_pins[index].who.seat==2);
    assert(evaluate(1)==1 && evaluate(2)==1 && !hp_calls && !retreats);
    if (index<=1) assert(oso_eco_pins[index].init==starts);
}

static void recovered(int index,int skew)
{
    static const float d[]={46.8982f,46.2228f,45.5545f};
    OsoEco *pin=oso_eco_pins+index;
    HIE_tdstSuperObject before[4],replacement;
    char vars[sizeof initial];
    AI_tdstGetSetParam value={0};
    int i;
    guest_pin(index);
    /* 7bfab194: pin, then three more radial writes through the pair.
     * The old body is still polled on the step following the close. */
    for (i=0;i<3;i++) {
        poll_gate();
        oso_eco_sync();
        heroes[1].pos.x=index ? 16.25f-i*.5f : d[i];
        assert(evaluate(1)==1 && evaluate(2)==1);
    }
    memcpy(before,heroes,sizeof before);
    memcpy(vars,gates->vars,sizeof vars);
    if (!skew) row=vacancy; /* ahead of pre-sync poll */
    poll_gate();
    if (skew) {
        if (skew==1) row=vacancy; /* actor sync has already run */
        oso_eco_sync();
        row=vacancy; /* skew==2: closes immediately before I2 r1 */
        connections[1]=0; /* direct_connection stub: driver/presence mismatch */
        assert(evaluate(1)<0 && evaluate(2)<0 && !eco_resets && !pin->who.seat &&
               !pin->who.hero && pin->retired==2);
        poll_gate();
    }
    depart();
    oso_eco_sync();
    assert(eco_resets==1 && !restores && !requests && !hp_calls && !retreats &&
           !memcmp(before,heroes,sizeof before) && !memcmp(vars,gates->vars,sizeof vars));
    assert(gates->ai.p_stCurrentComport==behaviors && gates->ai.p_stPrevComport==behaviors);
    assert(starts[1].uParam.lValue==300 && starts[3].uParam.lValue==4 && key()==p->first);
    /* Engine wait stub: 16 ms steps. The new socket arrives mid-wait,
     * reusing the pointer, but starts with its own draw and actor lease. */
    for (i=0;i*16<300+16;i++) {
        if (i) poll_gate();
        if (i==6) {
            active=15;
            identities[1]=connections[1]=5;
            leases[1]=UINT64_C(0x200000009);
            bound[1]=heroes+1;
            heroes[1].lDrawModeMask=heroes[1].draw.lDrawMask=0x18;
            heroes[1].fTransparenceLevel=255;
            heroes[1].pos.x=66;
            row=NULL;
        }
        oso_eco_sync();
        g_ucNRule=1;
        g_p_stIntelligence=&gates->ai;
        assert(oso_eco_rule(gates,&gates->ai,starts,&value,!i)==0 && !pin->who.seat);
        assert(!restores && !hp_calls && !attempts && eco_resets==1);
    }
    assert(i==20);
    edge(starts+10,&value);
    heroes[0].pos.x=p->outer+2;
    assert(evaluate(1)==1 && !pin->who.seat); /* no inherited pin */
    heroes[0].pos.x=p->outer-1;
    assert(evaluate(1)==1 && observed==1 && pin->who.seat==1);
    heroes[1].pos.x=p->inner+.5f;
    replacement=heroes[1];
    assert(evaluate(1)==1 && evaluate(2)==1 && !hp_calls && !attempts);
    poll_gate();
    oso_eco_sync();
    heroes[0].pos.x=p->inner-1;
    assert(evaluate(1)==1 && finish()==1 && route==p->first && observed==1 &&
           attempts==1 && hp_calls==1 && heroes->st.ucSaveHitPoints==10);
    assert(!memcmp(&replacement,heroes+1,sizeof replacement) && !restores && eco_resets==1);
}

static void blocked(void)
{
    int i;
    for (i=0;i<3;i++) {
        oso_eco_sync();
        if (gates->ai.p_stCurrentComport==behaviors+1) assert(evaluate(1)<0);
        poll_gate();
    }
    assert(!eco_resets && !hp_calls && !attempts && !requests && !retreats && !restores);
}

static void eco_recovery_cases(void)
{
    int i;
    AI_tdstActionTable alias;
    for (i=0;i<3;i++) { recovered(0,i); recovered(1,i); }
    /* Ordinary owner: closest peer changes but original stays pinned. */
    guest_pin(0);
    heroes[0].pos.x=10;
    poll_gate(); oso_eco_sync();
    assert(!eco_resets && evaluate(1)==1 && evaluate(2)==1 && oso_eco_pins->who.seat==2);
    heroes[1].pos.x=49;
    assert(evaluate(1)==1 && evaluate(2)==1 && retreats==1 && !eco_resets);

    /* No proof, reserved slot, replacement, lease/socket rotation, death,
     * or bad driver publication: none is an unclaimed guest vacancy. */
    guest_pin(0); poll_gate(); depart(); identities[1]=2; blocked();
    guest_pin(0); poll_gate(); identities[1]=connections[1]=5; ++leases[1]; blocked();
    guest_pin(0); poll_gate(); connections[1]=5; blocked();
    guest_pin(0); poll_gate(); leases[1]+=UINT64_C(1)<<32; blocked();
    guest_pin(0); poll_gate(); dead=2; blocked();
    guest_pin(0); poll_gate(); depart(); row=""; blocked();
    guest_pin(0); poll_gate(); depart(); row="13 1 0 3 4 1 0 3 4 junk"; blocked();
    guest_pin(0); poll_gate(); depart(); row="13 1 0 3 4 1 2 3 4"; blocked();
    guest_pin(0); poll_gate(); depart(); row="15 1 2 3 4 1 2 3 4"; blocked();
    guest_pin(0); poll_gate(); depart(); leases[1]=1; blocked();
    guest_pin(0); poll_gate(); depart(); fresh=13; blocked();
    guest_pin(0); poll_gate(); depart(); dead=13; blocked();
    guest_pin(0); poll_gate(); depart(); connections[0]=2; blocked();
    guest_pin(0); poll_gate(); depart(); leases[0]=UINT64_C(0x100000009); blocked();
    guest_pin(0); poll_gate(); depart(); oso_eco_reset(); blocked();
    guest_pin(1); poll_gate(); depart(); far=1; blocked();
    guest_pin(1); poll_gate(); depart(); identities[1]=2; blocked();
    guest_pin(1); poll_gate(); depart(); gates->ai.p_stPrevComport=behaviors; blocked();
    guest_pin(1); poll_gate(); depart(); gates->vars[0]=1; blocked();
    guest_pin(1); poll_gate(); depart(); dispatch[1][6].uParam.szString="boat02"; blocked();
    guest_pin(1); poll_gate(); depart(); heroes[2].ai.p_stActionTable=actions; blocked();
    guest_pin(1); poll_gate(); depart(); entries[0][1].bUsed=1; blocked();
    guest_pin(1); poll_gate(); depart(); dead=13; blocked();
    guest_pin(1); poll_gate(); depart(); row="13 1 0 3 4 1 0 3 4 extra"; blocked();
    guest_pin(1); assert(evaluate(1)==1); depart(); poll_gate(); blocked();
    guest_pin(1); heroes[1].pos.x=13; assert(evaluate(1)==1); depart(); poll_gate(); blocked();
    guest_pin(1); heroes[1].pos.x=14; assert(evaluate(1)==1 && evaluate(2)==1);
    poll_gate(); depart(); blocked();
    guest_pin(1); heroes[1].pos.x=17; assert(evaluate(1)==1 && evaluate(2)==1);
    poll_gate(); depart(); blocked();
    guest_pin(2); poll_gate(); depart(); blocked();
    guest_pin(0); heroes[1].pos.x=24; assert(evaluate(1)==1);
    depart(); poll_gate(); blocked(); /* I4 cannot be recycled */
    guest_pin(0); assert(evaluate(1)==1); depart(); poll_gate(); blocked(); /* partial r1 */
    guest_pin(0); heroes[1].pos.x=48; assert(evaluate(1)==1 && evaluate(2)==1);
    poll_gate(); depart(); blocked();
    /* A prospective row alone never resets, even if a different driver
     * appears, a late vacancy materializes, or I2 changes underneath us. */
    for (i=0;i<6;i++) {
        guest_pin(0); poll_gate(); row=vacancy; oso_eco_sync();
        assert(oso_eco_pins->retired==2 && !eco_resets);
        if (i==0) row=NULL;
        if (i==1) { identities[1]=connections[1]=5; ++leases[1]; row=NULL; }
        if (i==2) ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        if (i==3) ++radial[0].uParam.lValue;
        if (i==4) oso_eco_reset();
        if (i==5) leases[1]+=UINT64_C(1)<<32;
        poll_gate();
        if (i>=2) depart();
        blocked();
    }
    /* Mutate the verified controller between polling and sync. */
#define VETO(change) do { guest_pin(0); poll_gate(); depart(); change; blocked(); } while (0)
    VETO(oso_world_preview.active=1);
    VETO(oso_cp_opening.stage=1);
    VETO(oso_online_save_lock=1);
    VETO(reconnect=1);
    VETO(paused=1);
    VETO(host=0);
    VETO(++g_stEngineStructure.lSubMapNumber);
    VETO(gates->st.ulCustomBits=GAM_C_CustBitNoAI);
    VETO(gates->ai.p_stPrevComport=behaviors);
    VETO(gates->ai.ulNoComportInit=(uintptr_t)(behaviors+2));
    VETO(gates->ai.p_stCurrentSchedule=starts);
    VETO(gates->vars[0]=2);
    VETO(put(gates->vars,ECO_DISTANCE,25));
    VETO(starts[1].uParam.lValue=299);
    VETO(starts->uwNodeToSkip=3);
    VETO(starts[10].uParam.pComport=behaviors+3);
    VETO(dispatch[0][10].uParam.szString="astro_00");
    VETO(++eco_script.ucActionTableNbEntry);
    VETO(actions->ucNbEntries=2);
    VETO(entries[0][2].p_stNode=starts);
    VETO(gates->ai.p_stActionTable=actions+1);
    VETO(heroes[0].ai.p_stActionTable=actions);
    VETO(alias=*actions; alias.p_stEntry++; heroes[2].ai.p_stActionTable=&alias);
    VETO(heroes[2].mind.p_stReflex=&gates->ai);
    VETO(heroes[2].obj.h_3dData=gates->obj.h_3dData);
    VETO(gates->obj.h_3dData=&gates[1].draw);
    VETO(gates->st.ulCustomBits=GAM_C_CustBitNoAIWhenTooFar; far=1);
    VETO(++g_stEngineStructure.stEngineTimer.ulTrameNumber);
#undef VETO
    guest_pin(0); poll_gate(); depart(); bad_reset=1; oso_eco_sync();
    assert(eco_resets==1 && evaluate(1)<0);
    poll_gate(); oso_eco_sync();
    assert(eco_resets==1 && !hp_calls && !attempts && !requests); /* never retry */
    puts("P145/P248: both Boat exits x 3 vacancy timings, re-entry, retreat and denials passed");
}

/* Use the regular native movie callbacks and the checked Plum_10 nodes. */
static void plum(unsigned from,int vacant)
{
    setup(1,from);
    add_guest4();
    range[3]=4.75f;
    if (vacant) { party[0]=NULL; owner=lease=0; }
    else hero->st.ucHitPoints=0;
    space_state=1;
}

static int test_umber(void)
{
    int misses=0;
    for (unsigned from=3;from<=9;from+=6) for (int vacant=0;vacant<=1;vacant++) {
        AI_tdstNodeInterpret *g=gate+(from==9 ? 3 : 0);
        AI_tdstNodeInterpret *next=gate+(from==9 ? 7 : 6);
        void *literal;
        /* Once the P1 visitor has locked I4, E99 belongs to the cast.
         * Neither version needs that seat to remain live during playback. */
        setup(1,from); add_guest4(); live=9;
        hero->st.ucHitPoints=hero->st.ucHitPointsMax=12;
        approach(1);
        assert(oso_tm.visitor==hero);
        if (from==9) assert(oso_tm_button(ctrl,actions+21,gate+10,1));
        activate(); edge(from,4,1); assert(oso_tm_prompt()==97);
        live=8;
        if (vacant) { party[0]=NULL; owner=lease=0; }
        else hero->st.ucHitPoints=0;
        sent(0); cleanup(0); received(); accept();

        plum(from,vacant);
        literal=&hero->obj;
        if (oso_tm_range(ctrl,hero,waypoint,next,vacant ? 1.f : 40.f)!=4.75f ||
            oso_tm.phase!=TM_NEAR) { misses++; continue; }
        if (from==9) {
            space_state=2; /* held guest + P1 press */
            assert(!oso_tm_button(ctrl,actions+21,gate+10,1) && !oso_tm.interaction);
            space_state=0;
            assert(!oso_tm_button(ctrl,actions+21,gate+10,1));
            space_state=1;
            assert(oso_tm_button(ctrl,actions+21,gate+10,0) && oso_tm.interaction);
        }
        assert(oso_axel_ref(ctrl,g+10,literal)==&party[3]->obj);
        assert(oso_axel_ref(ctrl,g+30,literal)==&party[3]->obj);
        assert(oso_axel_ref(ctrl,g+17,literal)==literal && oso_axel_ref(ctrl,g+23,literal)==literal);
        assert(oso_axel_ref(ctrl,gate+(from==3 ? 180 : 83),literal)==literal);
        activate(); ++g_stEngineStructure.stEngineTimer.ulTrameNumber;
        edge(from,4,1);
        assert(oso_tm_prompt()==97 && oso_tm.visitor==party[3] && oso_tm.ray==hero);
        sent(0); cleanup(0); read_signal(); assert(!request());
        oso_tm_pair(body,receive+108); accept();

        plum(from,vacant); range[3]=5;
        assert(oso_tm_range(ctrl,hero,waypoint,next,1)>=5 && oso_tm.phase==TM_WAIT);
        plum(from,vacant); fresh=8;
        assert(oso_tm_range(ctrl,hero,waypoint,next,1)>=5 && oso_tm.phase==TM_WAIT);
        plum(from,vacant); approach(40);
        if (from==9) assert(oso_tm_button(ctrl,actions+21,gate+10,0));
        activate(); other_lease[3]+=UINT64_C(0x100000000);
        edge(from,4,1); assert(!oso_cut && !request());
        plum(from,vacant); bit(1113); approach(40);
        activate(); edge(from,4,1); assert(!oso_cut);
        if (from==9) {
            plum(from,vacant); approach(40);
            assert(!oso_tm_button(ctrl,actions+21,gate+9,0));
            activate(); edge(from,4,1); assert(!oso_cut);
            plum(from,vacant); approach(40); other_owner[3]++;
            assert(!oso_tm_button(ctrl,actions+21,gate+10,1));
            activate(); edge(from,4,1); assert(!oso_cut);
        }
    }
    printf("Plum_10 I3/I9 dead/vacant entrant failures: %d/4\n",misses);
    return misses;
}

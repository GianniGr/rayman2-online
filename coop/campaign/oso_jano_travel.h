/* PC Vulca_20, after oso_director.h. Read-only spatial operands. Never
 * replace the fixed hero in the cast, the attack scripts or a setter. */
#ifndef OSO_JANO_TRAVEL_H
#define OSO_JANO_TRAVEL_H

/* Collect eligible guests in menu seat order. No cached loans. */
static unsigned oso_jano_runners(void *ray,HIE_tdstSuperObject **heroes,unsigned limit)
{
    unsigned live,count=0;
    if (!ray || ray!=g_stEngineStructure.g_hMainActor ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Vulca_20") ||
        !oso_vulca_free() || g_stEngineStructure.xDemoMode || oso_jano.token ||
        ray!=oso_clark_ray() || ray!=oso_mine_movie_find(1,0,0,0)) return 0;
    live=oso_campaign_live(1)&~oso_fresh_clones();
    if (live&1u) return 0;
    for (unsigned seat=2;seat<=4 && count<limit;seat++) {
        HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
        if (!hero || (oso_std(hero)->ulCustomBits&0x12000ul) || !oso_jano_seat(seat,ray)) continue;
        /* One binding validates every active socket against this roster. */
        if (!count && !oso_jano_connection(seat)) return 0;
        heroes[count++]=hero;
    }
    return count;
}

/* Exact static vertices, radius and null parent. The last point belongs
 * to #65, not #41's later C74 -> I22 -> I23 Mapmonde path. */
static const uint32_t oso_jano_wp[][5]={
    {0xc3a20abb,0x43994c72,0xc4063e35,0x40400000,0},
    {0xc3a60b4d,0x4392b991,0xc4062805,0x40400000,0},
    {0xc3ae469d,0x438c4677,0xc40601a2,0x40400000,0},
    {0xc3b61f34,0x4388edba,0xc405d1b5,0x40400000,0},
    {0xc3bb91ca,0x43a831d8,0xc4062b25,0x41000000,0},
    {0xc3ca0b8b,0x43bc311a,0xc4062b48,0x41000000,0},
    {0xc3eb3f7e,0x43d5e6f0,0xc4064333,0x41000000,0},
    {0xc401881e,0x43db107a,0xc4060be2,0x41000000,0},
    {0xc40e2360,0x43cfff9f,0xc4062db7,0x40a00000,0},
    {0xc4114019,0x43b72ff9,0xc4062162,0x40a00000,0},
    {0xc40bb842,0x43d7504d,0xc4062160,0x3f800000,0},
    {0xc41bfadb,0x435ac8f6,0xc4051431,0x41000000,0}
};

/* Only mark single-waypoint < tests whose branch advances d24. I12's
 * compound tests must describe one body. I18r2 sets bit 28 instead. */
static int oso_jano_chase_site(void *actor,HIE_tdstSuperObject *ray,void *wp,
                               AI_tdstNodeInterpret *next,float *gate)
{
    static const struct {
        unsigned char behavior,stage,rules,rule,cursor,depth,cond,radius,point,advance;
    } sites[]={
        {12,0,1,1,30,4,6,21,0}, {12,0,1,1,36,4,6,21,1},
        {12,0,1,1,59,4,6,21,2}, {12,0,1,1,65,4,6,21,3},
        {12,0,1,1,133,7,7,30,1}, {12,0,1,1,139,7,7,30,2},
        {12,0,1,1,146,7,7,30,0}, {12,0,1,1,152,7,7,30,3},
        {13,2,2,1,23,3,6,21,4,1}, {13,2,2,1,50,4,7,25,4},
        {14,3,2,1,23,3,6,8,5,1},  {14,3,2,1,50,4,7,26,5},
        {15,4,3,1,6,2,6,25,6,1},  {15,4,3,2,17,3,7,37,6},
        {16,5,3,2,11,3,6,35,7,1}, {17,6,3,1,6,2,6,23,7,1},
        {17,6,3,2,17,4,7,26,8},   {18,7,4,1,6,2,6,22,9,1},
        {18,7,4,2,6,2,6,10,8},  {18,7,4,3,26,4,7,26,9},
        {19,8,3,1,4,2,6,30,0},  {19,8,3,2,9,3,7,40,0},
        {24,67,3,1,6,2,6,8,10,1}, {24,67,3,2,11,3,7,10,8}
    };
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    unsigned long behavior;
    if (actor!=oso_ly_find(41,15,18,"OLD_jano_boss_I1") ||
        actor!=oso_mine_movie_find(41,15,18,1) ||
        !(m=oso_mine_movie_mind(actor,24,0,0,30,179)) || !oso_ly_rule(m,g_ucNRule) ||
        g_p_stIntelligence->p_stCurrentSchedule ||
        !oso_comport_id(*g_p_stIntelligence->p_p_stScriptAI,g_p_stIntelligence->p_stCurrentComport,&behavior) ||
        (behavior==19)!=(wp==NULL)) return 0;
    for (unsigned i=0;i<sizeof sites/sizeof *sites;i++) {
        unsigned d=sites[i].depth;
        if (behavior!=sites[i].behavior || g_ucNRule!=sites[i].rule ||
            !(n=oso_clark_nodes(m,sites[i].rule,sites[i].rules)) || next!=n+sites[i].cursor) continue;
        if (!oso_mine_movie_byte(m,24,eDsgVarType_0To255,174,sites[i].stage) ||
            next->ucDepth!=d+1 || next->eType!=13 || next->uParam.xValue!=sites[i].radius) return 0;
        if (!wp)
            return next[-3].ucDepth==d && oso_tm_arg(next-3,1,sites[i].cond) &&
                   next[-2].ucDepth==d+1 && oso_tm_arg(next-2,3,7) &&
                   next[-1].ucDepth==d+2 && oso_tm_ref(next-1,ray);
        *gate=sites[i].advance ? next->uParam.xValue : 0.f;
        return next[-5].ucDepth==d && oso_tm_arg(next-5,1,sites[i].cond) &&
               next[-4].ucDepth==d+1 && oso_tm_arg(next-4,2,24) &&
               next[-3].ucDepth==d+2 && oso_tm_ref(next-3,ray) &&
               next[-2].ucDepth==d+2 && oso_tm_arg(next-2,3,17) &&
               next[-1].ucDepth==d+3 && next[-1].eType==26 && next[-1].uParam.m_hWayPoint==wp &&
               !memcmp(wp,oso_jano_wp[sites[i].point],sizeof *oso_jano_wp);
    }
    return 0;
}

static int oso_jano_reward_site(void *actor,void *ray,void *wp,void *next)
{
    OsoJanoChoice cast=oso_jano;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    const char *initial;
    if (actor!=cast.movie || ray!=cast.ray || actor!=oso_ly_find(65,19,24,"MOM_OLD_THX2") ||
        !(m=oso_ly_mind(actor,9,120,4147,1,3)) || m!=cast.thx ||
        !(n=oso_clark_nodes(m,1,1)) || next!=n+6 || !oso_tm_arg(n,0,3) ||
        !oso_tm_arg(n+1,1,6) || !oso_tm_arg(n+2,2,24) || !oso_tm_arg(n+3,11,3) ||
        !oso_tm_arg(n+4,3,17) || !oso_tm_arg(n+5,11,1) || !oso_tm_arg(n+6,11,6) ||
        !oso_clark_wp(m,1,88,wp) || !oso_clark_radius(m,6,108,10.f) ||
        !(initial=m->p_stDsgMem->p_cDsgMemBufferInit) || initial==m->p_stDsgMem->p_cDsgMemBuffer ||
        memcmp(initial+88,&wp,sizeof wp) || memcmp(wp,oso_jano_wp[11],sizeof *oso_jano_wp)) return 0;
    return oso_jano_resolve(&cast,1);
}

int oso_jano_travel_wp(void *actor,void *origin,void *wp,void *next,float *out)
{
    HIE_tdstSuperObject *heroes[3];
    unsigned count;
    float best=-1.f,gate=0;
    MS_tdxHandleToStandardGame st;
    if (!actor || !wp || !next || !out || !(st=oso_std(actor)) ||
        (st->otObjectPersonalType!=40 && st->otObjectPersonalType!=64) ||
        !(count=oso_jano_runners(origin,heroes,3))) return 0;
    if (st->otObjectPersonalType==40) {
        if (!oso_jano_chase_site(actor,origin,wp,next,&gate)) return 0;
        /* A lagging or rebound lower seat cannot mask a crossing. Keep
         * its exact distance if nobody crosses or this is a pressure read. */
        best=fn_xDistanceBetweenPersoAndWP(heroes[0],wp);
        for (unsigned i=1;i<count && gate>0 && best>=gate;i++) {
            float d=fn_xDistanceBetweenPersoAndWP(heroes[i],wp);
            if (d>=0 && d<gate) best=d;
        }
    } else {
        if (!oso_jano_reward_site(actor,origin,wp,next)) return 0;
        for (unsigned i=0;i<count;i++) {
            float d=fn_xDistanceBetweenPersoAndWP(heroes[i],wp);
            if (d>=0 && (best<0 || d<best)) best=d;
        }
    }
    if (!(best>=0)) return 0;
    *out=best;
    return 1;
}

void *oso_jano_travel_xy(void *actor,void *origin,void *target,void *next)
{
    HIE_tdstSuperObject *hero;
    MS_tdxHandleToStandardGame st;
    if (actor && origin==actor && next && (st=oso_std(actor)) && st->otObjectPersonalType==40 &&
        oso_jano_runners(target,&hero,1) && oso_jano_chase_site(actor,target,NULL,next,NULL)) return hero;
    return target;
}
#endif

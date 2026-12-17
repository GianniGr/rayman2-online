/* Water_20 PC, buildlogs/r11-temple.md. Passive host candidates only.
 * A BOSS lock changes MainActor targeting. Neither candidate dispatches a
 * rule, obtains a life token, grants credit, changes AI or authorizes an exit.
 *
 * Integration (GameEng.c, once, outside OSO_DIRECTOR_TEST):
 * - Copy this header beside oso_director.h; include it in that header
 *   before oso_director_visit. Immediately after oso_visit_started=1
 *   call oso_temple_fight_visit(); reset with oso_temple_fight_reset() in
 *   oso_director_reset. Beside oso_guardian_fight_edge, before rule dispatch:
 *   oso_temple_fight_edge(actor,&edge,(*ai->p_p_stScriptAI)->ulNbComport).
 * - AI/Procedur.c (extern declarations matching the definitions below):
 *   In ChangeOneCustomBit AFTER the actual setter, if ulMask==(1ul<<28):
 *     oso_temple_fight_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,
 *         oso_bits_before,fn_ulStandardGameGetCustomBits(hStdGame));
 *   In SetBooleanInArray after argument evaluation, before fn_ucGetDsgVar:
 *     oso_temple_fight_before(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);
 *   Immediately after fn_ucSetDsgVar (ucArrayId is now the status):
 *     oso_temple_fight_written(p_SuperObjPerso,p_stTree,ucArrayId==C_VALID_SET);
 *   Only in case eProc_KillPerso immediately AFTER the unblocked call to
 *   fn_vKillEngineObjectOrAlwaysByPointer, not at procedure dispatch:
 *     oso_temple_fight_killed(p_SuperObjPerso,p_stTree,hKilledObject);
 * - oso.h SAMPLES loop, after dead/scene filtering, before fprintf:
 *     oso_temple_fight_sample(tick,i,generation,seq);
 *   oso_entities.h: initialize int boss=-1,ice=-1 per WORLD. Immediately
 *   after memcpy(body + used,item,len + 1), capture e->flags for e->id
 *   23 and 38 respectively. After fprintf WORLD:
 *     oso_temple_fight_snapshot(tick,truncated,boss,ice);
 *   In oso_campaign_step alongside oso_razor_pair, ONLY on successful
 *   STATE/WORLD flush after AI and life: oso_temple_fight_flush(tick,oso_skip_pressed).
 *   Missing callbacks are not evidence. Input samples are host observations,
 *   not a claim about presentation or save persistence on a remote peer.
 */
#ifndef OSO_TEMPLE_FIGHT_H
#define OSO_TEMPLE_FIGHT_H

#define OSO_TEMPLE_CONTACT (1ul<<28)
#define OSO_TEMPLE_OPEN (1ul<<30)
#define OSO_TEMPLE_KEY 0x20u
/* fn_vDesactiveAnObject(ice), KillPerso(boss), ordinary active. Culling
 * leaves 2 and is never accepted as either of the first two states. */
enum { OSO_TEMPLE_OFF=0, OSO_TEMPLE_KILLED=3, OSO_TEMPLE_ACTIVE=6 };

typedef struct {
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame standard;
    tdstEngineObject *object;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    unsigned long behavior;
} OsoTempleActor;

typedef struct {
    void *root,*inactive,*world,*world_mind,*hero[4];
    OsoTempleActor body,ice;
    uint64_t lease[4];
    unsigned long owner[4],generation[4],sequence[4],baseline[4];
    unsigned long frame,tick,snapshot,samples,returned,start,contact,kill,finish;
    unsigned fighters,survivors,controlled,advanced,word;
    int cold,invalid,cleared,writing,written;
} OsoTempleFight;
static OsoTempleFight oso_temple_fight;
static AI_tdstMind *oso_temple_mind(HIE_tdstSuperObject *so);

static void oso_temple_fight_reset(void)
{
    memset(&oso_temple_fight,0,sizeof oso_temple_fight);
}

static void oso_temple_fight_visit(void)
{
    const char *map=getenv("OSO_EXPECT_MAP");
    HIE_tdstSuperObject *world;
    AI_tdstMind *mind;
    unsigned word;
    int i;
    oso_temple_fight_reset();
    if (!oso_visit_started || !oso_director_host() || !map ||
        !oso_director_map_equal(map,"Water_20") ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Water_20") ||
        g_stEngineStructure.stEngineTimer.ulTrameNumber!=1 ||
        !gp_stDynamicWorld || !gp_stInactiveDynamicWorld || getenv("OSO_TEST_LEVEL_NEXT") ||
        oso_world_preview.active || !(world=oso_credit_world()) ||
        !(mind=oso_temple_mind(world)) || !oso_world_cell_value(36,&word) ||
        (word&OSO_TEMPLE_KEY)) return;
    for (i=0;i<oso_count;++i)
        if (oso_director_map_equal(oso_rules[i].level,map)) return;
    oso_temple_fight.root=gp_stDynamicWorld;
    oso_temple_fight.inactive=gp_stInactiveDynamicWorld;
    oso_temple_fight.world=world;
    oso_temple_fight.world_mind=mind;
}

static void oso_temple_trace(const char *event)
{
    if (!oso_trace) return;
    fprintf(oso_trace,"TEMPLE %lu %s 1158 %u\n",
            (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
            event,oso_temple_fight.survivors);
    fflush(oso_trace);
}

static unsigned long oso_temple_frame(void)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!s->root || s->invalid || s->finish) return 0;
    if (!frame || frame!=s->frame+1 || !oso_visit_started || !oso_director_host() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Water_20") ||
        gp_stDynamicWorld!=s->root || gp_stInactiveDynamicWorld!=s->inactive ||
        oso_outer || oso_final_group || oso_stage!=OSO_ENCOUNTER_IDLE ||
        oso_encounter_kind()!=OSO_FREE_PLAY ||
        oso_life_wiped() || oso_encounter_waiting() || oso_reconnecting() ||
        oso_world_preview.active) {
        s->invalid=1;
        return 0;
    }
    return frame;
}

static int oso_temple_playing(void)
{
    return !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
           !oso_control_sequence() && !oso_scene_active() && !g_stEngineStructure.g_hNextMainActor;
}

static AI_tdstMind *oso_temple_mind(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=so ? HIE_fn_hGetSuperObjectObject(so) : NULL;
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

/* Compare saved addresses only to freshly resolved records. A recycled
 * superobject, duplicate fixed ID or a new brain cannot inherit an edge. */
static HIE_tdstSuperObject *oso_temple_find(long id,long family,long model)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    HIE_tdstSuperObject *so,*found=NULL;
    int i;
    for (i=0;i<2;++i) {
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType!=id-1) continue;
            if (found || st->otObjectFamilyType!=family || st->otObjectModelType!=model ||
                st->h_SuperObject!=so || (st->ucMiscFlags&GAM_C_Always) ||
                so->hFatherDyn!=roots[i]) return NULL;
            found=so;
        }
    }
    return found;
}

static int oso_temple_actor(OsoTempleActor *a,void *actor,unsigned long behavior,unsigned flags)
{
    int boss=a==&oso_temple_fight.body;
    HIE_tdstSuperObject *so=boss ? oso_temple_find(23,13,16) : oso_temple_find(38,10,22);
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    tdstEngineObject *obj;
    if (!so || so!=actor || !(st=oso_std(so)) || (st->ucMiscFlags&7u)!=flags ||
        (flags==OSO_TEMPLE_ACTIVE && (so->hFatherDyn!=gp_stDynamicWorld || !so->hGlobalMatrix)) ||
        !(mind=oso_temple_mind(so)) || !(ai=mind->p_stIntelligence) ||
        !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport!=(boss ? 9u : 6u) || !table->p_stComport ||
        !behavior || behavior>table->ulNbComport ||
        ai->p_stCurrentComport!=(AI_tdstComport *)table->p_stComport+(behavior-1)) return 0;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!boss && st->eInitFlagWhenDeadOrTaken!=OI_Always) return 0;
    if (boss && (!oso_boss_identity(so) || st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded ||
        st->ucHitPoints>st->ucHitPointsMax ||
        (st->ucHitPointsMax!=3 && st->ucHitPointsMax!=5 &&
         st->ucHitPointsMax!=6 && st->ucHitPointsMax!=8))) return 0;
    if (!a->so) {
        a->so=so;
        a->standard=st;
        a->object=obj;
        a->mind=mind;
        a->ai=ai;
        a->table=table->p_stComport;
    }
    return a->so==so && a->standard==st && a->object==obj && a->mind==mind &&
           a->ai==ai && a->table==table->p_stComport;
}

/* next is the interpreter cursor AFTER evaluation, not the procedure node.
 * Only call after re-resolving a. Indices verified by temple_profiles.py. */
static int oso_temple_site(const OsoTempleActor *a,unsigned rule,void *next,unsigned index)
{
    AI_tdstComport *c=&a->table[a->behavior-1];
    return a->ai==g_p_stIntelligence && !ucIsInSchedule && !g_ucIsInMacro &&
           g_ucNRule==rule && c->ucNbRules>=rule && c->p_stRules &&
           c->p_stRules[rule-1].p_stNodeInterpret &&
           next==c->p_stRules[rule-1].p_stNodeInterpret+index;
}

static int oso_temple_word(unsigned *word)
{
    OsoTempleFight *s=&oso_temple_fight;
    HIE_tdstSuperObject *world=oso_credit_world();
    return world && world==s->world && oso_temple_mind(world)==s->world_mind &&
           oso_world_cell_value(36,word);
}

static int oso_temple_key(int set)
{
    unsigned word;
    return oso_temple_word(&word) && !!(word&OSO_TEMPLE_KEY)==set;
}

static int oso_temple_control(HIE_tdstSuperObject *so)
{
    AI_tdstMind *mind=oso_temple_mind(so);
    AI_tdstIntelligence *ai=mind ? mind->p_stIntelligence : NULL;
    AI_tdstScriptAI *table;
    return ai && ai->p_p_stScriptAI && (table=*ai->p_p_stScriptAI) &&
           table->ulNbComport>=2 && table->p_stComport &&
           ai->p_stCurrentComport==(AI_tdstComport *)table->p_stComport+1 && oso_reflex(so,4);
}

/* Pin the live roster at the opener. Death can only shrink this mask, even
 * if free-play respawn later restores health. Never substitute a late join
 * or a new lease. The native script always operates on the original P1. */
static int oso_temple_party(int bind)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned live=oso_campaign_live(1),i,j;
    if (bind) {
        if (live!=(oso_active_roster()&~oso_campaign_deaths()&15u)) return 0;
        s->fighters=s->survivors=live;
    }
    if (!(s->fighters&1u) || (live&~s->fighters) || (live&oso_fresh_clones())) return 0;
    s->survivors&=~oso_campaign_deaths();
    if (!s->survivors || (live&s->survivors)!=s->survivors ||
        (!s->start && !(s->survivors&1u))) return 0;
    for (i=0;i<4;++i) if (s->fighters&(1u<<i)) {
        HIE_tdstSuperObject *hero=oso_player_actor(i+1);
        MS_tdxHandleToStandardGame st;
        unsigned long owner=oso_owner_id(i);
        uint64_t lease=oso_actor_generation(i+1);
        if (!hero || !owner || !lease || (hero==g_stEngineStructure.g_hMainActor)!=(i==0)) return 0;
        for (j=0;j<i;++j) if (s->hero[j]==hero || s->owner[j]==owner) return 0;
        if (bind) {
            s->hero[i]=hero;
            s->owner[i]=owner;
            s->lease[i]=lease;
        } else if (hero!=s->hero[i] || owner!=s->owner[i] || lease!=s->lease[i]) return 0;
        if (!(st=oso_std(hero)) || st->h_SuperObject!=hero ||
            st->otObjectFamilyType || st->otObjectModelType ||
            (!i && st->otObjectPersonalType) || !st->ucHitPointsMax ||
            st->ucHitPoints>st->ucHitPointsMax) return 0;
    }
    return 1;
}

static int oso_temple_body_edge(void *actor,const OsoRule *r,unsigned long count,unsigned long t)
{
    OsoTempleFight *s=&oso_temple_fight;
    OsoTempleActor *a=&s->body;
    unsigned long bits;
    if (r->family!=13 || r->model!=16 || count!=9 ||
        r->from!=(a->so ? a->behavior : 1ul) ||
        !oso_temple_actor(a,actor,r->to,OSO_TEMPLE_ACTIVE) ||
        a->ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule ||
        g_ucNRule!=(r->from==4 ? 2 : (r->to==4 || r->to==5) ? 3 : 1) ||
        !oso_temple_party(r->from==1)) return 0;
    bits=a->standard->ulCustomBits;
    if (!!(bits&OSO_TEMPLE_CONTACT)!=!!(s->contact && !s->cleared)) return 0;
    switch (r->from) {
    case 1:
        if (r->to!=6 || (bits&OSO_TEMPLE_OPEN) || !oso_temple_playing()) return 0;
        break;
    case 6: if (r->to!=7) return 0; break;
    case 7: if (r->to!=8) return 0; break;
    case 8:
        if (r->to!=3 || !s->returned || t<=s->returned || !(bits&OSO_TEMPLE_OPEN) ||
            !oso_temple_playing() || !oso_temple_control(s->hero[0])) return 0;
        s->start=t;
        s->returned=0;
        break;
    case 3:
        if (r->to==4 && !s->contact) break;
        if (r->to!=9 || !s->contact || (s->ice.behavior!=5 && s->ice.behavior!=3)) return 0;
        break;
    case 4: if (r->to!=3) return 0; break;
    case 9: if (r->to!=2) return 0; break;
    case 2: if (r->to!=5 || !s->cleared) return 0; break;
    default: return 0;
    }
    a->behavior=r->to;
    return 1;
}

static int oso_temple_ice_edge(void *actor,const OsoRule *r,unsigned long count,unsigned long t)
{
    OsoTempleFight *s=&oso_temple_fight;
    OsoTempleActor *a=&s->ice;
    if (r->family!=10 || r->model!=22 || count!=6 ||
        r->from!=(a->so ? a->behavior : 2ul) ||
        !oso_temple_actor(a,actor,r->to,OSO_TEMPLE_ACTIVE) ||
        a->ai!=g_p_stIntelligence || g_ucIsInMacro || ucIsInSchedule ||
        g_ucNRule!=(r->from==2 ? 2 : 1)) return 0;
    switch (r->from) {
    case 2: if (r->to!=6) return 0; break; /* May arm before the intro. */
    case 6: if (r->to!=1 || !s->start) return 0; break;
    case 1: if (r->to!=5 || s->contact!=t) return 0; break; /* 1->4 missed. */
    case 5: if (r->to!=3) return 0; break;
    default: return 0;
    }
    a->behavior=r->to;
    return 1;
}

static void oso_temple_fight_edge(void *actor,const OsoRule *r,unsigned long count)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned long t;
    if (!oso_director_map_equal(r->level,"Water_20") ||
        (r->actor!=1 && r->actor!=13 && r->actor!=23 && r->actor!=38) ||
        !(t=oso_temple_frame())) return;
    if (r->actor==13) {
        /* World 13's clear branch, never its hint or pre-cleared cleanup. */
        AI_tdstMind *mind;
        if (r->reflex || r->from!=1 || r->to!=3) return;
        if (s->cold || !actor || actor!=oso_temple_find(13,2,12) || r->family!=2 ||
            r->model!=12 || count!=5 || !(mind=oso_temple_mind(actor)) ||
            !g_p_stIntelligence || mind->p_stIntelligence!=g_p_stIntelligence ||
            g_ucNRule!=2 || !oso_temple_key(0)) s->invalid=1;
        else s->cold=1;
        return;
    }
    if (r->actor==1) {
        /* B8 and B5 set intelligence 2, THEN reflex 4. A pre-existing
         * gameplay pose or the map-entry hero return cannot stand in. */
        if (s->kill || !r->reflex || r->to!=4 ||
            (s->body.behavior!=8 && s->body.behavior!=5)) return;
        if (actor!=s->hero[0] || r->family || r->model || count!=16 || r->from!=2 ||
            !oso_temple_party(0) ||
            !oso_temple_actor(&s->body,s->body.so,s->body.behavior,OSO_TEMPLE_ACTIVE) ||
            s->body.ai!=g_p_stIntelligence || g_ucNRule!=1 || g_ucIsInMacro ||
            ucIsInSchedule || !oso_temple_control(actor)) s->invalid=1;
        else s->returned=t;
        return;
    }
    if (r->reflex) return;
    if (!s->cold || s->written || !oso_temple_key(0) ||
        !(r->actor==23 ? oso_temple_body_edge(actor,r,count,t) :
                         oso_temple_ice_edge(actor,r,count,t))) s->invalid=1;
}

void oso_temple_fight_bit(void *caller,void *target,void *next,
                          unsigned long before,unsigned long after)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned long t;
    if (!s->body.so || (target!=s->body.so && caller!=s->ice.so) ||
        !(t=oso_temple_frame())) return;
    if (target!=s->body.so || !s->start || !oso_temple_playing() || !oso_temple_key(0) ||
        !oso_temple_actor(&s->body,target,s->body.behavior,OSO_TEMPLE_ACTIVE) ||
        after!=s->body.standard->ulCustomBits || (before^after)!=OSO_TEMPLE_CONTACT) {
        s->invalid=1;
        return;
    }
    if (after&OSO_TEMPLE_CONTACT) {
        if (s->contact || (s->body.behavior!=3 && s->body.behavior!=4) ||
            s->ice.behavior!=1 || !oso_temple_actor(&s->ice,caller,1,OSO_TEMPLE_ACTIVE) ||
            !oso_temple_site(&s->ice,1,next,11)) s->invalid=1;
        else s->contact=t;
    } else {
        if (caller!=target || !s->contact || s->cleared || s->body.behavior!=2 ||
            s->ice.behavior!=3 || !oso_temple_actor(&s->ice,s->ice.so,3,OSO_TEMPLE_OFF) ||
            !oso_temple_site(&s->body,2,next,43)) s->invalid=1;
        else s->cleared=1;
    }
}

void oso_temple_fight_before(void *caller,void *next,void *mind,unsigned array,
                             unsigned long index,int state)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned long t;
    if (array!=42 || index!=1157 || !(t=oso_temple_frame())) return;
    if (!s->cold || !s->cleared || s->body.behavior!=5 || s->returned!=t ||
        state!=1 || mind!=s->world_mind || s->writing || s->written ||
        !oso_temple_playing() || !oso_temple_actor(&s->body,caller,5,OSO_TEMPLE_ACTIVE) ||
        !oso_temple_site(&s->body,1,next,42) || !oso_temple_word(&s->word) ||
        (s->word&OSO_TEMPLE_KEY)) s->invalid=1;
    else s->writing=1;
}

void oso_temple_fight_written(void *caller,void *next,int success)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned word;
    if (!s->writing || !oso_temple_frame()) return;
    s->writing=0;
    if (!success || !oso_temple_actor(&s->body,caller,5,OSO_TEMPLE_ACTIVE) ||
        !oso_temple_site(&s->body,1,next,42) ||
        !oso_temple_word(&word) || word!=(s->word|OSO_TEMPLE_KEY)) s->invalid=1;
    else s->written=1;
}

void oso_temple_fight_killed(void *caller,void *next,void *object)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned long t;
    if (!s->body.so || object!=s->body.object || !(t=oso_temple_frame())) return;
    if (!s->written || s->kill || s->returned!=t || !oso_temple_key(1) ||
        !oso_temple_actor(&s->body,caller,5,OSO_TEMPLE_KILLED) ||
        !oso_temple_site(&s->body,1,next,44))
        s->invalid=1;
    else s->kill=t;
}

void oso_temple_fight_sample(unsigned long tick,unsigned seat,unsigned long generation,
                            unsigned long seq)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned i=seat-1;
    if (!s->kill || i>=4 || !(s->survivors&(1u<<i)) || !oso_temple_frame()) return;
    if (s->samples!=tick) {
        s->samples=tick;
        memset(s->sequence,0,sizeof s->sequence);
    }
    if (generation!=s->generation[i]) {
        s->controlled=0;
        s->generation[i]=generation;
    }
    s->sequence[i]=generation ? seq : 0;
}

void oso_temple_fight_snapshot(unsigned long tick,int truncated,int boss,int ice)
{
    OsoTempleFight *s=&oso_temple_fight;
    if (!oso_temple_frame()) return;
    if (!tick || s->snapshot || truncated ||
        (s->body.so && (boss&0x17)!=(s->kill ? OSO_TEMPLE_KILLED : OSO_TEMPLE_ACTIVE)) ||
        (s->ice.so && (ice&0x17)!=(s->cleared ? OSO_TEMPLE_OFF : OSO_TEMPLE_ACTIVE)))
        s->invalid=1;
    s->snapshot=tick;
}

/* All surviving original seats must simultaneously have native gameplay
 * control on consecutive post-kill frames and each supply a newer applied
 * input in that interval. Re-reading one held input cannot finish. */
static int oso_temple_stable(unsigned long tick)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned i;
    if (!oso_temple_playing() || s->samples!=tick) return 0;
    for (i=0;i<4;++i) if (s->survivors&(1u<<i))
        if (!s->sequence[i] || !oso_temple_control(s->hero[i])) return 0;
    if (s->controlled!=s->survivors) {
        s->controlled=s->survivors;
        s->advanced=0;
        memcpy(s->baseline,s->sequence,sizeof s->baseline);
    } else {
        for (i=0;i<4;++i) if (s->sequence[i]>s->baseline[i]) s->advanced|=1u<<i;
    }
    return 1;
}

void oso_temple_fight_flush(unsigned long tick,unsigned long skipped)
{
    OsoTempleFight *s=&oso_temple_fight;
    unsigned long t=oso_temple_frame();
    if (!t) return;
    if (!tick || tick!=s->snapshot || (s->tick && tick!=s->tick+1) || skipped ||
        s->writing || s->written!=!!s->kill || !oso_temple_key(s->written) ||
        (s->body.so && (!oso_temple_party(0) ||
            !oso_temple_actor(&s->body,s->body.so,s->body.behavior,
                              s->kill ? OSO_TEMPLE_KILLED : OSO_TEMPLE_ACTIVE) ||
            !!(s->body.standard->ulCustomBits&OSO_TEMPLE_CONTACT)!=!!(s->contact && !s->cleared))) ||
        (s->ice.so && !oso_temple_actor(&s->ice,s->ice.so,s->ice.behavior,
                                        s->cleared ? OSO_TEMPLE_OFF : OSO_TEMPLE_ACTIVE)) ||
        (s->contact && s->ice.behavior==1)) {
        s->invalid=1;
        return;
    }
    s->snapshot=0;
    s->frame=t;
    s->tick=tick;
    if (s->start==t) oso_temple_trace("BEGIN");
    if (s->contact==t) oso_temple_trace("CONTACT");
    if (s->kill==t) {
        oso_temple_trace("KEY");
        oso_temple_trace("DEACTIVATED");
    }
    if (!s->kill || t<=s->kill) return;
    if (!oso_temple_stable(tick)) s->controlled=0;
    else if ((s->advanced&s->survivors)==s->survivors) {
        s->finish=t;
        oso_temple_trace("END");
    }
}
#endif

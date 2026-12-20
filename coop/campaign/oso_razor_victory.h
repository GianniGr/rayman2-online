/* Passive Rhop_10 observer. Include ONCE in GameEng.c's oso_director.h,
 * after the raw hierarchy helpers in oso_razor_intermission.h, in regression
 * builds. No optional trace/watch, director dispatch, save or AI mutation.
 *
 * Coordinator contract (declare extern for the non-static callbacks):
 * - oso_razor_begin() immediately after oso_visit_started=1; reset() in
 *   oso_director_reset. oso_razor_edge(actor,&edge,count) alongside the
 *   guardian hook, before rule dispatch. count = actual AI table length.
 * - AI/Procedur.c: after actual SetHitPoints / SetHitPointsMax, call
 *   oso_razor_set(caller,target,0/1,ucValue); after unguarded activation
 *   oso_razor_activate(caller,target). Both arguments are superobjects.
 * - oso_combat_begin: just before return oso_damage_token (after the
 *   oso_rhop_damage owner check), oso_razor_sub(source,target,subtract,
 *   value,owner). In oso_combat_sample, inside successful observe, call
 *   oso_razor_hit(so,&e,evidence) irrespective of logging. Never feed an
 *   attempted write, inferred HP delta, kill log or scale rebase as a hit.
 * - AI/ActMain.c: oso_razor_wait(p_SuperObjPerso,lTimer) at FrozenWait
 *   init, before adding current time. AI/Procedur.c: oso_razor_request(
 *   caller,autosave,literal) alongside oso_note_map_caller AFTER the actual
 *   AskToChangeLevel; literal is the already evaluated string or NULL.
 * - regress.c: oso_razor_pair(tick,oso_skip_pressed) at the successful
 *   WORLD flush in oso_campaign_step, before early wipe/finale returns.
 *   In oso_campaign_publish AFTER transition.txt promotion, before EXIT:
 *   (void)oso_razor_exit(oso_last_campaign_tick,target,oso_forced_exit,
 *                        oso_reviewed_exit(target),oso_skip_pressed).
 *   Never condition map change, normal ending playback or saves on success.
 *
 * Supervisor: remove razor-victory.{txt,tmp} before launching; generate a
 * fresh, single-use OSO_RAZOR_NONCE (32 lowercase hex) for this engine.
 * No nonce = disabled. After successful process exit, require same nonce,
 * paired route.first / last_state / last_world, group-zero exit-proof and
 * transition, no wipe/forced transfer. Only net.host.story_departure may
 * consume this as evidence for an otherwise eligible Story handoff.
 *
 * OSO_DIR/razor-victory.txt: exactly one ASCII line, single spaces, LF:
 * OSRV1 <nonce> Rhop_10 End_10 <first> <exit> <start> <third> <arena> <cap>
 * <life> <falls> <contacts> <branch> <before> <terminal> <activate>
 * <controller> <play> <token> <flash> <wait> <request>\n
 * Canonical unsigned decimal u32. first/exit global, all other times local
 * (request == exit-first+1). start=20->17, third=third verified two-point
 * hit, arena=18/24 reset. falls/contacts count arena TWO only. The token is
 * the published outro, not an encounter release or credits authorization.
 */
#ifndef OSO_RAZOR_VICTORY_H
#define OSO_RAZOR_VICTORY_H

/* A nonce visit never reads the diagnostic file or its logging state. */
enum {
    RV_IDLE, RV_THIRD, RV_R3, RV_R2, RV_CALL24, RV_I24, RV_WAIT, RV_GATE,
    RV_GATE_OFF, RV_START_CALL, RV_START, RV_SPEAKER, RV_PLAY_CALL, RV_PLAY,
    RV_OFF, RV_DIALOGUE, RV_FINISH_CALL, RV_FINISH, RV_CLOSING, RV_CLEAN,
    RV_SETTLED, RV_ON, RV_KILL, RV_RESTORED, RV_CALL6, RV_I6, RV_SET, RV_MAX,
    RV_I8, RV_READY
};
typedef struct {
    void *so,*object,*st,*mind,*memory,*buffer,*descriptor;
    void *ai[2],*table[2],*base[2];
} OsoRazorPin;
typedef struct {
    OsoRazorPin pin[4];
    HIE_tdstSuperObject *inactive;
    unsigned long owners[4],off,finish,wait30,wait10,on,scene;
    uint64_t lease[4];
    unsigned state,gate,flags,cleared,forced,before,after,sector,away;
    unsigned plan,advance,page,dialogue,lines,mailbox,site;
} OsoRazorC2;
typedef struct {
    OsoRazorC2 c2;
    void *root, *body, *intro, *controller, *flash;
    char nonce[33];
    unsigned long first, paired, intro_token, handoff, hero, start, pursuit;
    unsigned long last_hit, third, change, arena, ready, life;
    unsigned long terminal, activate, control, play, token, flash_at, wait, request;
    unsigned long wait_time, pending, setter, outro_off;
    unsigned long outro_call, outro_seen;
    void *outro_target;
    unsigned outro_flags;
    unsigned behavior, hp, cap, hits, falls, contacts, branch, before, amount, owner;
    int intro_playing, entered, invalid;
} OsoRazorVictory;
static OsoRazorVictory oso_razor;

/* Compare pins only with freshly walked or live callback objects. Never
 * resolve a saved pointer or follow an actor reference read from DSG. */
static int oso_rv_pin(int i,HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,int bind)
{
    static const unsigned counts[4][2]={{25,4},{3,1},{9,0},{0,3}};
    OsoRazorPin key={0},*saved;
    AI_tdstMind *m;
    AI_tdstDsgMem *mem;
    unsigned j;
    if (i<0 || i>=4 || !so || !st || st->h_SuperObject!=so ||
        oso_ri_id(st)!=oso_ri_profile[i].id || st->otObjectFamilyType!=oso_ri_profile[i].family ||
        st->otObjectModelType!=oso_ri_profile[i].model || !(m=oso_ri_mind(so)) ||
        !(mem=m->p_stDsgMem) || !mem->p_p_stDsgVar || !*mem->p_p_stDsgVar ||
        !mem->p_cDsgMemBuffer) return 0;
    key.so=so; key.object=HIE_fn_hGetSuperObjectObject(so); key.st=st; key.mind=m;
    key.memory=mem; key.buffer=mem->p_cDsgMemBuffer; key.descriptor=*mem->p_p_stDsgVar;
    for (j=0;j<2;j++) {
        AI_tdstIntelligence *ai=j ? m->p_stReflex : m->p_stIntelligence;
        AI_tdstScriptAI *table;
        if (!counts[i][j]) { if (ai) return 0; continue; }
        if (!ai || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
            table->ulNbComport!=counts[i][j] || !table->p_stComport) return 0;
        key.ai[j]=ai; key.table[j]=table; key.base[j]=table->p_stComport;
    }
    saved=oso_razor.c2.pin+i;
    if (bind) *saved=key;
    return !memcmp(saved,&key,sizeof key);
}

static int oso_rv_scan(OsoRiSeen *s,int bind)
{
    unsigned budget=8192;
    int i;
    memset(s,0,OSRI_N*sizeof *s);
    if (!oso_ri_walk(gp_stDynamicWorld,1,1,&budget,s) ||
        !oso_ri_walk(gp_stInactiveDynamicWorld,2,1,&budget,s)) return 0;
    for (i=0;i<4;i++) {
        if (s[i].matches!=1 || s[i].depth!=1 || !oso_rv_pin(i,s[i].so,s[i].st,bind)) return 0;
        s[i].same=1;
        s[i].mind=oso_ri_mind(s[i].so);
    }
    return 1;
}

static void oso_razor_reset(void)
{
    memset(&oso_razor,0,sizeof oso_razor);
}

static void oso_razor_begin(void)
{
    OsoRiSeen seen[OSRI_N];
    OsoRazorVictory *r=&oso_razor;
    const char *nonce, *expected;
    int i;
    oso_razor_reset();
    if (strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || !oso_director_host() ||
        !oso_visit_started || g_stEngineStructure.stEngineTimer.ulTrameNumber!=1 ||
        !gp_stDynamicWorld || !gp_stInactiveDynamicWorld ||
        gp_stDynamicWorld==gp_stInactiveDynamicWorld) return;
    nonce=getenv("OSO_RAZOR_NONCE");
    expected=getenv("OSO_EXPECT_MAP");
    if (!expected || !oso_director_map_equal(expected,"Rhop_10") ||
        !nonce || strlen(nonce)!=32 || strspn(nonce,"0123456789abcdef")!=32 ||
        getenv("OSO_TEST_LEVEL_NEXT")) return;
    /* No reviewed Rhop encounter rule yet. Exclude even a dormant private
       pursuit lock; do not make group 9001 into an ending permission. */
    for (i=0;i<oso_count;++i)
        if (oso_director_map_equal(oso_rules[i].level,"Rhop_10")) return;
    memcpy(r->nonce,nonce,sizeof r->nonce);
    r->root=gp_stDynamicWorld;
    r->c2.inactive=gp_stInactiveDynamicWorld;
    if (!oso_rv_scan(seen,1)) r->invalid=1;
}

/* All interpreter callbacks precede their own published frame. No stale
 * pointers are followed on teardown, world replacement or frame rewind. */
static unsigned long oso_razor_frame(void)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    if (!r->root || r->invalid) return 0;
    if (!t || t!=r->paired+1 || gp_stDynamicWorld!=r->root ||
        gp_stInactiveDynamicWorld!=r->c2.inactive || !oso_visit_started ||
        oso_seat() || strcmp(g_stEngineStructure.szLevelName,"Rhop_10") ||
        oso_outer || oso_final_group || oso_stage!=OSO_ENCOUNTER_IDLE ||
        oso_life_wiped() || oso_encounter_waiting() || oso_reconnecting() ||
        oso_party_paused() || GAM_g_bInGameMenu) {
        r->invalid=1;
        return 0;
    }
    return t;
}

static int oso_razor_actor(void *actor,long id,long family,long model)
{
    MS_tdxHandleToStandardGame s=actor ? oso_std((HIE_tdstSuperObject *)actor) : NULL;
    return s && s->otObjectPersonalType==id-1 && s->otObjectFamilyType==family &&
           s->otObjectModelType==model && !(s->ucMiscFlags&GAM_C_Always);
}

/* Scaling runs before AI. Allow projection of the two new native pools,
 * never count that as damage, never interpolate through a later tier swap. */
static int oso_razor_pool(MS_tdxHandleToStandardGame s)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned max=s->ucHitPointsMax;
    if (!(s->ucMiscFlags&GAM_C_Active) || (s->ucMiscFlags&GAM_C_DesactivateAtAll)) return 0;
    if (max!=r->cap && !r->hits && r->cap==24 && r->paired==r->start &&
        (max==36 || max==48 || max==60))
        r->hp=r->cap=max;
    if (r->arena && r->paired==r->arena && !r->falls && !r->contacts &&
        r->hp==18 && max==r->cap)
        r->hp=3*r->cap/4;
    return s->ucHitPoints==r->hp && (max==r->cap ||
           (max==24 && r->hp==18 && r->arena==r->paired+1));
}

void oso_razor_set(void *caller,void *target,int maximum,unsigned value)
{
    OsoRazorVictory *r=&oso_razor;
    MS_tdxHandleToStandardGame s;
    unsigned long t;
    if (!r->body || target!=r->body || !(t=oso_razor_frame())) return;
    s=oso_std((HIE_tdstSuperObject *)target);
    if (caller!=target || !oso_razor_actor(target,20,16,19) || oso_cut || r->arena ||
        !r->handoff || r->hero!=r->handoff || t<=r->handoff ||
        (r->change ? r->behavior!=6 || t-r->change>2 ||
         r->c2.state!=(maximum ? RV_MAX : RV_SET) : r->behavior!=20 || r->cap)) {
        r->invalid=1;
    } else if (!maximum) {
        if (r->setter || value!=(r->change ? 18u : 24u) || s->ucHitPoints!=value)
            r->invalid=1;
        r->setter=t;
    } else {
        if (r->setter!=t || value!=24 || s->ucHitPointsMax!=24 ||
            s->ucHitPoints!=(r->change ? 18u : 24u)) r->invalid=1;
        r->setter=0;
        r->hp=s->ucHitPoints;
        if (r->change) r->arena=t;
        else r->cap=24;
    }
}

static int oso_razor_first(unsigned long phase)
{
    return phase==2 || phase==4 || phase==13 || phase==18 || phase==19;
}

/* Owner comes from the direct contact or the linked bomb return, both
 * lease-checked. Require the post-operation COMBAT result as well. */
void oso_razor_sub(void *caller,void *target,int subtract,unsigned value,int owner)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t;
    unsigned phase;
    if (!r->body || target!=r->body || !(t=oso_razor_frame())) return;
    phase=oso_rhop_phase(target);
    if (caller!=target || !subtract || !r->pursuit || r->pending || t<=r->last_hit ||
        !phase || phase!=r->behavior || !r->hp || oso_cut || r->terminal ||
        !oso_director_host() || !oso_razor_pool(oso_std((HIE_tdstSuperObject *)target)) ||
        (!r->arena ? r->hits>=3 || !oso_razor_first(phase) || value!=2 :
         !r->ready || r->c2.state!=RV_READY || t<=r->ready || (phase==9 ? value!=2 :
         phase!=15 || value!=1 || !oso_reflex(target,4))) ||
        (phase==9 ? owner!=0 || !oso_campaign_survivors() :
         owner<1 || owner>4 || !(oso_campaign_live(1)&(1u<<(owner-1))) ||
         !oso_owner_id((unsigned)owner-1))) {
        r->invalid=1;
        return;
    }
    r->pending=t;
    r->amount=value;
    r->owner=(unsigned)owner;
}

void oso_razor_hit(void *target,const OsoCombatEvent *e,unsigned cause)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t;
    unsigned loss;
    MS_tdxHandleToStandardGame s;
    if (!r->body || target!=r->body || !(t=oso_razor_frame())) return;
    loss=r->amount<r->hp ? r->amount : r->hp;
    s=oso_std((HIE_tdstSuperObject *)target);
    if (!e || r->pending!=t || !r->c2.site || !loss || !e->life || (r->life && e->life!=r->life) ||
        !oso_razor_actor(target,20,16,19) || e->before!=r->hp || e->damage!=loss ||
        e->after!=r->hp-loss || e->defeated!=(unsigned)!e->after ||
        e->owner!=r->owner || cause!=(unsigned)(r->owner ? OSO_CAUSE_GENERATOR : OSO_CAUSE_UNKNOWN) ||
        s->ucHitPoints!=e->after || s->ucHitPointsMax!=r->cap) {
        r->invalid=1;
        return;
    }
    r->pending=0;
    r->c2.site=0;
    r->life=e->life;
    r->last_hit=t;
    r->hp=e->after;
    if (!r->arena) {
        if (++r->hits==3) { r->third=t; r->c2.state=RV_THIRD; }
    } else if (r->owner) ++r->contacts;
    else ++r->falls;
    if (!e->after) {
        r->branch=r->behavior;
        r->before=e->before;
    }
}

/* Match the live rule, advanced cursor, opcode and (when present) DSG
 * operand. A numeric cursor from a macro, schedule or foreign rule fails. */
static int oso_rv_site(AI_tdstMind *m,int behavior,unsigned rule,void *next,
                       unsigned cursor,unsigned type,long opcode,long link)
{
    AI_tdstIntelligence *ai=behavior<0 ? m->p_stReflex : m->p_stIntelligence;
    AI_tdstNodeInterpret *n;
    unsigned long count;
    unsigned width=(type==3 || (type==4 && (opcode==0 || opcode==5 || opcode==6))) ? 3 : 2;
    if (!ai || ai!=g_p_stIntelligence || g_ucNRule!=rule || ucIsInSchedule || g_ucIsInMacro ||
        oso_ri_phase(ai,&count)!=(unsigned long)(behavior<0 ? -behavior : behavior) ||
        oso_ri_next(ai,rule,next)!=(long)cursor) return 0;
    n=(AI_tdstNodeInterpret *)next-width;
    return n->eType==type && n->uParam.lValue==opcode &&
           (link<0 || (n[1].eType==11 && n[1].uParam.lValue==link));
}

static unsigned oso_rv_return_cursor(unsigned phase)
{
    return phase==4 ? 118 : phase==13 ? 117 : 107;
}

static void oso_razor_native(const char *op,void *caller,void *target,void *next,int before,long arg)
{
    OsoRazorVictory *r=&oso_razor;
    OsoRazorC2 *c=&r->c2;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *m=NULL;
    unsigned long t;
    unsigned after,bit;
    int i,j=-1,on;
    if (!r->root || r->invalid || !op || !target) return;
    st=oso_std(target);
    i=oso_ri_slot(st);
    /* I12r1 keeps calling P84 until E1501 hides the defeated shell.
     * Only the first dispatch may change flags. Corroborate every call
     * here, before the independent post-action callback consumes it. */
    if (i==OSRI_OUTRO && caller==r->body && caller && !strcmp(op,"ACTIVATE")) {
        if (!(t=oso_razor_frame())) return;
        if (!r->terminal || r->behavior!=12 || r->hp || r->outro_call ||
            r->flash || r->outro_off || arg!=1 || before<0 ||
            !oso_rv_pin(OSRI_SHELL,caller,oso_std(caller),0) ||
            !(m=oso_ri_mind(caller)) || !oso_rv_site(m,12,1,next,21,4,84,-1) ||
            (st->ucMiscFlags&7)!=6) goto bad;
        if (!r->activate) {
            if ((before&7) || st->ucMiscFlags!=(unsigned)(before|6)) goto bad;
            r->outro_flags=st->ucMiscFlags;
        } else if (target!=r->controller || t!=r->outro_seen+1 ||
                   r->control!=r->activate || before!=(int)r->outro_flags ||
                   st->ucMiscFlags!=r->outro_flags ||
                   !(t==r->activate+1 ? !r->play :
                     t==r->activate+2 && r->play==t-1 && r->token &&
                     oso_movie_actor==55 && oso_scene_id()==r->token && oso_cut==r->token))
            goto bad;
        r->outro_target=target;
        r->outro_call=t;
        return;
    }
    if (i<0 || i>=4 || !(t=oso_razor_frame())) return;
    if (!oso_rv_pin(i,target,st,0)) goto bad;
    if (!strcmp(op,"INIT") || !strcmp(op,"RETIRED")) goto bad;
    if (!r->start) return; /* C1 also toggles the shell, before its first pool. */
    after=st->ucMiscFlags;
    bit=1u<<i;
    if (caller) {
        MS_tdxHandleToStandardGame src=oso_std(caller);
        j=oso_ri_slot(src);
        if (j>=0 && j<4) {
            if (!oso_rv_pin(j,caller,src,0)) goto bad;
            m=oso_ri_mind(caller);
        }
    }
#define RV_SITE(b,q,k,ty,id,link) (m && oso_rv_site(m,b,q,next,k,ty,id,link))
    if (!strcmp(op,"KILL_CALL") || !strcmp(op,"KILLED")) {
        if (i!=OSRI_CONTROLLER || t!=c->on) goto bad;
        if (c->state==RV_ON && !strcmp(op,"KILL_CALL") && caller==target && arg==139 &&
            RV_SITE(2,6,22,4,139,-1)) c->state=RV_KILL;
        else if (c->state==RV_KILL && !strcmp(op,"KILLED") && !caller && arg==3 &&
                 (after&7)==3) c->state=RV_RESTORED;
        else goto bad;
        return;
    }
    if (i==OSRI_SHELL && (!strcmp(op,"SUB") || !strcmp(op,"SUBGET"))) {
        if (caller!=target || r->pending!=t || c->site || arg!=(long)r->amount) goto bad;
        if (!r->arena) {
            if (strcmp(op,"SUB") || !RV_SITE((int)r->behavior,r->behavior==18 ? 3u : 1u,
                oso_rv_return_cursor(r->behavior),4,5,-1)) goto bad;
        } else if (strcmp(op,"SUBGET") ||
                   !RV_SITE(r->owner ? -4 : 9,1,r->owner ? 100u : 128u,3,45,-1)) goto bad;
        c->site=1;
        return;
    }
    if (i==OSRI_SHELL && (!strcmp(op,"SET") || !strcmp(op,"MAX"))) {
        if (caller!=target) goto bad;
        if (c->state==RV_I6 && !strcmp(op,"SET") && arg==18 && RV_SITE(6,1,36,4,0,-1) &&
            st->ucHitPoints==18 && st->ucHitPointsMax==r->cap) c->state=RV_SET;
        else if (c->state==RV_SET && !strcmp(op,"MAX") && arg==24 &&
                 RV_SITE(6,1,39,4,6,-1)) c->state=RV_MAX;
        else goto bad;
        return;
    }
    if (i==OSRI_SHELL && !strcmp(op,"WAIT") && r->behavior==24) {
        if (caller!=target || c->state!=RV_I24 || arg!=100 || !RV_SITE(24,1,19,5,0,-1)) goto bad;
        c->state=RV_WAIT;
        return;
    }
    if (i==OSRI_CONTROLLER && !strcmp(op,"WAIT")) {
        if (caller!=target || c->state!=RV_SETTLED || oso_ri_signal(m)!=104) goto bad;
        if (!c->wait30 && t>c->finish && arg==30 && RV_SITE(2,1,46,5,0,-1)) c->wait30=t;
        else if (c->wait30 && !c->wait10 && t>c->wait30 && arg==10 &&
                 RV_SITE(2,1,50,5,0,-1)) c->wait10=t;
        else goto bad;
        return;
    }
    if (i==OSRI_SPEAKER && j==OSRI_CONTROLLER && !strcmp(op,"MAX")) {
        static const unsigned pages[]={1,4,7,11,18,19};
        if (c->state!=RV_DIALOGUE || !RV_SITE(4,3,396,4,6,5) ||
            (arg!=120 && arg!=130) || oso_ri_signal(m)!=arg || st->ucHitPointsMax!=arg) goto bad;
        if (arg==120) {
            if (c->mailbox || c->dialogue || c->lines>=6 || c->plan!=pages[c->lines]) goto bad;
            c->mailbox=1;
        }
        return;
    }
    if (!strcmp(op,"CHANGE_CALL") && (i==OSRI_CONTROLLER ||
        (i==OSRI_SHELL && r->third && !r->ready))) {
        if (caller!=target || arg!=69) goto bad;
        if (i==OSRI_SHELL) {
            if (c->state==RV_R2 && RV_SITE((int)r->behavior,r->behavior==18 ? 3u : 1u,
                oso_rv_return_cursor(r->behavior)+16,4,69,-1)) c->state=RV_CALL24;
            else if (c->state==RV_RESTORED && c->on<t &&
                     RV_SITE(24,1,21,4,69,-1)) c->state=RV_CALL6;
            else goto bad;
        } else if (c->state==RV_GATE_OFF && RV_SITE(1,4,25,4,69,-1)) c->state=RV_START_CALL;
        else if (c->state==RV_SPEAKER && RV_SITE(6,1,159,4,69,-1)) c->state=RV_PLAY_CALL;
        else if (c->state==RV_DIALOGUE && c->cleared && !c->away && c->plan==22 && c->lines==6 &&
                 !c->advance && c->page==11 && RV_SITE(4,3,940,4,69,-1) &&
                 oso_ri_signal(m)==104 &&
                 oso_ri_value(i,m,110,eDsgVarType_Integer,2608)==1) c->state=RV_FINISH_CALL;
        else goto bad;
        return;
    }
    if (i==OSRI_SHELL && c->off && !c->on) {
        if (st->ucHitPoints!=r->hp || st->ucHitPointsMax!=r->cap) goto bad;
        if (!strcmp(op,"CLEAR") && !c->cleared && !caller && after==c->flags &&
            before==(int)after) { c->cleared=1; return; }
        if (strcmp(op,"FORCED_ON") && strcmp(op,"ACTIVATE")) goto bad;
    }
    if ((i==OSRI_CONTROLLER || i==OSRI_SPEAKER) && c->state==RV_DIALOGUE &&
        (!strcmp(op,"SECTOR_OFF") || (c->away && !strcmp(op,"INSERT")))) {
        if (caller || (c->sector&bit) || before!=(c->away ? 42 : 46) ||
            after!=(c->away ? 46u : 42u)) goto bad;
        c->sector|=bit;
        return;
    }
    if (!strcmp(op,"FORCED_ON") || !strcmp(op,"FORCED_OFF")) {
        on=!strcmp(op,"FORCED_ON");
        if (caller || c->forced || before<0 || (before&7)!=(on ? 0 : 6) ||
            after!=((unsigned)before^6u)) goto bad;
        c->forced=bit; c->before=(unsigned)before; c->after=after;
        return;
    }
    on=!strcmp(op,"ACTIVATE");
    if (!on && strcmp(op,"DEACTIVATE")) return;
    if (c->forced!=bit || (int)c->before!=before || after!=c->after || arg!=on ||
        (after&7)!=(on ? 6u : 0u)) goto bad;
    c->forced=0;
    if (i==OSRI_CONTROLLER && j==OSRI_GATE && c->gate && c->state==RV_WAIT &&
        on && RV_SITE(-2,1,5,4,84,-1)) c->state=RV_GATE;
    else if (i==OSRI_GATE && caller==target && c->state==RV_GATE && !on &&
             RV_SITE(-2,1,7,4,85,-1)) c->state=RV_GATE_OFF;
    else if (i==OSRI_SPEAKER && j==OSRI_CONTROLLER && c->state==RV_START && on &&
             RV_SITE(6,1,54,4,84,5)) c->state=RV_SPEAKER;
    else if (i==OSRI_SPEAKER && caller==target && c->state==RV_CLOSING && !on &&
             RV_SITE(-1,1,47,4,85,-1)) c->state=RV_CLEAN;
    else if (i==OSRI_SHELL && j==OSRI_OUTRO && !on) {
        /* 20094 E1501 uses the same OLD_THX opcode as C2, but hides a
         * defeated body. It cannot change any C2 state or restore HP. */
        const char *field;
        if (caller!=r->controller || target!=r->body || !r->terminal || !r->play ||
            r->outro_off || r->flash || r->behavior!=12 || c->state!=RV_READY ||
            r->hp || st->ucHitPoints || st->ucHitPointsMax!=r->cap ||
            !oso_cut || oso_movie_actor!=55 || oso_scene_id()!=oso_cut ||
            !oso_razor_actor(caller,55,15,39) || !(m=oso_ri_mind(caller)) ||
            !RV_SITE(4,3,891,4,85,44) || oso_ri_signal(m)!=1501 ||
            oso_ri_value(OSRI_CONTROLLER,m,83,eDsgVarType_0To255,4128)!=0 ||
            !(field=oso_ri_field(OSRI_CONTROLLER,m,44,eDsgVarType_Perso,2344,sizeof target)) ||
            memcmp(field,&target,sizeof target)) goto bad;
        r->outro_off=t;
    }
    else if (i==OSRI_SHELL && j==OSRI_CONTROLLER && r->behavior==24 &&
             st->ucHitPoints==r->hp && st->ucHitPointsMax==r->cap && r->hits==3 &&
             r->hp==r->cap-6 && before==(int)c->flags) {
        if (!on && c->state==RV_PLAY && RV_SITE(4,3,891,4,85,44) &&
            oso_ri_signal(m)==1501 && oso_ri_value(j,m,83,eDsgVarType_0To255,4128)==0) {
            c->state=RV_OFF; c->off=t;
        } else if (on && c->state==RV_SETTLED && c->wait10 && c->wait10<t && RV_SITE(2,3,6,4,84,44) &&
                   oso_ri_signal(m)==104) { c->state=RV_ON; c->on=t; }
        else goto bad;
        c->flags=after;
    } else goto bad;
#undef RV_SITE
    return;
bad:
    r->invalid=1;
}

static void oso_razor_edge(void *actor,const OsoRule *e,unsigned long count)
{
    OsoRazorVictory *r=&oso_razor;
    OsoRazorC2 *c=&r->c2;
    unsigned long t, a=e->from, b=e->to;
    if (!r->root || r->invalid || (e->actor!=18 && e->actor!=49 && e->actor!=51 &&
        e->actor!=20 && e->actor!=50 && e->actor!=55 &&
        e->actor!=61 && !(e->actor==1 && e->reflex && a==14 && b==4))) return;
    t=oso_razor_frame();
    if (!t) return;
    if (!actor || !oso_director_host() || strcmp(e->level,"Rhop_10") ||
        !oso_razor_actor(actor,e->actor,e->family,e->model)) { r->invalid=1; return; }
    if (e->actor==18 || e->actor==49 || e->actor==51) {
        int i=oso_ri_slot(oso_std(actor));
        if (!oso_rv_pin(i,actor,oso_std(actor),0)) r->invalid=1;
        else if (i==OSRI_GATE && t==1 && !c->gate && e->reflex && count==3 &&
                 a==1 && b==2) c->gate=1;
        else if (i==OSRI_CONTROLLER && !e->reflex && count==9) {
            if (c->state==RV_START_CALL && a==1 && b==6) c->state=RV_START;
            else if (c->state==RV_PLAY_CALL && a==6 && b==4) c->state=RV_PLAY;
            else if (c->state==RV_FINISH_CALL && a==4 && b==2) {
                c->state=RV_FINISH; c->finish=t;
            } else r->invalid=1;
        } else if (i==OSRI_SPEAKER && !e->reflex && count==3) {
            if (c->state==RV_OFF && a==1 && b==2) c->state=RV_DIALOGUE;
            else if (c->state==RV_DIALOGUE && a==2 && b==3 && !c->dialogue && c->mailbox) {
                c->mailbox=0; c->dialogue=1; ++c->lines;
            }
            else if (c->state==RV_DIALOGUE && a==3 && b==2 && c->dialogue) c->dialogue=0;
            else if (c->state==RV_FINISH && a==2 && b==1 && !c->dialogue) c->state=RV_CLOSING;
            else if (c->state==RV_CLEAN && a==1 && b==2) c->state=RV_SETTLED;
            else r->invalid=1;
        } else r->invalid=1;
        return;
    }
    if (e->actor==1) {
        if (!r->start && actor==g_stEngineStructure.g_hMainActor && !e->family &&
            !e->model && oso_reflex(actor,4)) r->hero=t;
        return;
    }
    if (e->actor==20) {
        if (e->family!=16 || e->model!=19 || !oso_boss_identity(actor) ||
            (r->body && r->body!=actor) || count!=(e->reflex ? 4u : 25u)) {
            r->invalid=1;
            return;
        }
        if (e->reflex) {
            if (!r->third || c->state==RV_READY) return;
            if (c->state==RV_THIRD && t==r->third && a==2 && b==3) c->state=RV_R3;
            else if (c->state==RV_R3 && a==3 && b==2) c->state=RV_R2;
            else if (c->state==RV_I8 && t==r->ready && a==2 && b==1) c->state=RV_READY;
            else r->invalid=1;
            return;
        }
        if (!r->body) {
            if (t!=1 || a!=1 || b!=20) r->invalid=1;
            r->body=actor;
        } else if (r->terminal || a!=r->behavior || !b || b>25) r->invalid=1;
        else if (!r->start) {
            if (a!=20 || b!=17 || !r->cap || r->setter || oso_cut ||
                !oso_campaign_live(1)) r->invalid=1;
            r->start=t;
        } else if (!r->pursuit) {
            if (a!=17 || b!=2 || t<=r->start) r->invalid=1;
            r->pursuit=t;
        } else if (b==24) {
            if (!oso_razor_first(a) || !r->third || r->entered || c->state!=RV_CALL24) r->invalid=1;
            c->state=RV_I24;
            r->entered=1;
        } else if (a==24 || b==6) {
            if (!r->entered || r->change || a!=24 || b!=6 || c->state!=RV_CALL6) r->invalid=1;
            c->state=RV_I6;
            r->change=t;
        } else if (a==6) {
            if (!r->arena || b!=8 || r->ready || c->state!=RV_MAX || t!=r->arena+1) r->invalid=1;
            c->state=RV_I8;
            r->ready=t;
        } else if (r->third && !r->ready) {
            r->invalid=1;
        } else if (b==12) {
            if (!r->ready || r->hp || r->last_hit!=t || r->branch!=a ||
                (a!=9 && a!=15) || !oso_campaign_survivors()) r->invalid=1;
            r->terminal=t;
        } else if (b==20 || (b==15 && (a!=9 || r->last_hit!=t || r->owner))) r->invalid=1;
        r->behavior=(unsigned)b;
        return;
    }
    if (e->reflex) { r->invalid=1; return; }
    if (e->actor==61) {
        if (e->family!=35 || e->model!=44 || count!=2 || a!=1 || b!=2 ||
            !r->play || !r->outro_off || r->flash) r->invalid=1;
        r->flash=actor;
        r->flash_at=t;
        return;
    }
    if (e->family!=15 || e->model!=39 || count!=9) { r->invalid=1; return; }
    if (e->actor==50) {
        if (!r->intro && a==1 && b==6) r->intro=actor;
        else if (actor!=r->intro || r->handoff) r->invalid=1;
        else if (!r->intro_playing && a==6 && b==4) r->intro_playing=1;
        else if (r->intro_token && a==4 && b==2) r->handoff=t;
        else r->invalid=1;
    } else if (actor!=r->controller || !r->activate) r->invalid=1;
    else if (!r->control && a==1 && b==6) r->control=t;
    else if (r->control && !r->play && a==6 && b==4) r->play=t;
    else r->invalid=1; /* #61 requests the map before plan 20103's E104. */
}

void oso_razor_activate(void *caller,void *target)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t;
    if (!r->body || caller!=r->body || !(t=oso_razor_frame())) return;
    if (r->outro_call!=t || target!=r->outro_target ||
        !oso_razor_actor(target,55,15,39) || !oso_razor_actor(caller,20,16,19)) {
        r->invalid=1;
        return;
    }
    r->outro_call=0;
    r->outro_seen=t;
    if (r->activate) return; /* Keep the first transition's OSRV1 time. */
    r->controller=target;
    r->activate=t;
}

void oso_razor_wait(void *actor,long duration)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t;
    if (!r->flash || actor!=r->flash || !(t=oso_razor_frame())) return;
    if (r->wait || duration!=500 || !oso_razor_actor(actor,61,35,44)) r->invalid=1;
    r->wait=t;
    r->wait_time=g_stEngineStructure.stEngineTimer.ulCurrentTimerCount;
}

void oso_razor_request(void *actor,int autosave,const char *literal)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t=oso_razor_frame();
    if (!t) return;
    if (r->request || actor!=r->flash || !oso_razor_actor(actor,61,35,44) ||
        !r->token || !r->wait || t<=r->wait ||
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount<r->wait_time ||
        g_stEngineStructure.stEngineTimer.ulCurrentTimerCount-r->wait_time<500ul ||
        !autosave || !literal || strcmp(literal,"end_10") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
        !oso_director_map_equal(g_stEngineStructure.szNextLevelName,"End_10"))
        r->invalid=1;
    r->request=t;
}

/* Observe only a matching unskipped movie. The observer never owns or
 * releases a lock; retain the zero-scene contract for legacy evidence. */
static int oso_rv_scene(OsoRazorVictory *r)
{
#ifdef OSO_RAZOR_MOVIE
    OsoRazorC2 *c=&r->c2;
    if (c->state>=RV_PLAY && c->state<=RV_SETTLED) {
        unsigned long token=OSO_RAZOR_MOVIE();
        if (c->state==RV_PLAY && token && token!=r->intro_token && !c->scene) c->scene=token;
        if (c->scene) return token==c->scene;
    }
#else
    (void)r;
#endif
    return !oso_cut && !oso_movie_actor && !oso_scene_id();
}

static int oso_rv_c2_pair(OsoRiSeen *s,unsigned long t)
{
    OsoRazorVictory *r=&oso_razor;
    OsoRazorC2 *c=&r->c2;
    OsoRiSeen *shell=s+OSRI_SHELL,*speaker=s+OSRI_SPEAKER,*movie=s+OSRI_CONTROLLER;
    const OsoCombatVictim *v;
    unsigned long count;
    unsigned i,state=c->state,flags=shell->st->ucMiscFlags;
    int off=c->off && !c->on;
    long signal,finish,index,page;
    if (shell->so!=r->body || shell->st->eInitFlagWhenDeadOrTaken!=2 ||
        oso_ri_phase(shell->mind->p_stIntelligence,&count)!=r->behavior || c->forced ||
        c->site || c->mailbox || !c->gate || !oso_rv_scene(r) ||
        oso_ri_value(OSRI_SHELL,shell->mind,34,eDsgVarType_0To255,350)!=(r->arena ? 0L : (long)r->hits))
        return 0;
    for (i=0;i<4;i++) {
        unsigned long owner=oso_owner_id(i);
        uint64_t lease=oso_actor_generation((int)i+1);
        if (t==r->start) { c->owners[i]=owner; c->lease[i]=lease; }
        if (c->owners[i]!=owner || c->lease[i]!=lease || !!owner!=!!lease) return 0;
    }
    if (off) {
        if (shell->root!=(c->cleared ? 2u : 1u) || flags!=c->flags || (flags&7) ||
            r->behavior!=24 || r->hp!=r->cap-6 || shell->st->ucHitPoints!=r->hp ||
            shell->st->ucHitPointsMax!=r->cap) return 0;
    } else {
        if (shell->root!=1 || (flags&7)!=6 || !oso_razor_pool(shell->st) ||
            (c->on==t && c->flags!=flags)) return 0;
        c->flags=flags;
    }
    if (t==r->start) return state==RV_IDLE;
    v=oso_ri_tracker(shell,t);
    if (!v || !v->life || (r->life && v->life!=r->life) || v->hp!=r->hp) return 0;
    r->life=v->life;
    if (!r->third) return state==RV_IDLE;
    if (oso_ri_link(s,OSRI_SHELL,44,2344)!=1 || oso_ri_link(s,OSRI_SPEAKER,5,104)!=1 ||
        oso_ri_value(OSRI_GATE,s[OSRI_GATE].mind,0,eDsgVarType_Boolean,4)!=(state<RV_WAIT) ||
        oso_ri_phase(shell->mind->p_stReflex,&count)!=(state==RV_R3 ? 3u : state==RV_READY ? 1u : 2u) ||
        movie->st->eInitFlagWhenDeadOrTaken!=3 || speaker->st->eInitFlagWhenDeadOrTaken!=2) return 0;
    if (state==RV_R3 || state==RV_R2 || state==RV_I24) return 1;
    if (state==RV_START) return movie->root==1 && (movie->st->ucMiscFlags&7)==6 &&
                               oso_ri_phase(movie->mind->p_stIntelligence,&count)==6;
    signal=oso_ri_signal(movie->mind);
    finish=oso_ri_value(OSRI_CONTROLLER,movie->mind,110,eDsgVarType_Integer,2608);
    index=oso_ri_value(OSRI_CONTROLLER,movie->mind,83,eDsgVarType_0To255,4128);
    page=oso_ri_value(OSRI_SPEAKER,speaker->mind,8,eDsgVarType_0To255,1025);
    if (state==RV_PLAY || state==RV_DIALOGUE) {
        if (c->sector || c->away) {
            if (state!=RV_DIALOGUE || c->sector!=((1u<<OSRI_CONTROLLER)|(1u<<OSRI_SPEAKER)) ||
                speaker->st->ucMiscFlags!=(c->away ? 46 : 42) ||
                movie->st->ucMiscFlags!=speaker->st->ucMiscFlags) return 0;
            c->away=!c->away;
            c->sector=0;
        }
        if (speaker->root!=(c->away ? 2u : 1u) || movie->root!=speaker->root ||
            (movie->st->ucMiscFlags&7)!=(c->away ? 2 : 6) ||
            (speaker->st->ucMiscFlags&7)!=(c->away ? 2 : 6) ||
            oso_ri_phase(movie->mind->p_stIntelligence,&count)!=4 ||
            oso_ri_phase(speaker->mind->p_stIntelligence,&count)!=
                (state==RV_PLAY ? 1u : c->dialogue ? 3u : 2u) ||
            signal<0 || signal==104 || (finish!=0 && finish!=2) ||
            (finish==2)!=(signal==110) || page<(long)c->page || page>(long)c->page+1 ||
            page>11 || oso_ri_value(OSRI_SPEAKER,speaker->mind,9,eDsgVarType_Boolean,1024)!=0)
            return 0;
        c->page=(unsigned)page;
        if (finish==2) {
            if (!off || c->plan>=22) return 0;
            if (!c->advance) c->advance=c->plan==19 ? 3 : 2;
            if (!--c->advance) ++c->plan;
        } else if (c->advance) return 0;
        return index==(long)c->plan;
    }
    return (state==RV_SETTLED || state==RV_RESTORED ||
            (state==RV_I6 && t-r->change<2) ||
            (state==RV_MAX && r->arena==t) || (state==RV_READY && r->ready==t)) &&
           (!c->on || c->on>c->finish) && !c->away && !c->sector &&
           signal==104 && finish==1 && index==22 && !page &&
           !(speaker->st->ucMiscFlags&7) && (movie->st->ucMiscFlags&7)==(c->on ? 3 : 6) &&
           oso_ri_phase(movie->mind->p_stIntelligence,&count)==2 &&
           oso_ri_phase(speaker->mind->p_stIntelligence,&count)==2;
}

/* Never dereference a remembered actor after it leaves the hierarchy. */
static int oso_razor_check_body(void)
{
    OsoRazorVictory *r=&oso_razor;
    OsoRiSeen seen[OSRI_N]={0},*s=seen+OSRI_SHELL;
    const OsoCombatVictim *v;
    unsigned budget=8192;
    if (!r->ready || r->ready==r->paired+1)
        return oso_rv_scan(seen,0) && oso_rv_c2_pair(seen,r->paired+1);
    if (!oso_ri_walk(gp_stDynamicWorld,1,1,&budget,seen) ||
        !oso_ri_walk(gp_stInactiveDynamicWorld,2,1,&budget,seen)) return 0;
    if (!s->matches) return r->terminal && r->terminal<=r->paired;
    if (s->matches!=1 || s->depth!=1 || s->so!=r->body ||
        !oso_rv_pin(OSRI_SHELL,s->so,s->st,0)) return 0;
    if (r->terminal && r->terminal<=r->paired) return !s->st->ucHitPoints;
    s->same=1;
    v=oso_ri_tracker(s,r->paired+1);
    return v && v->life==r->life && v->hp==r->hp && s->root==1 &&
           (s->st->ucMiscFlags&7)==6 && oso_razor_pool(s->st);
}

void oso_razor_pair(unsigned long tick,unsigned long skipped)
{
    OsoRazorVictory *r=&oso_razor;
    unsigned long t=oso_razor_frame();
    if (!t) return;
    if (t==1) r->first=tick;
    if (!tick || tick>=0xfffffffful || tick<r->first || tick-r->first!=t-1 ||
        skipped || r->pending || r->setter || r->outro_call || r->c2.forced || !r->body || oso_cut_group ||
        (r->request ? g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
         r->request!=t : !oso_director_host()) ||
        (r->start && (!oso_campaign_survivors() || !oso_razor_check_body() ||
                      (!r->hp && !r->terminal)))) {
        r->invalid=1;
        return;
    }
    if (r->intro_playing && !r->handoff) {
        if (oso_movie_actor!=50 || !oso_cut || oso_scene_id()!=oso_cut ||
            (r->intro_token && r->intro_token!=oso_cut)) r->invalid=1;
        r->intro_token=oso_cut;
    } else if (r->play==t) {
        if (oso_movie_actor!=55 || !oso_cut || oso_scene_id()!=oso_cut ||
            oso_cut==r->intro_token || oso_cut==r->c2.scene) r->invalid=1;
        r->token=oso_cut;
    } else if (oso_cut && !(r->c2.scene==oso_cut && oso_movie_actor==51 && !r->c2.on) &&
               (!r->token || oso_cut!=r->token || oso_movie_actor!=55))
        r->invalid=1;
    if (r->token && (oso_cut!=r->token || oso_scene_id()!=r->token || oso_movie_actor!=55))
        r->invalid=1;
    r->paired=t;
}

static int oso_razor_write(const char *dir,unsigned long tick)
{
    const OsoRazorVictory *r=&oso_razor;
    char tmp[4096], dst[4096];
    FILE *f;
    int ok;
    if (!dir || !*dir || strlen(dir)+sizeof("/razor-victory.txt")>sizeof dst) return 0;
    if (snprintf(tmp,sizeof tmp,"%s/razor-victory.tmp",dir)<0 ||
        snprintf(dst,sizeof dst,"%s/razor-victory.txt",dir)<0) return 0;
    f=fopen(tmp,"wbx");
    if (!f) return 0;
    ok=fprintf(f,"OSRV1 %s Rhop_10 End_10 %lu %lu %lu %lu %lu %u %lu %u %u %u %u"
                 " %lu %lu %lu %lu %lu %lu %lu %lu\n",
               r->nonce,r->first,tick,r->start,r->third,r->arena,r->cap,r->life,
               r->falls,r->contacts,r->branch,r->before,r->terminal,r->activate,
               r->control,r->play,r->token,r->flash_at,r->wait,r->request)>0 && !ferror(f);
    if (fclose(f)) ok=0;
#ifdef _WIN32
    if (ok && MoveFileExA(tmp,dst,MOVEFILE_WRITE_THROUGH)) return 1;
#else
    if (ok && !rename(tmp,dst)) return 1;
#endif
    remove(tmp);
    return 0;
}

int oso_razor_exit(unsigned long tick,const char *target,int forced,
                   unsigned long group,unsigned long skipped)
{
    OsoRazorVictory *r=&oso_razor;
    const char *nonce;
    if (!r->root || r->invalid) return 0;
    r->invalid=1; /* consume even on mismatched boundary or publication failure */
    nonce=getenv("OSO_RAZOR_NONCE");
    if (forced || skipped || group || !nonce || strcmp(nonce,r->nonce) ||
        r->c2.state!=RV_READY || !r->terminal || !r->falls || !r->token || !r->outro_off ||
        oso_movie_actor!=55 || oso_cut_group || oso_cut!=r->token || oso_scene_id()!=r->token ||
        gp_stInactiveDynamicWorld!=r->c2.inactive ||
        !r->request || r->request!=r->paired || tick<r->first ||
        tick-r->first!=r->request-1 || !target || !oso_director_map_equal(target,"End_10") ||
        !oso_director_map_equal(g_stEngineStructure.szNextLevelName,"End_10") ||
        strcmp(g_stEngineStructure.szLevelName,"Rhop_10") || oso_seat() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModeChangeLevel ||
        !oso_visit_started || gp_stDynamicWorld!=r->root || oso_outer || oso_final_group ||
        oso_stage!=OSO_ENCOUNTER_IDLE || oso_life_wiped() || !oso_campaign_survivors())
        return 0;
    return oso_razor_write(getenv("OSO_DIR"),tick);
}
#endif

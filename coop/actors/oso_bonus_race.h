/* Bonux (PC): include once in GameEng.c via oso_director.h, after
 * oso_comport_id. The engine's main character and the seat template are
 * deliberately different. Hooks (use extern declarations in earlier TUs):
 *
 * - Procedur.c, immediately AFTER SetMainActor stores g_hNextMainActor:
 *     oso_bonus_swap(p_SuperObjPerso);
 * - GameEng.c: oso_actor_tick(oso_bonus_template(hMainChar)); leave the
 *   hierarchy, camera and world position on the native hMainChar. Before
 *   oso_actor_enter return early for oso_bonus_stage(hCharacter).
 * - Director: oso_bonus_edge(actor,&edge) beside oso_recap_edge and
 *   oso_bonus_reset() at visit teardown (NOT on an in-place DeadLoop).
 *   Declare int oso_bonus_map_request(void *,const char *,int) before
 *   oso_allow_map_request, which precedes this header.
 * - Host, after successful seats_apply and applied-sample publication:
 *   oso_bonus_input() once per step.
 *   Cond.c: wrap the already evaluated PressedBut/JustPressedBut result in
 *   oso_bonus_button(p_SuperObjPerso,hHandle,0 or 1,*p_lValue).
 * - In the supervised Bonux branch of the map guard, BEFORE generic live
 *   tests, return oso_bonus_map_request(actor,literal,autosave). Pass the
 *   evaluated string operand and eProcedureId==eProc_ChangeMap. Retain the
 *   native save lock and change call. In oso_life_mark(NULL) only, when
 *   oso_dying is set by oso_life_notify, use:
 *     int replay=oso_bonus_replay(oso_dying);
 *     if (replay>=0) return !replay;
 *
 * The template/stage hooks also cover online clients. In the client view
 * the shared runner must not be placed at a parked guest's coordinates;
 * use oso_bonus_shared_runner() to bypass ordinary seat corrections after
 * input submission. No private copy of the race AI, no global Escape key.
 */
#ifndef OSO_BONUS_RACE_H
#define OSO_BONUS_RACE_H
#ifndef OSO_BONUS_RACE_TEST
#include "AI/DsgMem.h"
#include "IPT/IPT_Str.h"
#endif

enum { OSO_BONUS_MENU=4096u }; /* Q: unused by the two race scripts */
typedef struct {
    HIE_tdstSuperObject *world, *adult, *controller, *runner;
    unsigned long phase, frame, owner, connection;
    uint64_t lease;
    unsigned driver, held, pressed;
    int restarting, replay_only, confirmed, armed;
} OsoBonusRace;
static OsoBonusRace oso_bonus;

static void oso_bonus_reset(void)
{
    oso_bonus=(OsoBonusRace){0};
}

static int oso_bonus_level(void)
{
    return gp_stDynamicWorld && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           oso_director_map_equal(g_stEngineStructure.szLevelName,"Bonux") &&
           (oso_seat() ? oso_director_map_equal(oso_level(),"Bonux") : oso_director_host());
}

/* PC Bonux.sna 35d9644b85b14420...: StandardGame 0x7d1 and 0xd01.
 * The other babies (model 18), Spex (15) and Always slots cannot bind. */
static int oso_bonus_fixed(HIE_tdstSuperObject *so,long id,long family,long model)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && st->h_SuperObject==so && so->hGlobalMatrix &&
           st->otObjectPersonalType==id-1 && st->otObjectFamilyType==family &&
           st->otObjectModelType==model && !(st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll));
}

static AI_tdstMind *oso_bonus_mind(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

static unsigned long oso_bonus_rule(AI_tdstIntelligence *ai,unsigned count)
{
    AI_tdstScriptAI *table;
    unsigned long rule;
    return ai && ai->p_p_stScriptAI && (table=*ai->p_p_stScriptAI) &&
           table->ulNbComport==count && oso_comport_id(table,ai->p_stCurrentComport,&rule)
           ? rule : 0;
}

static int oso_bonus_cast(const OsoBonusRace *s)
{
    return s->world && s->world==gp_stDynamicWorld && oso_bonus_level() &&
           oso_bonus_fixed(s->adult,1,0,0) && oso_bonus_fixed(s->controller,12,2,11) &&
           oso_bonus_fixed(s->runner,13,10,12);
}

/* Behavior 1 sets reflex 3, parks Rayman, queues actor 13, then deactivates
 * Rayman. The engine commits the pointer on the NEXT simulation step. A
 * retail replay re-enters 1 with actor 13 already main. Never rebind seats
 * to that pointer, including after the native Always pool is emptied. */
void oso_bonus_swap(void *caller)
{
    OsoBonusRace *s=&oso_bonus;
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    OsoBonusRace next={0};
    AI_tdstMind *control,*race;
    char name[16];
    if (!oso_bonus_level()) return;
    next.world=gp_stDynamicWorld;
    next.adult=main;
    next.controller=caller;
    next.runner=g_stEngineStructure.g_hNextMainActor;
    if (s->world) {
        if (!s->restarting || !oso_bonus_cast(s) || s->controller!=caller ||
            s->runner!=next.runner || (main!=s->runner && main!=s->adult)) return;
        next.adult=s->adult;
        next.replay_only=s->replay_only;
    }
    if (!oso_bonus_cast(&next) || !(control=oso_bonus_mind(next.controller)) ||
        !(race=oso_bonus_mind(next.runner)) ||
        oso_bonus_rule(control->p_stIntelligence,14)!=1 ||
        oso_bonus_rule(control->p_stReflex,3)!=3 ||
        !oso_bonus_rule(race->p_stIntelligence,7) ||
        (oso_std(next.adult)->ulCustomBits&0x11a000ul)!=0x1a000ul) return;
    oso_type_label(name,11,1);
    if (!oso_director_map_equal(name,"Levelbonux")) return;
    oso_type_label(name,10,0);
    if (strcmp(name,"bebe_globox")) return;
    oso_type_label(name,12,1);
    if (strcmp(name,"MIC_Bebe_Bonux")) return;
    next.phase=1;
    *s=next;
}

void *oso_bonus_template(void *main)
{
    if (!main || main!=g_stEngineStructure.g_hMainActor || !oso_bonus_level() ||
        oso_bonus_fixed(main,1,0,0)) return main;
    /* A missed swap is not permission to clone the new main character. */
    return main==oso_bonus.runner && oso_bonus_cast(&oso_bonus) ? oso_bonus.adult : NULL;
}

int oso_bonus_shared_runner(void)
{
    return oso_bonus.runner && g_stEngineStructure.g_hMainActor==oso_bonus.runner &&
           oso_bonus_cast(&oso_bonus);
}

/* Hold the whole guest step: a Rayman AI should neither consume a racing
 * stroke nor fall into the scenery. Re-resolve the live seat every time. */
int oso_bonus_stage(void *actor)
{
    OsoBonusRace *s=&oso_bonus;
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st;
    if (!actor || !s->world || actor==s->adult || actor==s->runner || actor==s->controller ||
        !oso_bonus_cast(s) || so->hFatherDyn!=s->world ||
        (g_stEngineStructure.g_hMainActor!=s->runner &&
         !(g_stEngineStructure.g_hMainActor==s->adult &&
           g_stEngineStructure.g_hNextMainActor==s->runner))) return 0;
    for (int seat=1;seat<=4;++seat) if (actor==oso_player_actor(seat)) {
        st=oso_std(so);
        return oso_actor_generation(seat) && st && !st->otObjectFamilyType &&
               !st->otObjectModelType && st->otObjectPersonalType>=65536 &&
               (st->ucMiscFlags&GAM_C_Always) && !(st->ucMiscFlags&GAM_C_DesactivateAtAll);
    }
    return 0;
}

static int oso_bonus_ready(void)
{
    OsoBonusRace *s=&oso_bonus;
    const char *expected;
    MS_tdxHandleToStandardGame st;
    AI_tdstMind *mind;
    if (oso_seat() || !oso_visit_started || s->restarting || !oso_bonus_shared_runner() ||
        g_stEngineStructure.g_hNextMainActor || oso_cut || oso_outer || oso_entry_actor ||
        oso_final_group || oso_scene_active() || oso_stage==OSO_ENCOUNTER_DEFEATED ||
        oso_party_paused() || oso_reconnecting() || oso_life_wiped()) return 0;
    expected=getenv("OSO_EXPECT_MAP");
    if (!expected || !oso_director_map_equal(expected,"Bonux")) return 0;
    st=oso_std(s->adult);
    if ((st->ucMiscFlags&(GAM_C_Active|GAM_C_Activable)) ||
        (st->ulCustomBits&0x11a000ul)!=0x1a000ul) return 0;
    st=oso_std(s->runner);
    if (!(st->ucMiscFlags&GAM_C_Active) || !st->ucHitPoints ||
        st->ucHitPoints>st->ucHitPointsMax || !(oso_std(s->controller)->ucMiscFlags&GAM_C_Active))
        return 0;
    mind=oso_bonus_mind(s->controller);
    return mind && s->phase && oso_bonus_rule(mind->p_stIntelligence,14)==s->phase;
}

/* The parked adult need not be active, but HP, terminal behavior, roster,
 * pending deaths and ownership still apply. A reserved P1 blocks takeover. */
static int oso_bonus_candidate(unsigned seat,unsigned live)
{
    void *actor=oso_player_actor(seat);
    return (live&(1u<<(seat-1))) && oso_owner_id(seat-1) && oso_actor_generation(seat) &&
           (seat==1 ? actor==oso_bonus.adult : oso_bonus_stage(actor));
}

static unsigned oso_bonus_driver(void)
{
    unsigned live=oso_campaign_live(0),seat=oso_bonus.driver;
    if (oso_player_actor(1) || oso_owner_id(0)) return oso_bonus_candidate(1,live) ? 1 : 0;
    /* A later lower-numbered guest cannot interrupt a current driver's lap. */
    if (seat>1 && oso_bonus.owner==oso_owner_id(seat-1) &&
        oso_bonus.lease==oso_actor_generation(seat) && oso_bonus_candidate(seat,live)) return seat;
    for (seat=2;seat<=4;++seat) if (oso_bonus_candidate(seat,live)) return seat;
    return 0;
}

void oso_bonus_input(void)
{
    OsoBonusRace *s=&oso_bonus;
    unsigned driver,keys=0;
    if (!s->world) return;
    driver=oso_bonus_ready() ? oso_bonus_driver() : 0;
    s->frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    s->pressed=0;
    if (driver) {
        unsigned long owner=oso_owner_id(driver-1);
        uint64_t lease=oso_actor_generation(driver);
        unsigned long connection=oso_bonus_sample(driver,&keys);
        if (!connection || driver!=s->driver || owner!=s->owner ||
            lease!=s->lease || connection!=s->connection) s->armed=s->confirmed=0;
        if (s->armed) s->pressed=keys&~s->held;
        else if (connection && !(keys&(63u|OSO_BONUS_MENU))) s->armed=1;
        s->connection=connection;
        s->owner=owner;
        s->lease=lease;
        s->held=keys;
    } else s->armed=s->confirmed=0;
    s->driver=driver;
}

static int oso_bonus_current(void)
{
    OsoBonusRace *s=&oso_bonus;
    return s->driver && s->armed && s->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
           oso_bonus_ready() && s->driver==oso_bonus_driver() &&
           s->owner==oso_owner_id(s->driver-1) && s->lease==oso_actor_generation(s->driver);
}

/* Fix.sna Escape is the two-token KeyPressed(0x01), not merely an
 * unmapped input. Reflex 2 opens the menu. Behavior 14 waits for release;
 * 13 polls both held and fresh Escape before deciding what to do. */
long oso_bonus_button(void *actor,void *entry,int edge,long native)
{
    OsoBonusRace *s=&oso_bonus;
    IPT_tdstEntryElement *e=entry;
    IPT_tdstKeyWordElement *k;
    unsigned bit;
    if (!actor || !e || (actor!=s->controller && actor!=s->runner) || oso_seat() ||
        !oso_bonus_shared_runner() || !(k=e->d_stKeyWordElementArray)) return native;
    if (actor==s->controller && e->ulNumberOfKeyWordElement==2 &&
        (k[0].u_ElementUnion.swKeyWord&255)==6 && k[1].u_ElementUnion.swKey==1) {
        AI_tdstMind *mind=oso_bonus_mind(s->controller);
        unsigned long reflex=mind ? oso_bonus_rule(mind->p_stReflex,3) : 0;
        if (!oso_bonus_current() || !(edge ? reflex==2 || s->phase==13 :
            reflex==3 || s->phase==14 || s->phase==13)) return native;
        return native || ((edge ? s->pressed : s->held)&OSO_BONUS_MENU);
    }
    /* Native P1 already has the real input table. Only a vacant P1 needs
     * the guest's button history. Behavior 3 starts on either arrow. */
    bit=oso_bound_key(entry);
    if (actor==s->runner) {
        if (!edge || (bit!=4 && bit!=8)) return native;
    } else if (s->phase==3 && !edge && (bit==4 || bit==8)) bit=12;
    else if (!((bit==32 && (s->phase==2 || s->phase==5 || s->phase==11 || s->phase==13)) ||
               (edge && (bit==1 || bit==2) && s->phase==13))) return native;
    if (!oso_bonus_current()) return 0;
    return s->driver==1 ? native : !!((edge ? s->pressed : s->held)&bit);
}

/* Read-only native controller fields: menu option DSG1, and DSG17, the
 * replay latch. OTI_PlayerDead (4) preserves the latter (init type 2);
 * a map restart does not. On replay behavior 2 takes 11, and behavior 4
 * skips the HP/World 962/963 award block. Never write these fields. */
static int oso_bonus_fields(int32_t *option,int *replay)
{
    AI_tdstMind *mind=oso_bonus_mind(oso_bonus.controller);
    AI_tdstDsgMem *mem=mind ? mind->p_stDsgMem : NULL;
    AI_tdstDsgVar *vars;
    AI_tdstDsgVarInfo *f;
    if (!mem || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=18 || vars->ulSize<93 || vars->ulSize>65536 ||
        !(f=vars->p_stDsgVarInfo) || f[1].eDsgVarTypeId!=eDsgVarType_Integer ||
        f[1].ulOffsetInDsgMem!=20 || f[17].eDsgVarTypeId!=eDsgVarType_Boolean ||
        f[17].ulOffsetInDsgMem!=92 || f[17].eSaveType || f[17].eInitType!=OTI_ReinitTheMap) return 0;
    memcpy(option,mem->p_cDsgMemBuffer+20,sizeof *option);
    *replay=(unsigned char)mem->p_cDsgMemBuffer[92];
    return *replay<=1 && (!oso_bonus.replay_only || *replay);
}

static void oso_bonus_edge(void *actor,const OsoRule *r)
{
    OsoBonusRace *s=&oso_bonus;
    if (!actor || actor!=s->controller || r->reflex || s->restarting) return;
    s->confirmed=0;
    if (!oso_bonus_cast(s) || !oso_director_map_equal(r->level,"Bonux") ||
        r->actor!=12 || r->family!=2 || r->model!=11 || !s->phase || r->from!=s->phase ||
        !r->to || r->to>14 || (r->from==1 && r->to!=2) ||
        (r->to==13 && r->from!=14) || (r->to==10 && r->from!=13))
        s->phase=0;
    else {
        s->phase=r->to;
        if (s->phase==10 && (s->pressed&32u) && !(s->held&OSO_BONUS_MENU))
            s->confirmed=oso_bonus_current();
    }
}

int oso_bonus_map_request(void *actor,const char *literal,int autosave)
{
    int32_t option;
    int replay;
    return actor && actor==oso_bonus.controller && oso_bonus.phase==10 && oso_bonus.confirmed && autosave &&
           literal && oso_director_map_equal(literal,"mapmonde") && oso_bonus_current() &&
           oso_bonus_fields(&option,&replay) && option==1;
}

/* -1: ordinary life policy, 0: suppress, 1: allow the existing native
 * PlayerIsDead call exactly once. Never report a seat death or a wipe. */
int oso_bonus_replay(void *source)
{
    OsoBonusRace *s=&oso_bonus;
    int32_t option;
    int replay;
    if (!source || source!=s->controller || oso_seat() ||
        !oso_director_map_equal(g_stEngineStructure.szLevelName,"Bonux")) return -1;
    if (!oso_bonus_current() || !oso_bonus_fields(&option,&replay)) return 0;
    if (s->phase==5) {
        if (!replay || !(s->pressed&32u)) return 0;
    } else if (s->phase==13) {
        if (!(s->pressed&OSO_BONUS_MENU) && (option!=0 || !(s->pressed&32u))) return 0;
        if ((oso_std(s->controller)->ulCustomBits&32u) && !replay) return 0;
    } else return 0;
    s->restarting=1;
    s->replay_only=replay;
    return 1;
}
#endif

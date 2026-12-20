#ifndef OSO_CASK_H
#define OSO_CASK_H
#ifdef RAYMAN2_REGRESS
#include "AI/AITools.h"

/* GameEng.c after oso_plum_keys.h. Reuse its checked PC hero schema,
 * private-mind checks and native actor accessors. No script is copied.
 * The three fixed wrappers on a Cask map can be in different cycles at
 * once. Morb_10 has independent shore (#71) and exit (#83) wrappers. */
enum { CASK_MORB=71 };
enum { CASK_FREE, CASK_REQUEST, CASK_HELD, CASK_TURN, CASK_FLIGHT, CASK_THROW };
enum { CASK_ITEM, CASK_FIRE, CASK_SPRAY, CASK_STALE };
typedef struct {
    HIE_tdstSuperObject *world,*item,*hero;
    tdstEngineObject *object,*player;
    AI_tdstMind *mind,*carrier;
    AI_tdstNodeInterpret *wait;
    AI_tdstActionTable *table;
    AI_tdstActionTableEntry *entries;
    unsigned long id,owner,copy,fire;
    uint64_t lease;
    unsigned seat,phase,lit,request;
} OsoCask;

typedef struct {
    HIE_tdstSuperObject *actor;
    OsoCask *barrel;
    AI_tdstMind *mind;
    AI_tdstNodeInterpret *module,*write;
    tdstEngineObject *recipient;
    unsigned role,opening,copied,fields,failed,terminal;
} OsoCaskTurn;

static OsoCask oso_casks[3];
static OsoCaskTurn *oso_cask_turn;
static OsoCask *oso_cask_spray;
static int oso_cask_spray_exit;
void *oso_cask_running;

static int oso_cask_map(void)
{
    const char *level=g_stEngineStructure.szLevelName;
    return !strcmp(level,"Cask_10") ? 10 : !strcmp(level,"Cask_30") ? 30 :
           !strcmp(level,"Morb_10") ? CASK_MORB : 0;
}

static int oso_cask_host(void)
{
    const char *dir;
    return !oso_seat() && gp_stDynamicWorld && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           oso_cask_map() && (dir=getenv("OSO_DIR")) && *dir;
}

/* A new guest gets a deep copy of P1's current AI, including its action
 * tables. Use the existing spawn interlock only for that unsafe interval. */
int oso_cask_template_busy(void)
{
    AI_tdstMind *m;
    int i;
    if (!oso_cask_host() || !(m=oso_key_mind(g_stEngineStructure.g_hMainActor))) return 0;
    i=oso_barrel_rule(m->p_stIntelligence);
    return i==20 || i==29 || (i==30 && oso_cask_map()==CASK_MORB) ||
           oso_barrel_rule(m->p_stReflex)==11 ||
           oso_key_byte(m,115,9)==19 || oso_key_byte(m,115,80)>0;
}

static void oso_cask_clear(OsoCask *b)
{
    if (b==oso_cask_spray) oso_cask_spray=NULL;
    if (b->seat && oso_modules[b->seat-1].id==b->id) oso_modules[b->seat-1]=(OsoModuleHold){0};
    *b=(OsoCask){0};
}

static void oso_cask_forget(void *hero)
{
    if (!hero) oso_cask_spray_exit=0;
    for (int i=0;i<3;i++) {
        OsoCask *b=oso_casks+i;
        if (!hero) oso_cask_clear(b);
        else if (b->hero==hero) {
            /* Do not unlink a fixed actor from a clone retirement callback. */
            b->lease=0;
            if (oso_modules[b->seat-1].id==b->id) oso_modules[b->seat-1]=(OsoModuleHold){0};
        }
    }
}

static int oso_cask_model(HIE_tdstSuperObject *so,AI_tdstMind *m,unsigned id)
{
    static const long fuel[]={30000,32000,38000,13000,17200,4000};
    const unsigned char *p;
    long value;
    if (oso_local_puzzle(so)!=OSO_PUZZLE_BARREL || !m ||
        !oso_mushroom_table(m->p_stIntelligence,9) || !oso_mushroom_table(m->p_stReflex,6) ||
        oso_key_byte(m,9,0)!=0 || !oso_key_field(m,9,6,eDsgVarType_Integer,4) ||
        !(p=oso_key_field(m,9,1,eDsgVarType_Integer,4))) return 0;
    memcpy(&value,p,4);
    if (id==71) return value==10000;
    if (id==83) {
        /* The exit-room wrapper has a current buffer only. d4 is the
         * authored selector, distinct from #71 (7) and #80/#86 (4). */
        if (value!=10000 || !(p=oso_key_field(m,9,4,eDsgVarType_Integer,4))) return 0;
        memcpy(&value,p,4);
        return value==0;
    }
    return value==fuel[id>=40 ? id-40 : id-23+3];
}

static int oso_cask_same(OsoCask *b)
{
    MS_tdxHandleToStandardGame s;
    return b && b->seat && b->world==gp_stDynamicWorld && oso_cask_host() &&
        oso_cask_id(g_stEngineStructure.szLevelName,b->id) && (s=oso_std(b->item)) &&
        s->otObjectPersonalType+1==(long)b->id && fn_h_StandardGameGetSuperObject(s)==b->item &&
        HIE_fn_hGetSuperObjectObject(b->item)==b->object && oso_key_mind(b->item)==b->mind &&
        oso_cask_model(b->item,b->mind,b->id);
}

static AI_tdstMind *oso_cask_owner(OsoCask *b)
{
    AI_tdstMind *m;
    if (!oso_cask_same(b) || !b->lease || oso_player_actor(b->seat)!=b->hero ||
        oso_actor_generation(b->seat)!=b->lease || oso_owner_id(b->seat-1)!=b->owner ||
        !(m=oso_key_player(b->seat,b->hero)) || m!=b->carrier ||
        HIE_fn_hGetSuperObjectObject(b->hero)!=b->player)
        return NULL;
    return m;
}

static int oso_cask_collectable(OsoCask *b)
{
    return !!(oso_std(b->item)->ulCustomBits&GAM_C_CustBitCollectable);
}

static AI_tdstMind *oso_cask_bound(OsoCask *b)
{
    AI_tdstMind *m=oso_cask_owner(b);
    return m && b->item->hFatherDyn==gp_stDynamicWorld &&
        (oso_std(b->item)->ucMiscFlags&7u)==6 && oso_key_item(m)==b->item ? m : NULL;
}

static int oso_cask_flying(OsoCask *b,AI_tdstMind *h)
{
    return b->phase==CASK_FLIGHT && !oso_cask_collectable(b) &&
        oso_barrel_rule(b->mind->p_stIntelligence)==3 && oso_barrel_rule(b->mind->p_stReflex)==3 &&
        oso_barrel_rule(h->p_stIntelligence)==20 && oso_barrel_rule(h->p_stReflex)==11;
}

static void oso_cask_abandon(OsoCask *b)
{
    if (oso_cask_same(b)) {
        MS_tdxHandleToStandardGame s=oso_std(b->item);
        int i=oso_barrel_rule(b->mind->p_stIntelligence);
        int r=oso_barrel_rule(b->mind->p_stReflex);
        /* I29 can clear bit 8 before R6 (ground) or R1 (catch) observes
         * the take. Losing a guest here would strand I4/R2 without a pin.
         * An ordinary I2 projectile still has bit 8 or no new request. */
        int catch_lost=b->phase==CASK_REQUEST && b->seat>1 && i==2 && r==1;
        if ((i==4 || i==3 || (i==6 && r==6) || catch_lost) &&
            !(s->ulCustomBits&GAM_C_CustBitCollectable)) {
            oso_carry_status(&oso_carried,b->id,b->seat);
            if ((s->ucMiscFlags&7u)==6 && b->item->hFatherDyn==gp_stDynamicWorld)
                fn_vDesactiveAnObject(b->object);
            else if ((s->ucMiscFlags&7u)==2 && b->item->hFatherDyn==gp_stInactiveDynamicWorld)
                fn_vStandardGameSetIsActivable(s,0);
        }
    }
    oso_cask_clear(b);
}

/* A real throw restores bit 8 before R2 consumes the vector. A flight
 * dismount (Fix M61) also clears d59. Neither is an abandoned carry. */
static void oso_cask_check(OsoCask *b)
{
    AI_tdstMind *m;
    int i,r;
    if (!b->seat) return;
    if (!oso_cask_same(b)) { oso_cask_clear(b); return; }
    i=oso_barrel_rule(b->mind->p_stIntelligence);
    r=oso_barrel_rule(b->mind->p_stReflex);
    if (!(oso_std(b->item)->ucMiscFlags&6) || i==7 || (r==5 && i==6) ||
        (b->phase==CASK_THROW && r!=2 && r!=3)) { oso_cask_clear(b); return; }
    if (oso_cask_collectable(b) && (r==2 || r==3)) {
        if (b==oso_cask_spray) oso_cask_spray=NULL;
        b->phase=CASK_THROW;
        b->lit=0;
        if (oso_modules[b->seat-1].id==b->id) oso_modules[b->seat-1]=(OsoModuleHold){0};
        return;
    }
    m=oso_cask_owner(b);
    if (!m || oso_key_item(m)!=b->item || b->phase==CASK_THROW ||
        (b->phase==CASK_REQUEST && oso_key_byte(m,115,80)!=(int)b->request &&
         oso_barrel_rule(m->p_stIntelligence)!=29 && oso_cask_collectable(b)) ||
        (b->phase==CASK_FLIGHT && !oso_cask_flying(b,m)) ||
        ((b->phase==CASK_HELD || b->phase==CASK_TURN) && (i!=4 || r!=2)))
        oso_cask_abandon(b);
}

static void oso_cask_tick(void)
{
    for (int i=0;i<3;i++) oso_cask_check(oso_casks+i);
}

/* A reserved seat can reappear with the same actor and stale mailboxes.
 * Let I20 take its own invalid-d59 exit (M61). For I29, where null isn't
 * a legal operand, keep native reads and suppress only stale writes. */
static int oso_cask_hero(OsoCaskTurn *t,HIE_tdstSuperObject *so,unsigned seat)
{
    AI_tdstMind *m=oso_key_mind(so);
    HIE_tdstSuperObject *item,*roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    int flight;
    if (!m || !(item=oso_key_item(m))) return 1;
    flight=oso_barrel_rule(m->p_stIntelligence)==20 || oso_barrel_rule(m->p_stReflex)==11;
    for (int j=0;j<3;j++) {
        OsoCask *b=oso_casks+j;
        if (b->item==item && b->hero==so && b->phase!=CASK_THROW &&
            oso_cask_bound(b)==m && (!flight || oso_cask_flying(b,m))) return 1;
    }
    for (int j=0;j<2;j++) if (roots[j]) {
        for (HIE_tdstSuperObject *p=roots[j]->hFirstElementDyn;p;p=p->hNextBrotherDyn) {
            if (p!=item || oso_local_puzzle(p)!=OSO_PUZZLE_BARREL) continue;
            if (flight) {
                if (oso_key_player(seat,so)!=m) return 0;
                memset(m->p_stDsgMem->p_cDsgMemBuffer+
                    (*m->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[59].ulOffsetInDsgMem,0,sizeof item);
            } else {
                t->role=CASK_STALE;
                t->mind=m;
            }
            return 1;
        }
    }
    return 1;
}

static int oso_cask_candidate(OsoCaskTurn *t,unsigned seat,unsigned zone)
{
    HIE_tdstSuperObject *hero=oso_player_actor(seat);
    AI_tdstMind *m;
    int rule;
    if ((t->opening && seat!=1) || !(m=oso_key_player(seat,hero)) ||
        (seat>1 && oso_skip_character_collision(t->actor,hero)) ||
        hero->hFatherDyn==t->actor || oso_key_byte(m,115,80) ||
        oso_key_byte(m,115,9)==8 || oso_barrel_rule(m->p_stReflex)==13 ||
        oso_has_interaction(hero)) return 0;
    for (int j=0;j<3;j++)
        if (oso_casks[j].seat==seat && oso_casks[j].phase!=CASK_THROW) return 0;
    rule=oso_barrel_rule(m->p_stIntelligence);
    return !zone || t->opening || rule==2 || rule==43 ||
        (zone==2 && (rule==7 || rule==19 || rule==37));
}

/* #23 starts at I1 -> I5 -> I6/R5 without a dispenser return. Reserve
 * the scripted entry and an eligible P1's first approach. Otherwise let
 * ordinary ground selection run, including its guest acceptance checks.
 * Re-evaluate at R6: P1 can leave after waking the barrel. */
static int oso_cask_reserve_opening(OsoCaskTurn *t,int i,int r)
{
    if (oso_barrel_returned) return 0;
    if (i!=6 || (r!=5 && r!=6) || t->barrel->seat || oso_scripted_entry() ||
        !(oso_std(t->actor)->ulCustomBits&GAM_C_CustBitCollectable) ||
        oso_carry_status(&oso_carried,23,0)) return 1;
    return oso_cask_candidate(t,1,0) &&
        fn_xExtendedDistanceBetweenPerso(t->actor,g_stEngineStructure.g_hMainActor,C_DISTANCE_XYZ)<3.0f;
}

static AI_tdstNodeInterpret *oso_cask_macro(AI_tdstNodeInterpret *call)
{
    AI_tdstMacro *macro;
    if (!call || call->eType!=39 || !(macro=call->uParam.p_stMacro) ||
        !AI_M_GetMacroInitTree(macro)) return NULL;
    return AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(macro));
}

/* At the actual M5/M4 condition. Prefer a positive channel test to a
 * nearer non-contact. Native speed, parent exclusion and both assignments
 * still run. R1 also offers a falling catch, with request 1, not 2. */
int oso_cask_contact(void *after,void *one,void *two,unsigned a,unsigned zone,long *result)
{
    OsoCaskTurn *t=oso_cask_turn;
    OsoCask *b=t->barrel;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *n;
    int r;
    if (t->role!=CASK_ITEM) return 0;
    *result=0;
    ai=t->mind->p_stReflex;
    r=oso_barrel_rule(ai);
    if (b->seat || !oso_cask_host() || one!=t->actor || !two ||
        (two!=g_stEngineStructure.g_hMainActor && HIE_fn_hGetSuperObjectObject(two)!=t->recipient) ||
        a!=1 || (zone!=1 && zone!=2) || !(oso_std(t->actor)->ulCustomBits&GAM_C_CustBitCollectable) ||
        (r!=1 && !(r==6 && zone==1 && oso_barrel_rule(t->mind->p_stIntelligence)==6)) ||
        !(n=oso_key_root(ai)) || !(n=oso_cask_macro(n+(r==6 ? 3 : zone-1))) ||
        after!=n+11 || n[9].eType!=23 || n[9].uParam.p_stEngObjValue!=
            HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor))
        return 1;
    for (unsigned s=1;s<=4;s++) {
        HIE_tdstSuperObject *h=oso_player_actor(s);
        OsoCask pin={0};
        if (!oso_cask_candidate(t,s,zone)) continue;
        pin.world=gp_stDynamicWorld;
        pin.item=t->actor;
        pin.object=HIE_fn_hGetSuperObjectObject(t->actor);
        pin.id=oso_std(t->actor)->otObjectPersonalType+1;
        pin.mind=t->mind;
        pin.hero=h;
        pin.player=HIE_fn_hGetSuperObjectObject(h);
        pin.carrier=oso_key_mind(h);
        pin.owner=oso_owner_id(s-1);
        pin.lease=oso_actor_generation(s);
        pin.seat=s;
        pin.phase=CASK_REQUEST;
        pin.request=zone==1 ? 2 : 1;
        if (!fn_bThisZdeFromOneVsThisZdeFromTwo(one,0,1,h,0,(unsigned char)zone)) continue;
        if (!oso_cask_owner(&pin)) break;
        *b=pin;
        t->recipient=pin.player;
        t->write=n+(zone==1 ? 17 : 12);
        *result=1;
        break;
    }
    return 1;
}

/* Channel 14 must be this actor's actual animation leaf, including on
 * guests. A cloned or aliased P1 channel array is not a successful hold. */
static HIE_tdstSuperObject *oso_cask_channel(OsoCask *b)
{
    CHN_tdxHandleToChannelArray list;
    HIE_tdstSuperObject *leaf,*p;
    if (!oso_cask_bound(b) || fn_ul3dDataGetNumberOfChannels(b->player->h_3dData)<=14 ||
        !(list=fn_h3dDataGetChannelSOList(b->player->h_3dData)) ||
        !(leaf=list[14].hSupObject) || !leaf->hGlobalMatrix) return NULL;
    for (unsigned seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *so=seat==1 ? g_stEngineStructure.g_hMainActor : oso_player_actor(seat);
        tdstEngineObject *other;
        if (!so || so==b->hero) continue;
        other=HIE_fn_hGetSuperObjectObject(so);
        if (other && other->h_3dData && fn_h3dDataGetChannelSOList(other->h_3dData)==list) return NULL;
    }
    p=leaf;
    for (int i=0;i<64 && p;i++) {
        p=p->hFatherDyn;
        if (p==b->hero) return leaf;
    }
    return NULL;
}

void oso_cask_copy(void *child,void *owner,void *channel)
{
    OsoCaskTurn *t=oso_cask_turn;
    OsoCask *b=t->barrel;
    if (t->role!=CASK_ITEM || !t->module || child!=b->item || owner!=b->hero ||
        !channel || channel!=oso_cask_channel(b) || oso_cask_collectable(b)) return;
    t->module=NULL;
    t->copied=1;
    if (b->phase==CASK_REQUEST) b->phase=CASK_HELD;
    b->copy=GAM_g_ulEngineTrameNumber;
    oso_modules[b->seat-1]=(OsoModuleHold){b->copy,b->id,b->lease};
    oso_carry_status(&oso_carried,b->id,b->seat);
}

static HIE_tdstSuperObject *oso_cask_link(AI_tdstMind *m,unsigned count,unsigned i)
{
    HIE_tdstSuperObject *so=NULL;
    const unsigned char *p=oso_key_field(m,count,i,eDsgVarType_Perso,sizeof so);
    if (p) memcpy(&so,p,sizeof so);
    return so;
}

/* After native priority and combat filters, before each actual store.
 * Never redirect a different list element to the requested barrel. */
int oso_cask_collider(void *target,void *set,int proc,unsigned priority,void *after)
{
    OsoCaskTurn *t=oso_cask_turn;
    OsoCask *b=t->barrel;
    AI_tdstNodeInterpret *root;
    static const int end[]={38,47,53};
    if (t->role!=CASK_FIRE) return 1;
    if (!b) return 0;
    root=oso_key_root(t->mind->p_stIntelligence);
    if (!root || t->fields>=3 || after!=root+end[t->fields] ||
        proc!=232+(int)t->fields || priority!=20 || !oso_cask_bound(b) ||
        b->phase!=CASK_HELD || oso_cask_collectable(b) || target!=b->item ||
        oso_cask_link(t->mind,3,2)!=target || set!=b->object->h_CollSet) return 0;
    if (++t->fields==3) {
        b->lit=1;
        b->fire=GAM_g_ulEngineTrameNumber;
    }
    return 1;
}

static OsoCask *oso_cask_controller(HIE_tdstSuperObject *so,int spray)
{
    OsoCask *best=NULL;
    float distance=0;
    for (int i=0;i<3;i++) {
        OsoCask *b=oso_casks+i;
        AI_tdstMind *h;
        float d;
        /* #200 serves the shore only. A second held barrel must neither
         * steal its recipient nor acquire a launch on the exit route. */
        if (b->id==83 || b->phase!=(spray ? CASK_FLIGHT : CASK_HELD) || !(h=oso_cask_bound(b)) ||
            oso_cask_collectable(b)) continue;
        if (spray) {
            if (oso_key_byte(h,115,9)!=19 || !oso_cask_flying(b,h)) continue;
            if (b==oso_cask_spray) return b;
        } else if (GAM_g_ulEngineTrameNumber-b->copy>1) continue;
        /* Flame I2 compares the carried item, while the spray tracks the
         * rider. Rank in world space before the native range/list checks. */
        if (!(spray ? b->hero : b->item)->hGlobalMatrix) continue;
        d=fn_xExtendedDistanceBetweenPerso(so,spray ? b->hero : b->item,C_DISTANCE_XYZ);
        if (d>=0 && (!best || d<distance)) { best=b; distance=d; }
    }
    return best;
}

/* These exact fixed models use Ray, not MAIN. Non-Ray operands (in
 * particular camera, template and generated child) pass through verbatim. */
void *oso_cask_ref(void *node,void *original)
{
    OsoCaskTurn *t=oso_cask_turn;
    AI_tdstNodeInterpret *n=node;
    if (t->recipient && n->eType==23 && n->uParam.p_stEngObjValue==original &&
        original==HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor)) return t->recipient;
    return original;
}

static int oso_cask_wait(OsoCask *b)
{
    AI_tdstIntelligence *ai=b->mind->p_stIntelligence;
    unsigned entry;
    if (!b->wait || !b->table || ai->p_stActionTable!=b->table ||
        !b->entries || b->table->p_stEntry!=b->entries) return 0;
    entry=fn_ucIsRuleInActionTable(ai,1);
    return entry<AI_M_ActionTableNbEntries(ai) && AI_M_ActionTableNumNode(ai,entry)==b->wait;
}

/* A controller can change I/R and immediately execute the next behavior
 * in this same call. Re-read state at command boundaries. Return -1 to
 * stop, 1 to skip one command, >1 for a native branch, 0 to continue. */
int oso_cask_step(void *node)
{
    OsoCaskTurn *t=oso_cask_turn;
    AI_tdstNodeInterpret *n=node,*root;
    AI_tdstMind *m=t->mind,*h;
    OsoCask *b=t->barrel;
    int i=oso_barrel_rule(m->p_stIntelligence),r=oso_barrel_rule(m->p_stReflex);
    if (t->role==CASK_STALE) {
        /* Fix accept macro compares d80 to d37. A stale I29 / M51 must
         * neither flip bits nor move or throw another carrier's item. */
        if (n->eType==39 && n->ucDepth==1 && oso_key_byte(m,115,80)>0 &&
            (root=oso_cask_macro(n)) && root->eType==0 && root[1].eType==1 &&
            root[2].eType==1 && root[3].eType==11 && root[3].uParam.lValue==80 &&
            root[4].eType==11 && root[4].uParam.lValue==37) return 1;
        return ((n->eType==2 && n->uParam.lValue==24 && n[2].eType==4) ||
                (n->eType==4 && n->uParam.lValue==200)) &&
            n[1].eType==11 && n[1].uParam.lValue==59;
    }
    if (t->role==CASK_FIRE || t->role==CASK_SPRAY) {
        if (i==1) return 0;
        if (!(h=oso_cask_bound(b)) || oso_cask_collectable(b) ||
            (t->role==CASK_FIRE ? b->phase!=CASK_HELD : !oso_cask_flying(b,h))) return -1;
        root=oso_key_root(m->p_stIntelligence);
        if (!root) return -1;
        /* Reject a different list element before Ultra can notify combat.
         * Still run the flame's own zone cleanup at n53. */
        if (t->role==CASK_FIRE && i==2 && (n==root+33 || n==root+38 || n==root+47) &&
            oso_cask_link(m,3,2)!=b->item) return 1;
        if (t->role==CASK_SPRAY && i==2 && (n==root+146 || n==root+155 || n==root+163) &&
            oso_cask_link(m,5,4)!=b->item) return -1;
        return 0;
    }
    if (i==6 && r==5 && n==oso_key_root(m->p_stReflex)) {
        /* R5 tests DistanceToPerso(Ray) < 3 between world origins. Mode
         * zero selects no axes and ties every seat. R6 still owns contact. */
        float best=0;
        for (unsigned s=1;s<=4;s++) if (oso_cask_candidate(t,s,0)) {
            HIE_tdstSuperObject *hero=oso_player_actor(s);
            float d=fn_xExtendedDistanceBetweenPerso(t->actor,hero,C_DISTANCE_XYZ);
            if (d>=0 && (!t->recipient || d<best)) {
                best=d;
                t->recipient=HIE_fn_hGetSuperObjectObject(hero);
            }
        }
        return t->recipient ? 0 : -1;
    }
    if ((r==6 || r==1) && n->eType==2 && n->uParam.lValue==11 &&
        n[1].eType==2 && n[1].uParam.lValue==12 && n[2].eType==23 &&
        n[3].eType==11 && (n[3].uParam.lValue==80 || n[3].uParam.lValue==59)) {
        /* M5's Else must not clear somebody else's request. */
        return !t->write || (n!=t->write && n!=t->write+5) || !(h=oso_cask_owner(b)) ||
            oso_key_byte(h,115,80)!=(n==t->write ? 0 : (int)b->request);
    }
    if (i!=4 && r!=2 && i!=3 && r!=3) return 0;
    if (b->phase==CASK_THROW) {
        if (i==4 && m->bDoingIntel) return -1;
        if (r==2 && !oso_cask_owner(b)) {
            /* The vector was committed before disconnect. Keep native
             * speed, Wait and I2/R1, without borrowing P1's sight/aim. */
            root=oso_key_root(m->p_stReflex);
            if (!root) return -1;
            if (n==root+10) return 1;
            if (n==root+40) {
                if (n->eType!=0 || n->uParam.lValue || root[73].eType!=0 ||
                    root[73].uParam.lValue!=9 || root[74].eType!=2 ||
                    root[75].eType!=11 || root[75].uParam.lValue!=7) return -1;
                return 74-40; /* Else: d7=Me */
            }
        }
        if (i==3 && n->eType==2 && n->uParam.lValue==24 && n[1].eType==23 &&
            n[2].eType==4 && n[2].uParam.lValue==72) return 1;
        return 0;
    }
    if (!(h=oso_cask_bound(b)) || oso_cask_collectable(b) ||
        (i==3 && b->phase!=CASK_FLIGHT)) goto lost;
    if (i==3 && !t->terminal) {
        if (oso_barrel_rule(h->p_stIntelligence)!=20 || oso_barrel_rule(h->p_stReflex)!=11) goto lost;
        /* Fuel exhaustion M2 deliberately changes the hero before M6. */
        if (n->eType==4 && n->uParam.lValue==68) t->terminal=1;
    }
    t->recipient=b->player;
    if (n->eType==4 && n->uParam.lValue==158) {
        if (n[1].eType!=23 || n[1].uParam.p_stEngObjValue!=
            HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
            n[2].eType!=18 || n[2].uParam.lValue!=14 || !oso_cask_channel(b)) return 1;
        t->module=n;
    }
    if (i!=4 || r!=2) return 0;
    root=oso_key_root(m->p_stIntelligence);
    if (!root) goto lost;
    if (n==root+16) {
        /* Native hit, d9 and collider tests already passed. A residual
         * type-3 hit without this use's flame and current copy is stale. */
        if (!t->copied || b->phase!=CASK_HELD || !b->lit ||
            GAM_g_ulEngineTrameNumber-b->fire>1 || oso_key_byte(h,115,9)==8) return -1;
        b->lit=0;
        b->phase=CASK_TURN;
    }
    if (n==root+112) {
        if (b->phase!=CASK_TURN || n->eType!=5 || n->uParam.lValue ||
            n[1].eType!=12 || n[1].uParam.lValue!=1 ||
            !(b->table=m->p_stIntelligence->p_stActionTable) ||
            !(b->entries=b->table->p_stEntry)) goto lost;
        b->wait=n;
    }
    if (n==root+121 || n==root+124) {
        if (b->phase!=CASK_TURN || oso_key_byte(h,115,9)==8 || !oso_cask_channel(b) ||
            n[1].eType!=23 || n[1].uParam.p_stEngObjValue!=
                HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
            n[2].eType!=28 || n[2].uParam.pComport!=(n==root+121 ?
                oso_mushroom_table(h->p_stReflex,11)+10 :
                oso_mushroom_table(h->p_stIntelligence,20)+19)) goto lost;
    }
    if (n==root+141) {
        if (b->phase!=CASK_TURN || oso_barrel_rule(h->p_stIntelligence)!=20 ||
            oso_barrel_rule(h->p_stReflex)!=11) goto lost;
        b->phase=CASK_FLIGHT;
        b->wait=NULL;
        b->table=NULL;
        b->entries=NULL;
    }
    return 0;
lost:
    t->failed=1;
    return -1;
}

static void oso_cask_react(HIE_tdstSuperObject *so)
{
    OsoCaskTurn turn={0},*previous=oso_cask_turn;
    MS_tdxHandleToStandardGame s;
    AI_tdstMind *m;
    OsoCask *b;
    int map=oso_cask_map(),id,i,r;
    if (!map || !(s=oso_std(so)) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) goto ordinary;
    if ((i=oso_interaction_seat(so)) || so==g_stEngineStructure.g_hMainActor) {
        if (oso_cask_host() && !oso_cask_hero(&turn,so,i)) return;
        if (turn.role==CASK_STALE) {
            turn.actor=so;
            oso_cask_turn=&turn;
            oso_cask_running=so;
            oso_plum_key_react(so);
            oso_cask_turn=previous;
            oso_cask_running=previous ? previous->actor : NULL;
            return;
        }
        goto ordinary;
    }
    if (s->ucMiscFlags&GAM_C_Always) goto ordinary;
    id=s->otObjectPersonalType+1;
    if (oso_cask_id(g_stEngineStructure.szLevelName,id)) {
        if (!oso_cask_type(id,s->otObjectFamilyType,s->otObjectModelType)) goto ordinary;
    } else if (map==CASK_MORB) {
        /* No Cask spray or other EnferDeDante instances on this route. */
        if (id!=200 || s->otObjectFamilyType!=20 || s->otObjectModelType!=25) goto ordinary;
        turn.role=CASK_FIRE;
    } else if ((map==10 ? id>=43 && id<=45 : id>=20 && id<=22) &&
               s->otObjectFamilyType==(map==10 ? 20 : 14) &&
               s->otObjectModelType==(map==10 ? 29 : 19)) turn.role=CASK_FIRE;
    else if (id==(map==10 ? 37 : 28) && s->otObjectFamilyType==(map==10 ? 18 : 17) &&
             s->otObjectModelType==(map==10 ? 25 : 22)) turn.role=CASK_SPRAY;
    else goto ordinary;
    if (oso_seat()) return;
    if (!oso_cask_host()) goto ordinary;
    if (so->hFatherDyn!=gp_stDynamicWorld || fn_h_StandardGameGetSuperObject(s)!=so ||
        (s->ucMiscFlags&7u)!=6 || !so->hGlobalMatrix || !(m=oso_key_mind(so))) return;
    i=oso_barrel_rule(m->p_stIntelligence);
    r=oso_barrel_rule(m->p_stReflex);
    if (turn.role==CASK_ITEM) {
        if (!oso_cask_model(so,m,id)) return;
        b=oso_casks+(map==CASK_MORB ? (id==83) : map==10 ? id-40 : id-23);
        oso_cask_check(b);
        if (!(s->ucMiscFlags&GAM_C_Active)) return;
        if (b->seat && b->item!=so) return;
        if ((i==4 || r==2 || i==3 || r==3) && !b->seat) return;
        if (b->phase==CASK_TURN && !oso_cask_wait(b)) {
            oso_cask_abandon(b);
            return;
        }
        if (b->seat && oso_cask_owner(b)) turn.recipient=b->player;
    } else {
        int spray=turn.role==CASK_SPRAY;
        if (!oso_mushroom_table(m->p_stIntelligence,spray ? 3 : 2) ||
            !oso_key_field(m,spray ? 5 : 3,spray ? 4 : 2,eDsgVarType_Perso,sizeof so)) return;
        if (i!=1 && i!=2 && !(spray && i==3)) goto ordinary;
        if (spray && i!=3) oso_cask_spray_exit=0;
        if (spray && i==3 && !oso_cask_spray_exit) goto ordinary;
        b=oso_cask_controller(so,spray);
        if (!b && i!=1) {
            if (!spray || i==3 || oso_key_byte(oso_key_mind(g_stEngineStructure.g_hMainActor),115,9)==19)
                return;
            goto ordinary;
        }
        if (spray && b) {
            if (i==3 && oso_cask_spray!=b) return;
            oso_cask_spray=b;
        }
        if (b) turn.recipient=b->player;
    }
    turn.actor=so;
    turn.mind=m;
    turn.barrel=b;
    if (turn.role==CASK_ITEM && id==23) turn.opening=oso_cask_reserve_opening(&turn,i,r);
    oso_cask_turn=&turn;
    oso_cask_running=so;
    oso_observe_reaction(so,b ? b->seat : 0);
    if (turn.role==CASK_SPRAY && oso_barrel_rule(m->p_stIntelligence)==3) oso_cask_spray_exit=1;
    oso_cask_turn=previous;
    oso_cask_running=previous ? previous->actor : NULL;
    if (!b) return;
    if (turn.failed) oso_cask_abandon(b);
    else oso_cask_check(b);
    return;
ordinary:
    oso_bast10_react(so);
}
#else
#define oso_cask_react oso_bast10_react
#define oso_cask_tick() ((void)0)
#endif
#endif

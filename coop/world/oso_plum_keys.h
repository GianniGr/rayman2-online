#ifndef OSO_PLUM_KEYS_H
#define OSO_PLUM_KEYS_H

/* GameEng.c after oso_mushroom.h. Only binding state lives here. The
 * interpreter owns both mailboxes, collectability, animation/collider
 * events, the aim calculation and all socket/door writes. */
#ifdef RAYMAN2_REGRESS
#include "oso_key_maps.h"

enum { OSO_KEY_FREE, OSO_KEY_CONTACT, OSO_KEY_TAKE, OSO_KEY_HELD, OSO_KEY_RELEASE };
typedef struct {
    HIE_tdstSuperObject *world,*ball,*hero;
    tdstEngineObject *object;
    unsigned long owner;
    uint64_t lease;
    unsigned seat,phase,request;
} OsoPlumKey;
static OsoPlumKey oso_plum_keys[OSO_KEY_COUNT];
/* Cleared even on cancellation followed by an identical rebind. */
static OsoPlumKey *oso_plum_retry_binding;
static int oso_plum_retry_copied;

/* A rollback can bridge exactly one guarded hierarchy walk. Nothing in
 * this witness is a binding. Only the original life cancellation may
 * unpublish the held key without destroying the witness. */
typedef struct {
    OsoPlumKey *key,expected;
    HIE_tdstSuperObject *socket;
    int allow_cancel,canceled,dropping;
    unsigned long published;
} OsoPlumWatch;
static OsoPlumWatch oso_plum_watch;

/* Authorization exists only around the P1 drop in life_sync_roster. */
static void oso_plum_life_scope(void *hero)
{
    OsoPlumWatch *w=&oso_plum_watch;
    if (!w->key) return;
    if (hero) {
        if (!w->allow_cancel || w->dropping || w->canceled || hero!=w->expected.hero)
            w->key=NULL;
        else w->dropping=1;
    } else {
        if (!w->dropping || !w->canceled) w->key=NULL;
        w->dropping=0;
    }
}

static int oso_plum_expected_cancel(const OsoPlumKey *k)
{
    const OsoPlumKey *a=&oso_plum_watch.expected;
    return oso_plum_watch.key==k && oso_plum_watch.allow_cancel &&
        oso_plum_watch.dropping && oso_modules[0].tick==oso_plum_watch.published &&
        k->seat==1 && k->phase==OSO_KEY_HELD && k->world==a->world &&
        k->ball==a->ball && k->hero==a->hero && k->object==a->object &&
        k->owner==a->owner && k->lease==a->lease && k->request==a->request &&
        oso_module_item_at(oso_modules,GAM_g_ulEngineTrameNumber,k->lease,1)==
            (unsigned long)oso_plum_key_profiles[k-oso_plum_keys].ball;
}

static unsigned oso_plum_watched_actor(HIE_tdstSuperObject *so)
{
    if (!oso_plum_watch.key || !so) return 0;
    if (so==oso_plum_watch.expected.hero) return 1;
    if (so==oso_plum_watch.expected.ball) return 2;
    return so==oso_plum_watch.socket ? 4 : 0;
}

/* Stack-scoped to a single native reaction. R2's Wait resumes with the
 * original interpreter cursor, never a pointer into a copied tree. */
typedef struct {
    HIE_tdstSuperObject *actor;
    OsoPlumKey *key;
    AI_tdstNodeInterpret *write,*module;
    int socket,hero,bit8;
    tdstEngineObject *approach;
} OsoPlumKeyTurn;
static OsoPlumKeyTurn *oso_key_turn;
void *oso_plum_key_running;

static int oso_key_host(void)
{
    const char *dir,*players;
    return !oso_seat() && gp_stDynamicWorld && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        oso_key_level() &&
        (dir=getenv("OSO_DIR")) && *dir && (players=getenv("OSO_PLAYERS")) && *players;
}

/* Follow the loaded schema rather than applying 32-bit file offsets to
 * pointer-sized storage. In particular d59 contains a SuperObject. */
static const unsigned char *oso_key_field(AI_tdstMind *m,unsigned count,unsigned i,
                                          unsigned type,unsigned width)
{
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *v;
    AI_tdstDsgVarInfo *f;
    if (!m || !(mem=m->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(v=*mem->p_p_stDsgVar) || !v->p_stDsgVarInfo || v->ucNbDsgVar!=count || i>=count)
        return NULL;
    f=v->p_stDsgVarInfo+i;
    if ((unsigned)f->eDsgVarTypeId!=type || f->eSaveType || width>v->ulSize ||
        f->ulOffsetInDsgMem>v->ulSize-width) return NULL;
    return (const unsigned char *)mem->p_cDsgMemBuffer+f->ulOffsetInDsgMem;
}

static int oso_key_byte(AI_tdstMind *m,unsigned count,unsigned i)
{
    const unsigned char *p=oso_key_field(m,count,i,eDsgVarType_0To255,1);
    return p ? *p : -1;
}

static int oso_key_bool(AI_tdstMind *m,unsigned count,unsigned i)
{
    const unsigned char *p=oso_key_field(m,count,i,eDsgVarType_Boolean,1);
    return p ? *p : -1;
}

static int oso_key_mode(AI_tdstMind *m,const OsoPlumKeyProfile *p,int socket)
{
    if (socket) return oso_key_byte(m,3,1)==1 && oso_key_bool(m,3,2)==p->enabled;
    return oso_key_bool(m,29,0)==p->enabled && oso_key_byte(m,29,1)==p->colour;
}

static HIE_tdstSuperObject *oso_key_item(AI_tdstMind *m)
{
    HIE_tdstSuperObject *item=NULL;
    const unsigned char *p=oso_key_field(m,115,59,eDsgVarType_Perso,sizeof item);
    if (p) memcpy(&item,p,sizeof item);
    return item;
}

static AI_tdstMind *oso_key_mind(HIE_tdstSuperObject *so)
{
    return so ? oso_mushroom_mind(HIE_fn_hGetSuperObjectObject(so)) : NULL;
}

/* Water polls #29, #28 then guard invalidity; Vulca waits on BOTH
 * receivers, then waits for its own animation. Permit ordinary off-camera
 * turns through the native waits. Never unfreeze an authored NoAI. */
static int oso_key_door_due(HIE_tdstSuperObject *so)
{
    int gate=oso_key_gate(so),rule;
    AI_tdstMind *m;
    if ((gate!=OSO_KEY_WATER && gate!=OSO_KEY_VULCA) || !oso_key_host() ||
        oso_party_paused() || oso_scene_active() || oso_control_sequence() || oso_team_wipe() ||
        oso_reconnecting() || (oso_std(so)->ulCustomBits&((1ul<<16)|(1ul<<24))) ||
        !(m=oso_key_mind(so))) return 0;
    rule=oso_barrel_rule(m->p_stIntelligence);
    return gate==OSO_KEY_WATER ? rule>=1 && rule<=6 : rule==1 || rule==3;
}

static int oso_key_index(HIE_tdstSuperObject *so,int *socket)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    int i;
    const OsoPlumKeyProfile *p;
    char name[16];
    if (!st || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        fn_h_StandardGameGetSuperObject(st)!=so) return -1;
    *socket=st->otObjectFamilyType==20 || st->otObjectFamilyType==17;
    i=oso_key_profile_id(st->otObjectPersonalType+1,*socket);
    if (i<0) return -1;
    p=oso_plum_key_profiles+i;
    if (st->otObjectFamilyType!=(*socket ? p->receiver : p->family) ||
        st->otObjectModelType!=(*socket ? p->receiver_model : p->model)) return -1;
    oso_type_label(name,st->otObjectModelType,1);
    return !strcmp(name,*socket ? "SUN_magie_simpl" : "SUN_magic_key") ? i : -1;
}

static AI_tdstMind *oso_key_player(unsigned seat,HIE_tdstSuperObject *hero)
{
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    tdstEngineObject *obj;
    AI_tdstMind *m;
    unsigned i;
    if (!main || seat<1 || seat>4 || !oso_mushroom_live(seat,hero) ||
        (hero==main)!=(seat==1) || !hero->hGlobalMatrix ||
        !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !obj->h_3dData ||
        !(m=oso_mushroom_mind(obj)) ||
        !oso_mushroom_table(m->p_stIntelligence,46) || !oso_mushroom_table(m->p_stReflex,16) ||
        (seat>1 && !oso_mushroom_private(obj,HIE_fn_hGetSuperObjectObject(main))) ||
        oso_key_byte(m,115,9)<0 || oso_key_byte(m,115,80)<0 ||
        !oso_key_field(m,115,59,eDsgVarType_Perso,sizeof hero)) return NULL;
    for (i=1;i<=4;++i) {
        HIE_tdstSuperObject *other=oso_player_actor(i);
        AI_tdstMind *a;
        if (seat==i || !other) continue;
        a=oso_key_mind(other);
        if (hero==other || oso_owner_id(i-1)==oso_owner_id(seat-1) ||
            oso_actor_generation(i)==oso_actor_generation(seat) ||
            (a && a->p_stDsgMem && a->p_stDsgMem->p_cDsgMemBuffer==m->p_stDsgMem->p_cDsgMemBuffer))
            return NULL;
    }
    return m;
}

static void oso_key_unpublish(OsoPlumKey *k)
{
    unsigned id=oso_plum_key_profiles[k-oso_plum_keys].ball;
    if (oso_plum_retry_binding==k) oso_plum_retry_binding=NULL;
    if (oso_plum_watch.key==k) oso_plum_watch.key=NULL;
    if (k->seat && oso_modules[k->seat-1].id==id)
        oso_modules[k->seat-1]=(OsoModuleHold){0};
}

static void oso_key_cancel(OsoPlumKey *k)
{
    oso_key_unpublish(k);
    /* Retain the fixed identity to reject stale d59 writes by a clone
     * spawned from P1's mid-carry brain. Never inherit a seat on rejoin. */
    *k=(OsoPlumKey){k->world,k->ball,NULL,NULL,0,0,0,0,0};
}

static void oso_plum_key_forget(void *hero)
{
    int i;
    if (!hero) oso_plum_retry_binding=NULL;
    if (!hero || (oso_plum_watch.key && hero==oso_plum_watch.expected.hero &&
        (!oso_plum_watch.dropping || oso_plum_watch.canceled))) oso_plum_watch.key=NULL;
    for (i=0;i<OSO_KEY_COUNT;++i)
        if (!hero) oso_plum_keys[i]=(OsoPlumKey){0};
        else if (oso_plum_keys[i].hero==hero) {
            OsoPlumKey *k=oso_plum_keys+i;
            int expected=oso_plum_expected_cancel(k);
            oso_key_cancel(k);
            if (expected) {
                oso_plum_watch.key=k;
                oso_plum_watch.allow_cancel=0;
                oso_plum_watch.canceled=1;
            }
        }
}

/* Validate the current slot before inspecting a cached hero. A reserved
 * lease can survive absence, hence the roster tick and drop hook too. */
static AI_tdstMind *oso_key_identity(OsoPlumKey *k)
{
    AI_tdstMind *m;
    int socket,index;
    if (!k || !k->seat || !oso_key_host() || k->world!=gp_stDynamicWorld ||
        oso_player_actor(k->seat)!=k->hero || oso_actor_generation(k->seat)!=k->lease ||
        oso_owner_id(k->seat-1)!=k->owner || !(m=oso_key_player(k->seat,k->hero)) ||
        HIE_fn_hGetSuperObjectObject(k->hero)!=k->object ||
        (index=oso_key_index(k->ball,&socket))<0 || socket ||
        oso_plum_keys[index].ball!=k->ball || k->ball->hFatherDyn!=gp_stDynamicWorld ||
        !oso_key_mode(oso_key_mind(k->ball),oso_plum_key_profiles+index,0) ||
        !(oso_std(k->ball)->ucMiscFlags&GAM_C_Active))
        return NULL;
    return m;
}

static AI_tdstMind *oso_key_bound(OsoPlumKey *k)
{
    AI_tdstMind *m=oso_key_identity(k);
    if (m && k->phase!=OSO_KEY_CONTACT && k->phase!=OSO_KEY_RELEASE && oso_key_item(m)!=k->ball)
        return NULL;
    return m;
}

static void oso_plum_key_tick(void)
{
    int i;
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumKey *k=oso_plum_keys+i;
        if (k->ball && (k->world!=gp_stDynamicWorld || !oso_key_host() ||
            _stricmp(oso_plum_key_profiles[i].level,g_stEngineStructure.szLevelName))) {
            oso_key_cancel(k);
            *k=(OsoPlumKey){0};
        } else if (k->seat && !oso_key_bound(k)) oso_key_cancel(k);
    }
}

/* d37 is set immediately before each M52 call. Only I2 and I43 also
 * offer the d37=2 branch; the others can take a falling key only. */
static int oso_key_candidate(unsigned seat,unsigned zone)
{
    HIE_tdstSuperObject *hero=oso_player_actor(seat);
    AI_tdstMind *m=oso_key_player(seat,hero);
    int i,rule;
    if (!m || oso_key_byte(m,115,9)==8 || oso_key_byte(m,115,80) ||
        oso_barrel_rule(m->p_stReflex)==13 ||
        oso_has_interaction(hero)) return 0;
    rule=oso_barrel_rule(m->p_stIntelligence);
    if (rule!=2 && rule!=43 && !(zone==2 && (rule==7 || rule==19 || rule==37))) return 0;
    for (i=0;i<OSO_KEY_COUNT;++i)
        if (oso_plum_keys[i].seat==seat || oso_plum_keys[i].hero==hero) return 0;
    return 1;
}

static AI_tdstNodeInterpret *oso_key_root(AI_tdstIntelligence *ai)
{
    if (!ai || !ai->p_stCurrentComport || !AI_M_GetNbRules(ai) || !AI_M_GetRules(ai)) return NULL;
    return AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0));
}

#define OSO_KEY_NODE(n,d,k,v) ((n)->ucDepth==(d) && (n)->eType==(k) && (n)->uParam.lValue==(v))
/* Only the fixed operand of #22 I3. F14 is XY in the target's frame,
 * measured between bounding-volume centres. Keep the native comparison. */
extern float fn_xExtendedDistanceBetweenPerso(HIE_tdstSuperObject *,HIE_tdstSuperObject *,unsigned char);
static tdstEngineObject *oso_key_approach(HIE_tdstSuperObject *so,AI_tdstMind *m)
{
    AI_tdstNodeInterpret *n=oso_key_root(m->p_stIntelligence);
    unsigned s;
    if (!n || !g_stEngineStructure.g_hMainActor || !so->hGlobalMatrix ||
        !OSO_KEY_NODE(n,1,0,0) || !OSO_KEY_NODE(n+1,2,1,6) || !OSO_KEY_NODE(n+2,3,3,14) ||
        n[3].eType!=23 || n[3].ucDepth!=4 ||
        n[3].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
        !OSO_KEY_NODE(n+4,3,13,0x42700000) || !OSO_KEY_NODE(n+5,1,0,8) ||
        oso_key_byte(m,20,8)!=2 || oso_key_bool(m,20,10)!=1 || oso_control_sequence() ||
        oso_party_paused() || oso_scene_active() || oso_team_wipe() || oso_reconnecting()) return NULL;
    for (s=1;s<=4;++s) {
        HIE_tdstSuperObject *h=oso_player_actor(s);
        if (oso_key_player(s,h) && fn_xExtendedDistanceBetweenPerso(so,h,0x83)<60.0f)
            return HIE_fn_hGetSuperObjectObject(h);
    }
    return NULL;
}

/* The retail model search returns a candidate in d17. Mask only a
 * successful C75 on that candidate, before the native d22 assignment.
 * The two reds must not exchange destinations; wrong colours still take
 * the authored repulsion branch. No synthetic contact or bit write. */
int oso_key_reject_candidate(void *actor,void *target,unsigned long mask)
{
    OsoPlumKeyTurn *t=oso_key_turn;
    HIE_tdstSuperObject *so=target;
    AI_tdstMind *m;
    int i,socket;
    const OsoPlumKeyProfile *p;
    if (!t || t->actor!=actor || !t->key || t->hero || t->socket || !so || actor==target)
        return 0;
    p=oso_plum_key_profiles+(t->key-oso_plum_keys);
    if (mask==(1ul<<28) && !p->enabled) return oso_key_gate(so)!=OSO_KEY_TRIGGER;
    if (mask!=(1ul<<30) && mask!=(1ul<<5)) return 0;
    i=oso_key_index(so,&socket);
    if (i<0 || !socket || so->hFatherDyn!=gp_stDynamicWorld ||
        !(oso_std(so)->ucMiscFlags&GAM_C_Active) || !oso_key_host()) return 1;
    m=oso_key_mind(so);
    if (!oso_key_mode(m,oso_plum_key_profiles+i,1)) return 1;
    /* A pending pickup cannot also consume the ball on this turn.
     * R2 still owns its wait. After R2 -> R1 the projectile is autonomous. */
    if ((mask==(1ul<<5) || t->key->phase) &&
        (t->key->phase!=OSO_KEY_RELEASE || !oso_key_bound(t->key))) return 1;
    if (p!=oso_plum_key_profiles+i)
        return mask==(1ul<<5) || p->colour==oso_plum_key_profiles[i].colour ||
            oso_key_byte(m,3,0)==p->colour;
    return oso_key_byte(m,3,0)!=p->colour || (oso_std(so)->ulCustomBits&(1ul<<27))!=0;
}

/* Verify the actual M5/M4 invoked from rule one, including both native
 * destinations. The interpreter has already checked time and velocity. */
static int oso_key_contact_tree(AI_tdstMind *m,AI_tdstNodeInterpret *after,unsigned zone)
{
    AI_tdstNodeInterpret *root=oso_key_root(m->p_stIntelligence),*call,*body;
    AI_tdstMacro *macro;
    int rule=oso_barrel_rule(m->p_stIntelligence);
    tdstEngineObject *main=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor);
    if (!root || (rule!=3 && rule!=5) || (zone!=1 && !(zone==2 && rule==3)) ||
        oso_barrel_rule(m->p_stReflex)!=1) return 0;
    call=root+9+zone;
    if (call->eType!=39 || call->ucDepth!=3 || !(macro=call->uParam.p_stMacro) ||
        !AI_M_GetMacroInitTree(macro) || !(body=AI_M_GetNodeInterpret(AI_M_GetMacroInitTree(macro))) ||
        after!=body+14+zone) return 0;
    return OSO_KEY_NODE(after-5,4,1,15) && OSO_KEY_NODE(after-4,5,0,11) &&
        OSO_KEY_NODE(after-3,5,12,1) && after[-2].eType==23 && after[-2].ucDepth==5 &&
        after[-2].uParam.p_stEngObjValue==main && OSO_KEY_NODE(after-1,5,12,(long)zone) &&
        OSO_KEY_NODE(after,2,0,8) && OSO_KEY_NODE(after+1,3,2,11) &&
        OSO_KEY_NODE(after+2,4,2,12) && after[3].eType==23 && after[3].ucDepth==5 &&
        after[3].uParam.p_stEngObjValue==main && OSO_KEY_NODE(after+4,5,11,80) &&
        OSO_KEY_NODE(after+5,4,12,3-(long)zone) && OSO_KEY_NODE(after+6,3,2,11) &&
        OSO_KEY_NODE(after+7,4,2,12) && after[8].eType==23 && after[8].ucDepth==5 &&
        after[8].uParam.p_stEngObjValue==main && OSO_KEY_NODE(after+9,5,11,59) &&
        OSO_KEY_NODE(after+10,4,0,11) && after[11].eType==8 && !after[11].ucDepth;
}

/* Cond.c, at the actual character/character ZDE call. One native query
 * per eligible seat, P1 first. No distance heuristic or expression replay. */
int oso_plum_key_zde(void *actor,void *tree,void *one,void *two,unsigned a,unsigned b,long *result)
{
    OsoPlumKeyTurn *t=oso_key_turn;
    OsoPlumKey *k;
    unsigned seat;
    if (!t || actor!=t->actor || t->socket || t->hero || !t->key) return 0;
    k=t->key;
    *result=0;
    if (!oso_key_host() || one!=actor || two!=g_stEngineStructure.g_hMainActor || !two ||
        a!=1 || k->phase || !oso_key_contact_tree(oso_key_mind(one),tree,b) ||
        !(oso_std(t->actor)->ulCustomBits&GAM_C_CustBitCollectable) ||
        oso_control_sequence() || oso_party_paused() || oso_scene_active() ||
        oso_team_wipe() || oso_reconnecting()) return 1;
    for (seat=1;seat<=4;++seat) {
        HIE_tdstSuperObject *hero=oso_player_actor(seat);
        OsoPlumKey contact;
        if (!oso_key_candidate(seat,b)) continue;
        contact=(OsoPlumKey){gp_stDynamicWorld,t->actor,hero,HIE_fn_hGetSuperObjectObject(hero),
            oso_owner_id(seat-1),oso_actor_generation(seat),seat,OSO_KEY_CONTACT,3-b};
        if (!fn_bThisZdeFromOneVsThisZdeFromTwo(t->actor,0,1,hero,0,(unsigned char)b)) continue;
        if (!oso_key_bound(&contact)) break;
        if (oso_plum_watch.key==k) oso_plum_watch.key=NULL;
        *k=contact;
        t->write=(AI_tdstNodeInterpret *)tree+1;
        *result=1;
        break;
    }
    return 1;
}

/* Disallow a stale hero (including a late clone of a carrying template)
 * from sending commands to another lease's ball. M51 is a real drop and
 * is allowed from R13/I10, not just from the I29 throw animation. */
static int oso_key_hero_skip(OsoPlumKeyTurn *t,AI_tdstNodeInterpret *n)
{
    AI_tdstMind *m;
    HIE_tdstSuperObject *item;
    int i,accept=n->eType==39 && n->ucDepth==1,ultra=n->eType==2 && n->uParam.lValue==24;
    if (!accept && ((!ultra && !(n->eType==4 && n->uParam.lValue==200)) ||
        n[1].eType!=11 || n[1].uParam.lValue!=59 || (ultra && n[2].eType!=4))) return 0;
    m=oso_key_mind(t->actor);
    item=oso_key_item(m);
    if (!item) return 0;
    if (accept) {
        AI_tdstNodeInterpret *root=oso_key_root(m->p_stIntelligence);
        int rule=oso_barrel_rule(m->p_stIntelligence);
        if (!root || !oso_key_byte(m,115,80) ||
            !((rule==2 && (n==root+84 || n==root+88)) || (rule==7 && n==root+19) ||
              (rule==19 && n==root+3) || (rule==37 && n==root+42) ||
              (rule==43 && (n==root+3 || n==root+7)))) return 0;
    }
    for (i=0;i<OSO_KEY_COUNT;++i) {
        OsoPlumKey *k=oso_plum_keys+i;
        if (item!=k->ball) continue;
        if (k->hero!=t->actor || !oso_key_bound(k) || k->phase==OSO_KEY_RELEASE) return 1;
        if (accept) return k->phase!=OSO_KEY_TAKE || oso_key_byte(m,115,80)!=(int)k->request;
        if (ultra && n[2].uParam.lValue==174 && n[3].eType==12 && n[3].uParam.lValue==8 &&
            n[4].eType==12) {
            if (!n[4].uParam.lValue && (k->phase!=OSO_KEY_TAKE ||
                oso_barrel_rule(m->p_stIntelligence)!=29 || oso_barrel_rule(m->p_stReflex)!=13))
                return 1;
            t->key=k;
            t->bit8=n[4].uParam.lValue ? 1 : -1;
        }
    }
    return 0;
}

int oso_plum_key_skip(void *actor,void *node)
{
    OsoPlumKeyTurn *t=oso_key_turn;
    AI_tdstNodeInterpret *n=node;
    if (!t || t->actor!=actor || t->socket || t->approach) return 0;
    if (t->hero) return oso_key_hero_skip(t,n);
    if (t->write && (n==t->write || n==t->write+5)) {
        AI_tdstMind *m=oso_key_bound(t->key);
        return !m || t->key->phase!=OSO_KEY_CONTACT ||
            oso_key_byte(m,115,80)!=(n==t->write ? 0 : (int)t->key->request);
    }
    if (OSO_KEY_NODE(n,1,4,158)) {
        AI_tdstMind *m=oso_key_mind(t->actor);
        if (t->key->phase!=OSO_KEY_HELD || !oso_key_bound(t->key) ||
            oso_barrel_rule(m->p_stIntelligence)!=4 || oso_barrel_rule(m->p_stReflex)!=2 ||
            n!=oso_key_root(m->p_stIntelligence) || n[1].eType!=23 || n[1].ucDepth!=2 ||
            n[1].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
            !OSO_KEY_NODE(n+2,2,18,14)) return 1;
        t->module=n+1;
    }
    return 0;
}

void *oso_plum_key_ref(void *actor,void *node,void *original)
{
    OsoPlumKeyTurn *t=oso_key_turn;
    AI_tdstNodeInterpret *n=node,*root;
    AI_tdstMind *m;
    OsoPlumKey *k;
    unsigned seat;
    int rule;
    if (!t || actor!=t->actor || t->hero || !original || !g_stEngineStructure.g_hMainActor ||
        original!=HIE_fn_hGetSuperObjectObject(g_stEngineStructure.g_hMainActor) ||
        n->eType!=23 || n->uParam.p_stEngObjValue!=original) return original;
    k=t->key;
    m=oso_key_mind(t->actor);
    rule=oso_barrel_rule(m->p_stIntelligence);
    root=oso_key_root(m->p_stIntelligence);
    if (t->approach) return rule==3 && root && n==root+3 ? t->approach : original;
    if (t->socket) {
        /* #73/#35 still sample d9 during the ball's R2 FrozenWait(1).
         * Keep the same thrower for those two operands until R2 exits. */
        if (rule==2 && root && (n==root+13 || n==root+18) && OSO_KEY_NODE(n+1,6,11,9) &&
            (k->phase==OSO_KEY_HELD || (k->phase==OSO_KEY_RELEASE &&
             !_stricmp(g_stEngineStructure.szLevelName,"Plum_10"))) &&
            oso_key_bound(k)) return k->object;
        return original;
    }
    /* The outer IfNot(d9==8) gates both search macros. Every actual
     * candidate must also pass this test in oso_key_candidate. */
    if ((rule==3 || rule==5) && root && n==root+6 && OSO_KEY_NODE(n+1,5,11,9) &&
        OSO_KEY_NODE(n+2,4,12,8) && !k->phase) {
        for (seat=1;seat<=4;++seat) if (oso_key_candidate(seat,rule==3 ? 2 : 1)) {
            HIE_tdstSuperObject *hero=oso_player_actor(seat);
            return HIE_fn_hGetSuperObjectObject(hero);
        }
    }
    if (!oso_key_bound(k)) return original;
    if ((t->write && (n==t->write+2 || n==t->write+7)) || n==t->module) return k->object;
    if (oso_barrel_rule(m->p_stReflex)==2 && (root=oso_key_root(m->p_stReflex)) &&
        (n==root+19 || n==root+31 || n==root+116 || n==root+121 || n==root+125 || n==root+133))
        return k->object;
    return original;
}
#undef OSO_KEY_NODE

/* The module copy observer is downstream of the real channel lookup
 * and matrix copy. Only a successful I4 copy publishes WORLD carry. */
static void oso_plum_key_copy(void *child,void *owner)
{
    OsoPlumKeyTurn *t=oso_key_turn;
    OsoPlumKey *k;
    unsigned id;
    if (!t || !t->module || child!=t->actor || !(k=t->key) || k->hero!=owner ||
        k->phase!=OSO_KEY_HELD || !oso_key_bound(k)) return;
    id=oso_plum_key_profiles[k-oso_plum_keys].ball;
    oso_modules[k->seat-1]=(OsoModuleHold){GAM_g_ulEngineTrameNumber,id,k->lease};
    if (oso_plum_retry_binding==k) oso_plum_retry_copied=1;
    oso_carry_status(&oso_carried,id,k->seat);
}

static void oso_key_finish(OsoPlumKeyTurn *t)
{
    OsoPlumKey *k=t->key;
    AI_tdstMind *m;
    int collectable;
    if (!k || !k->phase || t->socket) return;
    /* M51 clears d59 AFTER the bit/collider commands. The lease must
     * still match; a cleared mailbox is expected for this native drop. */
    m=t->bit8>0 ? oso_key_identity(k) : oso_key_bound(k);
    if (!m) { oso_key_cancel(k); return; }
    collectable=!!(oso_std(k->ball)->ulCustomBits&GAM_C_CustBitCollectable);
    if (t->hero) {
        if (t->bit8<0 && !collectable) k->phase=OSO_KEY_HELD;
        if (t->bit8>0 && collectable) {
            oso_key_unpublish(k);
            k->phase=OSO_KEY_RELEASE;
        }
    } else if (k->phase==OSO_KEY_CONTACT) {
        if (oso_key_item(m)==k->ball && oso_key_byte(m,115,80)==(int)k->request)
            k->phase=OSO_KEY_TAKE;
        else oso_key_cancel(k);
    } else if (k->phase==OSO_KEY_RELEASE && oso_barrel_rule(oso_key_mind(k->ball)->p_stReflex)==1)
        oso_key_cancel(k);
}

static void oso_plum_key_react(HIE_tdstSuperObject *so)
{
    OsoPlumKeyTurn turn={0},*previous=oso_key_turn;
    OsoPlumKey *k;
    AI_tdstMind *m;
    int i,gate;
    if (oso_plum_watched_actor(so)) oso_plum_watch.key=NULL;
    if (!oso_key_level() ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) goto ordinary;
    i=oso_key_index(so,&turn.socket);
    gate=oso_key_gate(so);
    if (oso_seat()) {
        if (i>=0 || gate) return; /* The host alone runs this puzzle. */
        goto ordinary;
    }
    if (!oso_key_host()) goto ordinary;
    if (gate==OSO_KEY_TRIGGER && (m=oso_key_mind(so)) && oso_barrel_rule(m->p_stIntelligence)==3) {
        if (!(turn.approach=oso_key_approach(so,m))) return;
    } else if (i<0) {
        if (so!=g_stEngineStructure.g_hMainActor && !oso_interaction_seat(so)) goto ordinary;
        turn.hero=1;
    } else {
        const OsoPlumKeyProfile *p=oso_plum_key_profiles+i;
        turn.key=k=oso_plum_keys+i;
        m=oso_key_mind(so);
        if (!m || so->hFatherDyn!=gp_stDynamicWorld || !(oso_std(so)->ucMiscFlags&GAM_C_Active))
            return;
        if (turn.socket) {
            if (oso_barrel_rule(m->p_stIntelligence)!=2 ||
                oso_key_byte(m,3,0)!=p->colour || !oso_key_mode(m,p,1)) goto ordinary;
        } else {
            if (!oso_key_mode(m,p,0) ||
                !oso_mushroom_table(m->p_stIntelligence,5) ||
                !oso_mushroom_table(m->p_stReflex,3)) return;
            if (k->ball!=so || k->world!=gp_stDynamicWorld) {
                oso_key_cancel(k);
                k->world=gp_stDynamicWorld;
                k->ball=so;
            }
            if (k->seat && (!oso_key_bound(k) || oso_barrel_rule(m->p_stIntelligence)==1))
                oso_key_cancel(k);
            if (k->phase==OSO_KEY_TAKE) {
                AI_tdstMind *h=oso_key_mind(k->hero);
                if (!oso_key_byte(h,115,80) && oso_barrel_rule(h->p_stIntelligence)!=29)
                    oso_key_cancel(k);
            }
            /* A departed carrier is not a request to attach to P1. Only
             * a real release can resume R2, including across its Wait. */
            if ((oso_barrel_rule(m->p_stIntelligence)==4 || oso_barrel_rule(m->p_stReflex)==2 ||
                  (oso_barrel_rule(m->p_stIntelligence)!=1 && oso_barrel_rule(m->p_stReflex)==1 &&
                  !(oso_std(so)->ulCustomBits&GAM_C_CustBitCollectable))) &&
                k->phase!=OSO_KEY_HELD && k->phase!=OSO_KEY_RELEASE) return;
        }
    }
    turn.actor=so;
    oso_key_turn=&turn;
    oso_plum_key_running=so;
    oso_combat_react(so);
    oso_key_finish(&turn);
    oso_key_turn=previous;
    oso_plum_key_running=previous ? previous->actor : NULL;
    return;
ordinary:
    oso_combat_react(so);
}
#else
#define oso_plum_key_react oso_combat_react
#define oso_plum_key_tick() ((void)0)
#endif
#endif

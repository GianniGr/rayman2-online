#ifndef OSO_SCALING_H
#define OSO_SCALING_H
#include "oso_scale_types.h"
#include "oso_scale_policy.h"
extern unsigned oso_party_size(void);
extern unsigned oso_combat_roster(void);

#ifdef OSO_PIRATE_WORLD
typedef struct {
    HIE_tdstSuperObject *so,*root,*idle;
    tdstEngineObject *object;
    void *data,*sector,*hero;
    uint64_t lease;
    unsigned long epoch,visit,tick,trame;
    int seat;
    unsigned char hp,maximum,base;
    char map[sizeof g_stEngineStructure.szLevelName];
} OsoProxyReceipt;
#endif

typedef struct {
    long family, model, id;
    MS_tdxHandleToStandardGame actor;
    OsoScaleState stats;
    unsigned char native_ceiling, previous_ceiling, party;
    unsigned long replica_epoch;
#ifdef OSO_PIRATE_WORLD
    OsoProxyReceipt proxy;
#endif
} OsoScaleEntry;

/* Only stable level actors. A full table fails closed. */
static OsoScaleEntry oso_scales[1024];
static void oso_scale_level(void)
{
    static char name[sizeof g_stEngineStructure.szLevelName];
    static HIE_tdstSuperObject *root;
    static unsigned long last;
    const char *level=g_stEngineStructure.szLevelName;
    if (root!=gp_stDynamicWorld || strncmp(level,name,sizeof name) ||
        GAM_g_ulEngineTrameNumber<last) {
        memset(oso_scales,0,sizeof oso_scales);
        root=gp_stDynamicWorld;
        memcpy(name,level,sizeof name);
    }
    last=GAM_g_ulEngineTrameNumber;
}
static OsoScaleEntry *oso_scale_record(MS_tdxHandleToStandardGame s)
{
    unsigned i;
    for (i=0;i<1024;++i) {
        OsoScaleEntry *e=&oso_scales[(s->otObjectPersonalType+i)&1023];
        if (e->actor && e->id!=s->otObjectPersonalType) continue;
        if (e->actor!=s || e->family!=s->otObjectFamilyType || e->model!=s->otObjectModelType) {
            memset(e,0,sizeof *e);
            e->id=s->otObjectPersonalType;
            e->family=s->otObjectFamilyType;
            e->model=s->otObjectModelType;
            e->actor=s;
            e->native_ceiling=e->previous_ceiling=s->ucHitPointsMaxMax;
        }
        if (s->ucHitPointsMaxMax!=e->previous_ceiling)
            e->native_ceiling=e->previous_ceiling=s->ucHitPointsMaxMax;
        return e;
    }
    return NULL;
}

/* Only a known scripted actor with a verified host pool can be awakened
 * outside its normal sector. Never infer a fight or resurrect a local death. */
int oso_boss_pool(long id,const char *family,const char *model,int hp,int maximum)
{
    const char *map=g_stEngineStructure.szLevelName;
    unsigned base;
    if (id<=0 || hp<=0 || oso_scale_type(map,id-1,family,model)!=2) return 0;
    base=oso_script_max(map,id-1,family,model);
    return base && oso_scale_valid_replica(base,0,hp,maximum);
}

int oso_boss_can_wake(void *actor)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s=oso_std(so);
    OsoScaleEntry *e;
    if (!oso_seat() || !s || (s->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))) return 0;
    oso_scale_level();
    e=oso_scale_record(s);
    if (!s->ucHitPoints && s->ucHitPointsMax) {
        /* Helic_30 can initialize its 30 maximum before setting current
         * HP. Only the exact pre-fight state may wake on a live host pool. */
        char family[16],model[16];
        if (!e || e->stats.previous_max || s->ucHitPointsMax!=30 ||
            s->otObjectPersonalType!=13 || strcmp(g_stEngineStructure.szLevelName,"Helic_30")) return 0;
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        return oso_script_max("Helic_30",13,family,model)==30;
    }
    return e && (!e->stats.previous_max || (e->stats.previous_hp && s->ucHitPoints));
}

/* Paired WORLD evidence is scoped to the currently loaded guest map.
 * The native frame counter need not match the host's network tick. */
int oso_enemy_frame(unsigned long tick)
{
    static unsigned long accepted_epoch,accepted_tick;
    static void *accepted_root;
    unsigned long epoch=oso_snapshot_epoch();
    const char *map=oso_level();
    if (!oso_seat() || !tick || tick!=oso_snapshot_tick() || !epoch ||
        !map || !*map || _stricmp(map,g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    /* ACTIVE and lease changes can invalidate motion before a fresh WORLD
     * arrives. Re-rendering the old tick cannot certify a new guest life. */
    if (accepted_root==gp_stDynamicWorld && accepted_epoch!=epoch && tick==accepted_tick) return 0;
    accepted_epoch=epoch;
    accepted_tick=tick;
    accepted_root=gp_stDynamicWorld;
    return 1;
}

#ifdef OSO_PIRATE_WORLD
static unsigned oso_spider_profile(MS_tdxHandleToStandardGame st,long id,
                                   unsigned spawn,unsigned ceiling)
{
    static const struct {
        const char *map;
        int id,family,model,reset;
        unsigned spawn,ceiling,base;
    } sites[]={
        {"Morb_00",25,16,20,OI_WhenPlayerIsDead,2,2,1},
        {"Morb_00",28,16,20,OI_Always,3,3,6},
        {"Morb_00",41,16,20,OI_WhenPlayerIsDead,7,7,6},
        {"Morb_00",45,16,20,OI_WhenPlayerIsDead,7,7,6},
        {"Morb_00",78,16,20,OI_WhenPlayerIsDead,0,0,1},
        {"Morb_00",79,16,20,OI_WhenPlayerIsDead,0,0,1},
        {"Morb_00",80,16,20,OI_WhenPlayerIsDead,0,0,1},
        {"Morb_10",104,31,45,OI_WhenMapJustLoaded,10,0,6},
        {"Plum_20",30,21,26,OI_WhenPlayerIsDead,0,0,1},
        {"Plum_20",43,21,26,OI_WhenPlayerIsDead,0,0,1},
        {"Plum_20",50,21,26,OI_WhenPlayerIsDead,0,0,1}
    };
    const char *map=g_stEngineStructure.szLevelName;
    unsigned i;
    for (i=0;i<sizeof sites/sizeof sites[0];++i)
        if (id==sites[i].id && st->otObjectFamilyType==sites[i].family &&
            st->otObjectModelType==sites[i].model &&
            st->eInitFlagWhenDeadOrTaken==sites[i].reset &&
            spawn==sites[i].spawn && ceiling==sites[i].ceiling && !strcmp(map,sites[i].map)) break;
    if (i==sizeof sites/sizeof sites[0]) return 0;
    return sites[i].base;
}

/* Only look up an existing slot. Never rebind, allocate or adjust a
 * ceiling while deciding whether an inactive actor can be retired. */
static OsoScaleEntry *oso_proxy_record(long personal)
{
    for (unsigned i=0;i<1024;++i) {
        OsoScaleEntry *e=&oso_scales[(personal+i)&1023];
        if (!e->actor) break;
        if (e->id==personal) return e;
    }
    return NULL;
}

/* #73 can share the retirement receipt, never proxy AI or wake authority.
 * The host and guest can independently carry UselessCulling (bit 5). */
static int oso_plum_receipt_site(const OsoEntity *row)
{
    return row->id==73 && !strcmp(g_stEngineStructure.szLevelName,"Plum_20") &&
        !strcmp(row->family,"araignee") && !strcmp(row->model,"ARG_Araignee");
}

static int oso_receipt_flags(const OsoEntity *row,int flags,int expected)
{
    return flags==expected ||
        (flags==(expected|GAM_C_UselessCulling) && oso_plum_receipt_site(row));
}

/* PC profiles: the saved spawn and original ceiling identify the site.
 * The ordinary scaler can also accept a tier shared by both bases. */
static int oso_proxy_profile(const OsoEntity *row,OsoScaleEntry *e,MS_tdxHandleToStandardGame s)
{
    const char *map=g_stEngineStructure.szLevelName;
    unsigned spawn=s->ucSaveHitPointsMax,base;
    int zone=!strcmp(map,"Chase_22") || !strcmp(map,"Learn_31") ?
        OI_WhenPlayerGoOutOfActionZone : OI_NeverBackWhenTaken;
    if (e->actor!=s || e->id!=s->otObjectPersonalType || e->id+1!=row->id ||
        e->family!=s->otObjectFamilyType || e->model!=s->otObjectModelType ||
        e->replica_epoch!=oso_snapshot_epoch() || !e->replica_epoch ||
        s->ucSaveMiscFlags!=GAM_C_Activable || s->eInitFlagWhenOutOfZone!=zone ||
        (s->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerIsDead &&
         s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded) ||
        s->ucPlatFormType || (s->ulCustomBits&(GAM_C_CustBitProjectile|GAM_C_CustBitRayman|
            GAM_C_CustBitCollectable|GAM_C_CustBitNoAI|GAM_C_CustBitProtection|GAM_C_CustBitNoAnimPlayer)) ||
        oso_script_max(map,e->id,row->family,row->model)) return 0;
    unsigned permissions=oso_enemy_permissions(map,e->id,row->family,row->model);
    if (oso_plum_receipt_site(row)) {
        if (permissions!=(OSO_POSE|OSO_BOSS_ACTOR) || row->pose_site ||
            e->family!=21 || e->model!=26 || e->native_ceiling || spawn ||
            s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded || s->ucTooFarLimit!=70 ||
            !(s->ulCustomBits&GAM_C_CustBitFightable)) return 0;
        base=6;
    } else if (!(permissions&OSO_PROXY_AI)) return 0;
    else if (!strcmp(row->family,"araignee") && !strcmp(row->model,"ARG_Araignee")) {
        base=oso_spider_profile(s,row->id,spawn,e->native_ceiling);
    } else {
        if (s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded || e->native_ceiling!=spawn ||
            (row->id==53 && !strcmp(map,"Bast_20"))) return 0;
        base=oso_pirate_pool(map,e->id,row->family,row->model,e->family,e->model,spawn);
    }
    return base && s->ucSaveHitPoints==((row->id==28 && !strcmp(map,"GLob_20")) ? 5 : spawn) &&
        (e->stats.base==base || e->stats.base==spawn) && e->stats.previous_max==row->maximum &&
        e->stats.previous_max==s->ucHitPointsMax && e->stats.previous_hp==s->ucHitPoints &&
        e->previous_ceiling==s->ucHitPointsMaxMax &&
        e->previous_ceiling==oso_scaled_ceiling(e->native_ceiling,e->stats.previous_max) &&
        oso_scale_valid_replica(base,e->native_ceiling,s->ucHitPoints,row->maximum) &&
        oso_scale_valid_replica(e->stats.base,e->native_ceiling,s->ucHitPoints,row->maximum);
}

/* Resolve from the live lists before inspecting any retained pointers. */
static HIE_tdstSuperObject *oso_unique_proxy(const OsoEntity *row,int active)
{
    long id=row->id;
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*found=NULL;
    if (!roots[0] || !roots[1]) return NULL;
    for (int i=0;i<2;++i) {
        for (HIE_tdstSuperObject *so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            if (!s || s->otObjectPersonalType!=id-1) continue;
            tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
            if (found || i!=!active || so->hFatherDyn!=roots[i] || so->hFirstElementDyn ||
                s->h_SuperObject!=so || !obj->h_3dData || !obj->h_SectInfo ||
                HIE_fn_SO_bIsHidden(so) || !oso_receipt_flags(row,s->ucMiscFlags,active ? 14 : 10)) return NULL;
            found=so;
        }
    }
    return found;
}

/* A guest does not read host presence.txt. Bind to the local hero and
 * the full native seat generation returned by the actor service. */
static int oso_proxy_lease(int seat)
{
    return oso_actor_generation(seat) && oso_player_actor(seat) &&
        oso_player_actor(seat)==g_stEngineStructure.g_hMainActor;
}

static int oso_same_receipt(const OsoProxyReceipt *p,HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    int seat=oso_seat();
    return p->tick && p->tick<oso_snapshot_tick() && p->visit==oso_scene_visit() &&
        p->epoch==oso_snapshot_epoch() && p->seat==seat && p->lease==oso_actor_generation(seat) &&
        oso_proxy_lease(seat) && p->hero==oso_player_actor(seat) &&
        p->root==gp_stDynamicWorld && p->idle==gp_stInactiveDynamicWorld &&
        p->so==so && p->object==obj && p->data==obj->h_3dData && p->sector==obj->h_SectInfo &&
        p->trame && p->trame<=GAM_g_ulEngineTrameNumber &&
        !strncmp(p->map,g_stEngineStructure.szLevelName,sizeof p->map);
}

/* Called only after actual active HP acceptance in a fresh complete pair.
 * A later active zero can continue a positive receipt, never create one. */
static void oso_proxy_accepted(HIE_tdstSuperObject *so,const OsoEntity *row)
{
    OsoScaleEntry *e=oso_proxy_record(row->id-1);
    MS_tdxHandleToStandardGame s=oso_std(so);
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    int seat=oso_seat();
    if (!e || e->actor!=s) return;
    OsoProxyReceipt *p=&e->proxy;
    int live=row->hp>0 || (oso_same_receipt(p,so) && p->maximum==row->maximum);
    p->tick=0;
    if (!live || !oso_receipt_flags(row,row->flags,14) || row->interaction || row->cast_pose ||
        row->hp!=s->ucHitPoints || !s->ulLastTrame || s->ulLastTrame!=GAM_g_ulEngineTrameNumber ||
        !oso_proxy_profile(row,e,s) || oso_unique_proxy(row,1)!=so ||
        !oso_proxy_lease(seat) ||
        !oso_scene_visit() || oso_scene_visit()>oso_snapshot_tick()) return;
    *p=(OsoProxyReceipt){so,gp_stDynamicWorld,gp_stInactiveDynamicWorld,obj,
        obj->h_3dData,obj->h_SectInfo,oso_player_actor(seat),oso_actor_generation(seat),
        oso_snapshot_epoch(),oso_scene_visit(),oso_snapshot_tick(),
        s->ulLastTrame,seat,s->ucHitPoints,s->ucHitPointsMax,e->stats.base};
    memcpy(p->map,g_stEngineStructure.szLevelName,sizeof p->map);
}

/* Fresh complete pair, exact inactive shell, unchanged last treatment and
 * accepted tier. The existing native retirement gate still owns the kill. */
static int oso_culled_proxy(const OsoEntity *row)
{
    if (!oso_receipt_flags(row,row->flags,11) || row->hp || row->maximum<=0 || row->interaction ||
        row->cast_pose || row->pose_site || row->id<=0 || row->id>C_AlwaysObjectType) return 0;
    OsoScaleEntry *e=oso_proxy_record(row->id-1);
    if (!e || !e->proxy.tick || e->proxy.maximum!=row->maximum) return 0;
    HIE_tdstSuperObject *so=oso_unique_proxy(row,0);
    int same=so && oso_same_receipt(&e->proxy,so);
    /* A matching terminal claim spends only this boss's receipt. If the
     * shell or lease changed, restoring old pointers cannot revive it. */
    if (oso_plum_receipt_site(row) && !strcmp(e->proxy.map,"Plum_20")) e->proxy.tick=0;
    if (!same) return 0;
    MS_tdxHandleToStandardGame s=oso_std(so);
    return e->proxy.trame==s->ulLastTrame && e->proxy.hp==s->ucHitPoints &&
        e->proxy.base==e->stats.base && oso_proxy_profile(row,e,s);
}

/* The complete WORLD pass has matched the guest map, tick and epoch.
 * A fresh guest may still have the PC spawn pool in an unloaded sector.
 * Verify the fixed local identity before accepting a script tier. Do not
 * allocate a scale entry, write HP, infer death from absence, or wake AI. */
static unsigned oso_late_proxy_base(long id,const char *family,const char *model)
{
    const char *map=g_stEngineStructure.szLevelName;
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    MS_tdxHandleToStandardGame st=NULL;
    int spider=!strcmp(family,"araignee") && !strcmp(model,"ARG_Araignee");
    if ((!spider && strcmp(family,"pirate_sbire")) || !roots[0] || !roots[1] ||
        !(oso_enemy_permissions(map,id-1,family,model)&OSO_PROXY_AI) ||
        !oso_world_line() || oso_reconnecting() || oso_link_stalled() || oso_team_wipe())
        return 0;
    for (int i=0;i<2;++i) {
        for (HIE_tdstSuperObject *so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            if (!s || s->otObjectPersonalType!=id-1) continue;
            if (!i || st || so->hFatherDyn!=roots[1] || s->h_SuperObject!=so ||
                (s->ucMiscFlags&(7|GAM_C_Always|GAM_C_AlwaysActive))!=GAM_C_Activable ||
                s->ucPlatFormType ||
                (s->ulCustomBits&(GAM_C_CustBitProjectile|GAM_C_CustBitRayman|GAM_C_CustBitCollectable)) ||
                (s->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerIsDead &&
                 s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded)) return 0;
            st=s;
        }
    }
    if (!st) return 0;
    /* Morb_00 #25 can still display its spawn maximum after admission.
     * An accepted pool on this same actor must use the receipt path. */
    OsoScaleEntry *prior=oso_proxy_record(st->otObjectPersonalType);
    if (prior && prior->actor==st && prior->stats.previous_max) return 0;
    if (spider) return oso_spider_profile(st,id,st->ucHitPointsMax,st->ucHitPointsMaxMax);
    return oso_pirate_pool(map,id-1,family,model,st->otObjectFamilyType,
                           st->otObjectModelType,st->ucHitPointsMax);
}

#endif

/* A late join can first see GLob_30's spider as 0/9, deactivated but
 * activable again on reset. An omitted or merely culled actor is not dead.
 * Only accept known script pools, never a placeholder 0/0 or a cinematic. */
int oso_dormant_enemy_pool(long id,const char *family,const char *model,
                           unsigned flags,int hp,int maximum)
{
    const char *map=g_stEngineStructure.szLevelName;
    unsigned base;
    if (id<=0 || (flags&(GAM_C_DesactivateAtAll|GAM_C_Active|GAM_C_Always))!=GAM_C_DesactivateAtAll ||
        !(oso_enemy_permissions(map,id-1,family,model)&OSO_POSE)) return 0;
    /* #118 can also despawn #27 directly. Its positive residue is not a
     * combat defeat and can never release the telescope relay. */
    if (oso_bast_guard(map,id-1,family,model))
        return (flags&7u)==3 && maximum==3 && (!hp || (id==27 && hp>0 && hp<=3));
    base=oso_script_max(map,id-1,family,model);
#ifdef OSO_PIRATE_WORLD
    /* Explicit retired 0/N only. Never accept an active death sequence,
     * a script's positive-HP departure, or a zero-maximum placeholder. */
    if (!base && !hp && maximum>0 && (flags&(7|GAM_C_AlwaysActive))==3)
        base=oso_late_proxy_base(id,family,model);
#endif
    if (!base || !oso_scale_valid_replica(base,0,hp,maximum)) return 0;
    /* Helic_30 I2/3/4 subtract 13 each. The third reaction enters I7
     * regardless of scaled HP. Accept the exact fixed-tier residue only
     * on an explicit host deactivation; this is not a kill or progress. */
    return !hp || (!strcmp(map,"Helic_30") && id==14 && hp==maximum-3*13);
}

/* During a disconnect #14 keeps the fraction at the last actual hit.
 * The display can change tier again during I7. Enumerate the four legal
 * maxima at each hit; intervening changes never feed rounded HP back in.
 * A possible residue alone is ambiguous: the caller also needs the host
 * removal and its same-frame CELLS bit. */
int oso_guardian_rebased_pool(int hp,int maximum)
{
    unsigned a,b,c;
    if (hp<=0 || !oso_scale_valid_replica(30,0,hp,maximum)) return 0;
    for (a=30;a<=75;a+=15) for (b=30;b<=75;b+=15) {
        unsigned second=((a-13)*b+a/2)/a-13;
        for (c=30;c<=75;c+=15) {
            unsigned before=(second*c+b/2)/b;
            if (before>13 && ((before-13)*(unsigned)maximum+c/2)/c==(unsigned)hp) return 1;
        }
    }
    return 0;
}

static OsoScaleEntry *oso_scale_match(HIE_tdstSuperObject *so,char family[16],char model[16])
{
    MS_tdxHandleToStandardGame s;
    if (!so || so==g_stEngineStructure.g_hMainActor ||
        so==oso_player_actor(1) || so==oso_player_actor(2) ||
        so==oso_player_actor(3) || so==oso_player_actor(4)) return NULL;
    s=oso_std(so);
    if (!s ||
        s->otObjectPersonalType<0 || s->otObjectPersonalType>=C_AlwaysObjectType ||
        s->otObjectFamilyType<0 || s->otObjectModelType<0 ||
        !(s->ucMiscFlags&GAM_C_Active) ||
        (s->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        (s->ulCustomBits&(GAM_C_CustBitProjectile|GAM_C_CustBitRayman|GAM_C_CustBitCollectable)) ||
        HIE_fn_SO_bIsSuperimposed(so)) return NULL;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (oso_bast_guard(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model)) {
        /* 15/0 before I1. Never feed either guard into host scaling. */
        if (!oso_seat() || s->otObjectFamilyType!=18 || s->otObjectModelType!=25 ||
            (s->ucHitPointsMax ? s->ucHitPointsMax!=3 || s->ucHitPoints>3 :
             s->ucHitPoints && s->ucHitPoints!=15)) return NULL;
        return oso_scale_record(s);
    }
    if (!oso_scale_type(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model)) return NULL;
    if ((!s->ucHitPointsMax || s->ucHitPoints>s->ucHitPointsMax) && (!oso_seat() ||
        !oso_script_max(g_stEngineStructure.szLevelName,s->otObjectPersonalType,family,model))) return NULL;
    return oso_scale_record(s);
}

static void oso_scale_write(OsoScaleEntry *e,unsigned hp,unsigned maximum)
{
    MS_tdxHandleToStandardGame s=e->actor;
    unsigned ceiling=oso_scaled_ceiling(e->native_ceiling,maximum);
    if (ceiling!=s->ucHitPointsMaxMax)
        fn_vStandardGameSetHitPointsMaxMax(s,(unsigned char)ceiling);
    e->previous_ceiling=(unsigned char)ceiling;
    if (maximum!=s->ucHitPointsMax)
        fn_vStandardGameSetHitPointsMax(s,(unsigned char)maximum);
    if (hp!=s->ucHitPoints)
        fn_vStandardGameSetHitPoints(s,(unsigned char)hp);
}

/* GLob_10 sets 3/3 -> 6/6 in a script. With three players that first
 * tier is already 6/6. A confirmed script write establishes a new native
 * base even when the displayed byte is unchanged. */
void oso_scale_native_max(void *actor,unsigned value)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame s=oso_std(so);
    OsoScaleEntry *e;
    char family[16],model[16];
    if (value!=6 || !s || s->otObjectPersonalType!=30 ||
        strcmp(g_stEngineStructure.szLevelName,"GLob_10") || oso_seat()) return;
    oso_scale_level();
    e=oso_scale_match(so,family,model);
    if (e && e->stats.base==3 && e->stats.previous_max==value &&
        oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model)==value)
        memset(&e->stats,0,sizeof e->stats);
}

/* Called by checkpoint restore after it resolves all fixed enemy identities.
 * Recreate the projection from the checkpoint's own HP fraction. Reusing the
 * rounded HP written for today's party as tomorrow's input can grant health. */
void oso_restore_enemy_fraction(void *standard_game,unsigned hp,unsigned maximum)
{
    MS_tdxHandleToStandardGame s=standard_game;
    OsoScaleEntry *e;
    unsigned projected;
    if (oso_seat() || !s || !hp || !maximum || hp>maximum || maximum>255 ||
        !s->ucHitPointsMax || s->otObjectPersonalType<0 ||
        s->otObjectPersonalType>=C_AlwaysObjectType) return;
    oso_scale_level();
    projected=(hp*s->ucHitPointsMax+maximum/2u)/maximum;
    if (!projected) projected=1;
    fn_vStandardGameSetHitPoints(s,(unsigned char)projected);
    /* Inactive actors can be restored before their first scale pass. */
    e=oso_scale_record(s);
    if (!e) return;
    if (!e->stats.base || s->ucHitPointsMax!=e->stats.previous_max)
        e->stats.base=s->ucHitPointsMax;
    e->stats.numerator=(unsigned char)hp;
    e->stats.denominator=(unsigned char)maximum;
    e->stats.previous_hp=(unsigned char)projected;
    e->stats.previous_max=s->ucHitPointsMax;
}

/* Caller has already matched wire ID, model and family on this map. The
 * client accepts only an allowed tier of the local actor's original maximum. */
int oso_apply_scaled_hp(void *actor,int hp,int maximum)
{
    char family[16],model[16];
    MS_tdxHandleToStandardGame s;
    OsoScaleEntry *e;
    if (!oso_seat()) return 0;
    oso_scale_level();
    e=oso_scale_match((HIE_tdstSuperObject *)actor,family,model);
    if (!e) return 0;
    s=e->actor;
    if (oso_bast_guard(g_stEngineStructure.szLevelName,e->id,family,model) &&
        (maximum!=3 || hp<0 || hp>3 || (s->ucHitPointsMax==3 && !s->ucHitPoints && hp))) return 0;
    if (!e->stats.base || s->ucHitPointsMax!=e->stats.previous_max) {
        unsigned base=s->ucHitPointsMax;
        if (!base) base=oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model);
        e->stats.base=(unsigned char)base;
    }
    /* Helic_30 can already have a local 0/30 while the host still
     * publishes 0/0. Correct this pre-fight interval only before any
     * real pool has been accepted. Never roll back live or dead HP. */
    if (!hp && !maximum && !s->ucHitPoints && !e->stats.previous_max &&
        e->stats.base && e->stats.base==oso_script_max(g_stEngineStructure.szLevelName,
                                                      e->id,family,model)) {
        oso_scale_write(e,0,0);
        return 1;
    }
    /* A confirmed death is final. A script-initialized enemy can start
     * locally at zero only on its very first validated host update. */
    if (!s->ucHitPoints && hp && (e->stats.previous_max ||
        e->stats.base!=oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model))) return 0;
    if (!oso_scale_valid_replica(e->stats.base,e->native_ceiling,hp,maximum)) {
        unsigned initialized=oso_script_max(g_stEngineStructure.szLevelName,e->id,family,model);
        if (!initialized || !oso_scale_valid_replica(initialized,e->native_ceiling,hp,maximum)) return 0;
        e->stats.base=(unsigned char)initialized;
    }
    oso_scale_write(e,(unsigned)hp,(unsigned)maximum);
    e->stats.previous_hp=(unsigned char)hp;
    e->stats.previous_max=(unsigned char)maximum;
    e->replica_epoch=oso_snapshot_epoch();
    return 1;
}

#ifdef OSO_PIRATE_WORLD
/* P506: consume a committed tick just once, including rejected frames.
 * The existing enemy_frame check has already matched epoch, map and tick. */
static int oso_pirate_frame(const char *line,unsigned long tick,long partial,int seat)
{
    static unsigned long epoch,last;
    static HIE_tdstSuperObject *root;
    unsigned long visit=oso_snapshot_epoch();
    if (!gp_stDynamicWorld || !line || line!=oso_world_line() || !visit || !tick ||
        tick!=oso_snapshot_tick() || seat<1 || seat>4 || seat!=oso_seat()) return 0;
    if (root==gp_stDynamicWorld && epoch==visit && tick<=last) return 0;
    root=gp_stDynamicWorld;
    epoch=visit;
    last=tick;
    return !partial && (oso_roster()&oso_active_roster()&~(unsigned)oso_dead()&(1u<<(seat-1))) &&
        oso_actor_generation(seat) && !oso_control_sequence() &&
        !g_stEngineStructure.xDemoMode && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu &&
        !oso_link_stalled() && !oso_party_paused() && !oso_reconnecting() && !oso_completed() &&
        !oso_team_wipe() && !oso_encounter_held() && !oso_scripted_entry() &&
        oso_scene_current(tick) && !oso_scene_active() && oso_encounter_kind()==OSO_FREE_PLAY;
}

/* Active WORLD only. ARG_Araignee I1.1 uses d2 < 1.0 to choose
 * 1 or 6 HP. I1.2 copies current to maximum. The guest vetoes the
 * first write and may still hold the original PC pool or 0/0. */
static unsigned oso_spider_base(HIE_tdstSuperObject *so,MS_tdxHandleToStandardGame st,
                                const OsoEntity *row,unsigned spawn,unsigned ceiling,int plum)
{
    int phase;
    unsigned base;
    if (strcmp(row->model,"ARG_Araignee") || row->hp<=0 ||
        (st->ucHitPointsMax ? (!st->ucHitPoints || st->ucHitPoints>st->ucHitPointsMax)
                            : st->ucHitPoints!=0)) return 0;
    base=plum ? 6 : oso_spider_profile(st,row->id,spawn,ceiling);
    if (!base) return 0;
    phase=OSO_GRAPPLE_PHASE(so);
    if (!((phase>=2 && phase<=4) || phase==7 || phase==9)) return 0;
    return base;
}


/* Only reached after WORLD has matched the active fixed actor and the
 * normal guest policy has refused this pool. No dormant or script grants. */
static int oso_pirate_start(HIE_tdstSuperObject *so,const OsoEntity *row)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    OsoScaleEntry *pool;
    unsigned spawn,base;
    int phase,frh,plum=0,spider=!strcmp(row->family,"araignee");
    if (!st || !oso_seat() || !oso_snapshot_epoch() || !gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || st->h_SuperObject!=so ||
        row->id!=st->otObjectPersonalType+1 || (!spider && strcmp(row->family,"pirate_sbire")) ||
        row->interaction || row->cast_pose || st->ucPlatFormType || HIE_fn_SO_bIsHidden(so) ||
        (!spider && st->eInitFlagWhenDeadOrTaken==OI_Always) ||
        (row->flags&(7|GAM_C_Always|GAM_C_AlwaysActive|GAM_C_TooFar))!=6 ||
        (st->ucMiscFlags&(7|GAM_C_Always|GAM_C_AlwaysActive|GAM_C_TooFar))!=6 ||
        (st->ulCustomBits&(GAM_C_CustBitProjectile|GAM_C_CustBitRayman|
                           GAM_C_CustBitCollectable|GAM_C_CustBitNoAI|GAM_C_CustBitProtection|
                           GAM_C_CustBitNoAnimPlayer)) ||
        oso_script_max(g_stEngineStructure.szLevelName,row->id-1,row->family,row->model))
        return 0;
    if (spider) {
        const char *map=g_stEngineStructure.szLevelName;
        unsigned permissions=oso_enemy_permissions(map,row->id-1,row->family,row->model);
        if (!(permissions&OSO_PROXY_AI)) {
            /* Plum_20 #73 shares I1 with the ordinary spiders. At d2=1
             * it sets 6 then copies current HP to max. The guest vetoes
             * the first write, leaving 0/0. Admit only the original active
             * shell; keep the boss's own reactions and sector lifecycle. */
            if (!(permissions&OSO_BOSS_ACTOR) || strcmp(map,"Plum_20") || row->id!=73 ||
                st->otObjectFamilyType!=21 || st->otObjectModelType!=26 ||
                st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded ||
                st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
                st->ucSaveMiscFlags!=GAM_C_Activable || st->ucSaveHitPoints ||
                st->ucSaveHitPointsMax || st->ucHitPoints || st->ucHitPointsMax ||
                st->ucHitPointsMaxMax || row->pose_site || !oso_proxy_lease(oso_seat())) return 0;
            plum=1;
        }
    } else {
        /* A real zero is final. A missing maximum permits just the original
         * 0/0 FRH or 5/0 ARG, on its first positive authoritative sample. */
        frh=!strcmp(row->model,"FRH_sbire_gnak");
        if (!frh && strcmp(row->model,"ARG_SimpleSbire")) return 0;
        if (st->ucHitPointsMax ? (!st->ucHitPoints || st->ucHitPoints>st->ucHitPointsMax) :
            (row->hp<=0 || st->ucHitPoints!=(frh ? 0 : 5))) return 0;
        /* I1 selects objects and the initial action. Never suppress that pass
         * or take control during local defeat/escape. */
        phase=OSO_GRAPPLE_PHASE(so);
        if (frh ? (phase<2 || phase==11 || phase>=16) :
            (phase!=2 && phase!=3 && phase!=6)) return 0;
    }
    /* A reused or ambiguous fixed ID must not take over a scale record. */
    {
        HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
        for (int i=0;i<2;++i) if (roots[i]) {
            for (HIE_tdstSuperObject *a=roots[i]->hFirstElementDyn;a;a=a->hNextBrotherDyn) {
                MS_tdxHandleToStandardGame other=oso_std(a);
                if (a!=so && other && other->otObjectPersonalType==st->otObjectPersonalType) return 0;
            }
        }
    }
    oso_scale_level();
    pool=oso_scale_record(st);
    if (!pool || (pool->stats.previous_max &&
        (!pool->stats.previous_hp || pool->stats.previous_max!=st->ucHitPointsMax))) return 0;
    spawn=pool->stats.previous_max ? pool->stats.base : st->ucHitPointsMax;
    if (spider) base=oso_spider_base(so,st,row,spawn,pool->native_ceiling,plum);
    else base=oso_pirate_pool(g_stEngineStructure.szLevelName,row->id-1,row->family,row->model,
                         st->otObjectFamilyType,st->otObjectModelType,spawn);
    if (!base || !oso_scale_valid_replica(base,pool->native_ceiling,row->hp,row->maximum)) return 0;
    /* Morb_00 #28 resets immediately on death. Keep its native base
     * for the ordinary path, including zeros and later reset samples.
     * Every exceptional live tier must pass this fresh frame gate. */
    pool->stats.base=(unsigned char)(spider && st->eInitFlagWhenDeadOrTaken==OI_Always ? spawn : base);
    oso_scale_write(pool,(unsigned)row->hp,(unsigned)row->maximum);
    pool->stats.previous_hp=(unsigned char)row->hp;
    pool->stats.previous_max=(unsigned char)row->maximum;
    pool->replica_epoch=oso_snapshot_epoch();
    return 1;
}

#endif

/* A locally zero HP byte alone is ambiguous during script initialization.
 * Require a matching accepted host pool before a guest KillPerso can act.
 * WORLD tombstone handling is independent of this script permission. */
int oso_confirmed_enemy_death(void *actor)
{
    char family[16],model[16];
    OsoScaleEntry *e;
    if (!oso_seat()) return 0;
    oso_scale_level();
    e=oso_scale_match((HIE_tdstSuperObject *)actor,family,model);
    return e && e->replica_epoch && e->replica_epoch==oso_snapshot_epoch() &&
        e->stats.previous_max && !e->stats.previous_hp &&
        e->stats.previous_max==e->actor->ucHitPointsMax && !e->actor->ucHitPoints;
}

static void oso_scale_enemies(void)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *so;
    const char *dir=getenv("OSO_DIR"), *level=g_stEngineStructure.szLevelName;
    unsigned n;
    static int checked;
    static FILE *audit;
    if (!dir || !*dir || oso_seat() || !gp_stDynamicWorld || !*level || !_stricmp(level,"Menu") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    /* The actor tick already read the supervisor's atomic presence record.
     * Avoid mixing these seats with an older party.txt during a join/leave.
     * Standalone probes without a configured lobby retain the legacy input. */
    n=getenv("OSO_PLAYERS") ? oso_scale_party(oso_combat_roster()) : oso_party_size();
    if (n<1 || n>4) return;
    if (!checked) {
        const char *path=getenv("OSO_SCALING_LOG");
        if (path && *path) audit=fopen(path,"ab");
        checked=1;
    }
    oso_scale_level();
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        char family[16],model[16];
        OsoScaleEntry *e=oso_scale_match(so,family,model);
        MS_tdxHandleToStandardGame s;
        unsigned hp,maximum;
        int changed;
        if (!e) continue;
        s=e->actor;
        hp=s->ucHitPoints;
        maximum=s->ucHitPointsMax;
        changed=oso_scale_step(&e->stats,n,hp,maximum,e->native_ceiling);
        if (changed) {
#ifdef OSO_COMBAT_H
            oso_combat_sample(so,family,OSO_CAUSE_UNKNOWN,0);
#endif
            oso_scale_write(e,e->stats.previous_hp,e->stats.previous_max);
#ifdef OSO_COMBAT_H
            /* A smaller party is not a damaging hit. */
            oso_combat_sample(so,family,OSO_REBASE,0);
#endif
        }
        if (audit && (changed || e->party!=n)) {
            fprintf(audit,"SCALE %s %lu %ld %s %s %u %u %u %u %u %u %u %u\n",level,
                    (unsigned long)GAM_g_ulEngineTrameNumber,e->id+1,family,model,n,
                    (unsigned)e->stats.base,hp,maximum,(unsigned)s->ucHitPoints,
                    (unsigned)s->ucHitPointsMax,(unsigned)e->native_ceiling,
                    (unsigned)s->ucHitPointsMaxMax);
            fflush(audit);
        }
        e->party=(unsigned char)n;
    }
#endif
}
#endif

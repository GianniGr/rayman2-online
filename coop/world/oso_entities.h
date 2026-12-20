/* Included once in GameEng.c. Engine owns all data. No addresses cross the wire. */
#ifndef OSO_ENTITIES_H
#define OSO_ENTITIES_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "GAM/ObjType.h"
#include "GAM/Objinit.h"
#include "GAM/Actions/Dynam.h"
#include "MEC/MecBase.h"
#include "MEC/MEC.h"
#include "MEC/MECTools.h"
#include "oso_net.h"
#include "oso_interaction_policy.h"
#include "oso_fixed_alw.h"

extern void *oso_actor2(void);
extern void *oso_player_actor(int seat);
extern int oso_player_position(int seat, double *x, double *y, double *z);
extern int oso_health(int slot, int *maximum);
extern int oso_bound_interaction(void *actor);
extern int oso_world_interaction(void *actor, unsigned carrier);
extern void oso_apply_interaction(void *actor, unsigned bits);
extern int oso_replicated_enemy(void *actor);
extern int oso_enemy_facing(void *actor);
extern void oso_enemy_positioned(void *actor, unsigned long tick);
extern int oso_seat(void);
extern unsigned long oso_snapshot_tick(void);
extern unsigned long oso_snapshot_epoch(void);
extern const char *oso_level(void);
static int oso_linked_button(void *actor,unsigned index);
static OsoGuestSwitch oso_guest_switch;
static OsoGuestSwitch oso_ly_applied;
/* Learn_30's Boolean and persistent gate bit travel in WORLD and CELLS,
 * respectively. Stage the host's actual gate pose until CELLS commits. */
static struct {
    OsoGuestSwitch frame;
    unsigned tag;
    int active;
    MTH3D_tdstVector pos;
} oso_learn_switch;
static unsigned oso_learn_gate_frame(unsigned long tick,int seat,unsigned tag,int open);
static void oso_settle_barrel(void);
static unsigned char oso_script_actions[65536];

static int oso_has_script_action(MS_tdxHandleToStandardGame s)
{
    return s && s->otObjectPersonalType >= 0 && s->otObjectPersonalType < 65536 &&
           oso_script_action_tag(oso_script_actions[s->otObjectPersonalType],s->ucMiscFlags);
}
static void oso_pool_sample(unsigned long tick);
static void oso_probe_lum(void);
extern unsigned long oso_scene_id(void);

extern uint64_t oso_actor_generation(int seat);
extern int oso_control_sequence(void);
#define OSO_PLATFORM_ENGINE
#include "oso_platform.h"
#undef OSO_PLATFORM_ENGINE
extern const char *oso_platform_frame(unsigned long);
extern void *oso_live_support(unsigned seat);
static OsoPassengerFrame oso_passengers;

static int oso_read_basis(POS_tdstCompletePosition *m,short q[6])
{
    MTH3D_tdstVector x,y,z;
    POS_fn_vGetRotationMatrix(m,&x,&y,&z);
    double v[9]={x.xX,x.xY,x.xZ,y.xX,y.xY,y.xZ,z.xX,z.xY,z.xZ};
    return oso_rotation_pack(q,v);
}

#define OSO_ENTITY_CAP 192
#define OSO_WORLD_BYTES 8192
#define OSO_COORD_LIMIT 1000000.0
typedef struct {
    long id;
    char family[16], model[16];
    int flags, hp, maximum, interaction, priority, platform, facing;
    unsigned riders,cast_pose;
    short rotation[6];
    MTH3D_tdstVector pos;
} OsoEntity;
#ifdef RAYMAN2_REGRESS
static int oso_plum_mirror_detail(HIE_tdstSuperObject *,int);
static void oso_cs_publish(int *);
static int oso_chase_id(MS_tdxHandleToStandardGame);
static int oso_chase_detail(HIE_tdstSuperObject *,int);
static void oso_chase_apply(const char *,const OsoEntity *,long,unsigned long);
static int oso_cs_reserved(MS_tdxHandleToStandardGame);
static int oso_cs_role(MS_tdxHandleToStandardGame);
static int oso_cs_due(HIE_tdstSuperObject *);
static int oso_cs_kill_guard(HIE_tdstSuperObject *);
static int oso_cs_hazard(HIE_tdstSuperObject *);
static unsigned oso_cs_live(HIE_tdstSuperObject **,unsigned);
static void oso_cs_apply(const char *,const OsoEntity *,long,unsigned long,long);
static void oso_cs_reset(void);
static void oso_cs_owned(unsigned long,const uint32_t *);
static int oso_plum_mirror_apply(HIE_tdstSuperObject *,OsoEntity *,
                                 const char *,unsigned long,long);
#endif

#ifdef RAYMAN2_REGRESS
#define OSO_BAST10_ENABLED
static int oso_bast10_id(HIE_tdstSuperObject *);
static int oso_bast10_input(HIE_tdstSuperObject *);
static void oso_bast10_forget(void *);
static void oso_bast10_world(OsoEntity *,long,unsigned long,const char *);
static int oso_carmen_id(MS_tdxHandleToStandardGame);
static void oso_carmen_publish(int *);
static void oso_carmen_owned(unsigned long,const uint32_t *);
static int oso_island_id(HIE_tdstSuperObject *);
static void oso_island_reset(void);
static void oso_island_world(OsoEntity *,long,unsigned long,const char *);
#endif

static MS_tdxHandleToStandardGame oso_std(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj;
    if (!so || so->ulTypeOfLinkedObject != HIE_C_ulActor) return NULL;
    obj = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
    return obj ? obj->h_StandardGame : NULL;
}

static int oso_name_char(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static void oso_type_label(char *label, long index, int model)
{
    tdhHandleToObjectTypeElement type = model
        ? LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hModelType)
        : LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hFamilyType);
    int n = 0;
    while (type && index > 0) {
        type = LST2_M_DynamicGetNextElement(type);
        --index;
    }
    if (type && index == 0 && type->szName) {
        while (n < 15 && type->szName[n]) {
            char c = type->szName[n];
            label[n++] = oso_name_char(c) ? c : '_';
        }
    }
    if (!n) label[n++] = '_';
    label[n] = 0;
}

static int oso_coord(double v)
{
    /* Comparisons reject NaNs and infinities as well. */
    return v >= -OSO_COORD_LIMIT && v <= OSO_COORD_LIMIT;
}

static int oso_shell_proxy_guard(HIE_tdstSuperObject *so);
static int oso_ski_view_guard(HIE_tdstSuperObject *so);
static int oso_mine_view_guard(HIE_tdstSuperObject *so);
static int oso_razor_view_guard(HIE_tdstSuperObject *so);
static int oso_world_actor(HIE_tdstSuperObject *so, HIE_tdstSuperObject *second)
{
    MS_tdxHandleToStandardGame s;
    if (so == g_stEngineStructure.g_hMainActor || so == second ||
        oso_shell_proxy_guard(so) || oso_ski_view_guard(so) || oso_mine_view_guard(so) ||
        oso_razor_view_guard(so) ||
        so == oso_player_actor(1) || so == oso_player_actor(2) ||
        so == oso_player_actor(3) || so == oso_player_actor(4)) return 0;
    s = oso_std(so);
    return s && oso_fixed_world_id(s->otObjectPersonalType, C_AlwaysObjectType,
                                   s->ucMiscFlags & GAM_C_Always) &&
           s->otObjectFamilyType >= 0 && s->otObjectModelType >= 0 &&
           !HIE_fn_SO_bIsSuperimposed(so) && !CAM_fn_bSuperObjectIsACamera(so);
}

#include "oso_teensie_animation.h"

static int oso_learn_pair_id(MS_tdxHandleToStandardGame s)
{
    if (!s || (s->otObjectPersonalType!=30 && s->otObjectPersonalType!=31) ||
        strcmp(g_stEngineStructure.szLevelName,"Learn_30") ||
        s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded || (s->ucMiscFlags&GAM_C_Always))
        return 0;
    if (s->otObjectPersonalType==30)
        return s->otObjectFamilyType==17 && s->otObjectModelType==24 ? 31 : 0;
    return s->otObjectFamilyType==19 && s->otObjectModelType==25 ? 32 : 0;
}

static int oso_local_puzzle(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    if (s && oso_cask_id(g_stEngineStructure.szLevelName,s->otObjectPersonalType+1)) {
        char family[16],model[16];
        if (!oso_cask_type(s->otObjectPersonalType+1,s->otObjectFamilyType,s->otObjectModelType) ||
            fn_h_StandardGameGetSuperObject(s)!=so ||
            !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
            s->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
            s->eInitFlagWhenDeadOrTaken!=(s->otObjectPersonalType==39 ||
                s->otObjectPersonalType==70 || s->otObjectPersonalType==82 ?
                OI_WhenMapJustLoaded : OI_WhenPlayerIsDead)) return OSO_PUZZLE_NONE;
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        return oso_module_item(family,model) ? OSO_PUZZLE_BARREL : OSO_PUZZLE_NONE;
    }
    char family[16], model[16];
    if (!s) return OSO_PUZZLE_NONE;
    if (s->otObjectPersonalType>22) {
        int kind;
        int tomb=s->otObjectPersonalType==80 || s->otObjectPersonalType==81;
        if (tomb) {
            long offset=s->otObjectPersonalType-80;
            if (strcmp(g_stEngineStructure.szLevelName,"Morb_10") ||
                s->otObjectFamilyType!=27+offset || s->otObjectModelType!=39+offset)
                return OSO_PUZZLE_NONE;
            kind=OSO_PUZZLE_PANEL;
        } else if (s->otObjectPersonalType<29 || s->otObjectPersonalType>35) return OSO_PUZZLE_NONE;
        else if (!strcmp(g_stEngineStructure.szLevelName,"Water_10"))
            kind=oso_water_piece(s->otObjectPersonalType+1,s->otObjectFamilyType,s->otObjectModelType);
        else if (!strcmp(g_stEngineStructure.szLevelName,"Cask_10") &&
                 ((s->otObjectPersonalType==29 && s->otObjectFamilyType==14 && s->otObjectModelType==20) ||
                  (s->otObjectPersonalType==30 && s->otObjectFamilyType==15 && s->otObjectModelType==21)))
            kind=OSO_PUZZLE_PANEL;
        else return OSO_PUZZLE_NONE;
        if (!kind || fn_h_StandardGameGetSuperObject(s)!=so ||
            s->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
            s->eInitFlagWhenDeadOrTaken!=(tomb || kind==OSO_PUZZLE_BARREL ?
                OI_WhenPlayerIsDead : OI_WhenMapJustLoaded)) return OSO_PUZZLE_NONE;
    }
    if (s->otObjectPersonalType<18 ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2())) return OSO_PUZZLE_NONE;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    return oso_puzzle_kind(g_stEngineStructure.szLevelName,(long)s->otObjectPersonalType+1,family,model);
}

static void oso_puzzle_log(const char *event, unsigned long tick, long id, unsigned seat, unsigned flags)
{
    const char *path=getenv("OSO_PUZZLE_LOG");
    FILE *out=path && *path ? fopen(path,"ab") : NULL;
    if (!out) return;
    fprintf(out,"PUZZLE %s %lu %ld %s %u %u\n",g_stEngineStructure.szLevelName,tick,id,event,seat,flags);
    fclose(out);
}

static int oso_entity_priority(const OsoEntity *e)
{
    if (e->priority==2) return -1;
    /* Active host-driven movement must not queue behind old tombstones. */
    if (e->priority || e->interaction) return 0;
    if (e->flags & GAM_C_DesactivateAtAll) return 1;
    if (strstr(e->family, "Lum") || strstr(e->model, "Lum") ||
        strstr(e->family, "pir") || strstr(e->model, "Pir") ||
        strstr(e->family, "Cage") || e->hp != e->maximum) return 1;
    return 2;
}

/* The skier's own HP belongs to VEHICLE. Do not copy it onto a hidden
 * adult or let a vacant P1's native stand-in supply a guest's health. */
static MS_tdxHandleToStandardGame oso_primary_health(void)
{
    extern int oso_ski_active(void);
    extern int oso_mine_active(void);
    extern int oso_razor_recovery_active(void);
    return oso_std((oso_ski_active() || oso_mine_active() || oso_razor_recovery_active()) ?
                   (HIE_tdstSuperObject *)oso_player_actor(1) :
                   g_stEngineStructure.g_hMainActor);
}

void oso_health_limits(FILE *out, unsigned long tick)
{
    MS_tdxHandleToStandardGame one = oso_primary_health();
    MS_tdxHandleToStandardGame two = oso_std((HIE_tdstSuperObject *)oso_actor2());
    if (getenv("OSO_PLAYERS") && atoi(getenv("OSO_PLAYERS")) > 2) {
        double p[2][3] = {{0}};
        unsigned mask=0, health[2]={0}, limit[2]={0};
        int i;
        for (i=0;i<2;++i) {
            double x,y,z;
            MS_tdxHandleToStandardGame st = oso_std((HIE_tdstSuperObject *)oso_player_actor(i+3));
            if (!st || !oso_player_position(i+3,&x,&y,&z) ||
                !oso_coord(x) || !oso_coord(y) || !oso_coord(z)) continue;
            p[i][0]=x; p[i][1]=y; p[i][2]=z;
            mask |= 4u<<i;
            health[i]=st->ucHitPoints;
            limit[i]=st->ucHitPointsMax < health[i] ? health[i] : st->ucHitPointsMax;
        }
        fprintf(out,"EXTRA %lu %u %.9g %.9g %.9g %u %u %.9g %.9g %.9g %u %u\n",tick,mask,
            p[0][0],p[0][1],p[0][2],health[0],limit[0],p[1][0],p[1][1],p[1][2],health[1],limit[1]);
    }
    fprintf(out,"SCENE %lu %lu\n",tick,oso_scene_id());
    fprintf(out,"MAXHP %lu %u %u\n",tick,
            one ? (unsigned)one->ucHitPointsMax : 0u,
            two ? (unsigned)two->ucHitPointsMax : 0u);
}

void oso_entities(FILE *out, unsigned long tick)
{
    extern void oso_temple_fight_snapshot(unsigned long,int,int,int);
    int temple_boss=-1,temple_ice=-1;
    HIE_tdstSuperObject *second = (HIE_tdstSuperObject *)oso_actor2();
    MS_tdxHandleToStandardGame one = oso_primary_health();
    MS_tdxHandleToStandardGame two = oso_std(second);
    HIE_tdstSuperObject *roots[6], *so;
    void *supports[4];
    int first_group=0;
    const char *opt = getenv("OSO_INTERACTION_WIRE");
    int details = !opt || strcmp(opt,"0");
    static OsoEntity candidates[512];
    OsoEntity *facing[OSO_ENTITY_CAP];
    int facing_count=0;
    char body[OSO_WORLD_BYTES], item[128];
    static char turns[OSO_WORLD_BYTES];
    int turn_len=0, turn_count=0;
    int n = 0, used = 0, count = 0, truncated = 0, pass, i, j, group;
    const char *capture = getenv("OSO_INTERACTION_LOG");
    if (capture && *capture && !oso_seat() && *g_stEngineStructure.szLevelName) {
        FILE *file = fopen(capture,"ab");
        if (file) {
            fprintf(file,"LEVEL %lu %lu %s\n",tick,
                    (unsigned long)GAM_g_ulEngineTrameNumber,g_stEngineStructure.szLevelName);
            fclose(file);
        }
    }
    /* A departed carrier may have taken the barrel out of the active
     * hierarchy before it could run another reaction. Settle that loss
     * after the life step and before constructing this frame. */
    oso_settle_barrel();
#ifdef RAYMAN2_REGRESS
    int oso_cs_tags[43]={0};
    if (details) oso_cs_publish(oso_cs_tags);
    int carmen[59]={0};
    if (details) oso_carmen_publish(carmen);
#endif
    oso_pool_sample(tick);
    roots[0] = gp_stDynamicWorld;
    roots[1] = gp_stInactiveDynamicWorld;
    for (i=0;i<4;++i) {
        roots[2+i]=(HIE_tdstSuperObject *)oso_player_actor(i+1);
        supports[i]=oso_live_support(i+1);
        if (supports[i]) first_group=-1;
    }
    body[0] = 0;
    /* Consider active enemies, platforms and carried objects before filling
     * the bounded staging array with scenery. Never send pool identities. */
    for (group=first_group; group<2; ++group) for (pass = 0; pass < 6; ++pass) {
        if (group<0 && pass) continue;
        if (!roots[pass]) continue;
        for (so = roots[pass]->hFirstElementDyn; so; so = so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s;
            POS_tdstCompletePosition *m;
            OsoEntity *e;
            int priority, puzzle, dormant_switch, learn, serpent;
            unsigned riders=first_group<0 && !pass ? oso_platform_passengers(supports,so) : 0;
            if (!!riders!=(group<0)) continue;
            if (!oso_world_actor(so, second)) continue;
            s = oso_std(so);
            /* The serpent is the other half of a mounted VEHICLE. Reserve
             * space ahead of rotating scenery, even in a partial WORLD. */
            serpent=!pass && ((s->otObjectPersonalType==20 &&
                    !_stricmp(g_stEngineStructure.szLevelName,"Ski_10")) ||
                    (s->otObjectPersonalType==36 &&
                    !_stricmp(g_stEngineStructure.szLevelName,"Ski_60")));
            puzzle=details ? oso_local_puzzle(so) : OSO_PUZZLE_NONE;
            learn=details && pass<2 && (s->ucMiscFlags&7u)==(pass ? 2u : 6u)
                ? oso_learn_pair_id(s) : 0;
            dormant_switch=details && pass==1 && (learn || (s->otObjectPersonalType==27 &&
                (s->ucMiscFlags & 7u)==2u && oso_linked_button(so,6)));
#ifdef RAYMAN2_REGRESS
            int tag=pass<2 && s->otObjectPersonalType>=0 && s->otObjectPersonalType<58 ?
                carmen[s->otObjectPersonalType+1] : 0;
            if (tag && pass==1) dormant_switch=1;
            if (details && pass==1 && oso_island_id(so)) dormant_switch=1;
#endif
            if (pass == 1 && !(s->ucMiscFlags & GAM_C_DesactivateAtAll) &&
                !dormant_switch &&
                !(puzzle==OSO_PUZZLE_BARREL && !(s->ucMiscFlags & 7u)) &&
                !(details && oso_has_script_action(s))) continue;
            priority = serpent || learn || puzzle || dormant_switch || pass >= 2 || (details && oso_has_script_action(s)) || (!pass && (s->ucMiscFlags & GAM_C_Active) &&
                        (oso_replicated_enemy(so) || fn_ucStandardGameGetPlatFormType(s) ||
                         oso_bound_interaction(so)));
#ifdef RAYMAN2_REGRESS
            if (s->otObjectPersonalType>=0 && s->otObjectPersonalType<42 &&
                oso_cs_tags[s->otObjectPersonalType+1]) priority=1;
            if (tag) priority=1;
            if (details && !pass && oso_chase_id(s)) priority=1;
#endif
            if (riders) priority=2;
            else if (priority != (group == 0)) continue;
            if (n >= 512) { truncated = 1; break; }
            for (j = 0; j < n; ++j)
                if (candidates[j].id == s->otObjectPersonalType + 1) break;
            if (j != n) { truncated = 1; continue; }
            m = HIE_fn_hGetSuperObjectGlobalMatrix(so);
            if (!m) { truncated = 1; continue; }
            e = &candidates[n];
            e->priority = serpent ? 2 : priority;
            e->riders = riders;
            e->platform = !pass && (s->ucMiscFlags & GAM_C_Active) &&
                fn_ucStandardGameGetPlatFormType(s) && oso_read_basis(m,e->rotation);
            e->facing = !pass && !riders && !fn_ucStandardGameGetPlatFormType(s) &&
                priority && oso_enemy_facing(so) && oso_read_basis(m,e->rotation);
            e->pos = *POS_fn_p_stGetTranslationVector(m);
            if (!oso_coord(e->pos.xX) || !oso_coord(e->pos.xY) || !oso_coord(e->pos.xZ)) {
                truncated = 1;
                continue;
            }
            e->id = s->otObjectPersonalType + 1;
            oso_type_label(e->family, s->otObjectFamilyType, 0);
            oso_type_label(e->model, s->otObjectModelType, 1);
            e->flags = s->ucMiscFlags;
            e->hp = s->ucHitPoints;
            e->maximum = s->ucHitPointsMax;
            if (learn) e->interaction=learn==32 ? (int)oso_learn_gate_frame(tick,0,0,0) : 0;
            else e->interaction = details ? oso_world_interaction(so,pass >= 2 ? pass-1 : 0) : 0;
#ifdef RAYMAN2_REGRESS
#ifdef OSO_BAST_GUNNER
            /* I15 -> I16 sets bit 28. #80 reads it independently of HP. */
            if (details && !pass && !e->interaction && e->id==81 &&
                s->otObjectFamilyType==18 && s->otObjectModelType==25 &&
                (e->flags&(7|GAM_C_Always))==6 && e->maximum==3 && e->hp<=3 &&
                oso_bast_guard(g_stEngineStructure.szLevelName,80,e->family,e->model))
                e->interaction=(s->ulCustomBits&GAM_C_CustBitAIUser1) ? 3 : 1;
#endif
            if (details && !pass) e->interaction=oso_plum_mirror_detail(so,e->interaction);
            if (details && !pass) e->interaction=oso_chase_detail(so,e->interaction);
            if (e->id>0 && e->id<=42 && oso_cs_tags[e->id]) e->interaction=oso_cs_tags[e->id];
            if (tag) {
                e->interaction=tag;
                if (!pass && e->id==19 && !e->platform) e->facing=oso_read_basis(m,e->rotation);
            }
#endif
            e->cast_pose=0;
            if (details && !pass && !e->interaction && !strncmp(e->family,"ptizetre",8)) {
                unsigned pose=oso_teensie_sample(so);
                if (pose && oso_teensie_wire(e,pose)) {
                    e->cast_pose=pose;
                    if (!e->priority) e->priority=1;
                    if (!e->platform) e->facing=oso_read_basis(m,e->rotation);
                }
            }
            ++n;
        }
    }
#ifdef RAYMAN2_REGRESS
    if (details) oso_bast10_world(candidates,n,tick,NULL);
    if (details) oso_island_world(candidates,n,tick,NULL);
#endif
    /* Rotate within priority classes. Omission does not imply destruction. */
    for (pass = -1; pass < 3; ++pass) {
        for (i = 0; i < n; ++i) {
            OsoEntity *e = &candidates[(i + tick % n) % n];
            int len;
            if (oso_entity_priority(e) != pass) continue;
            len = snprintf(item, sizeof(item), " %ld,%s,%s,%d,%d,%d,%.6g,%.6g,%.6g",
                e->id, e->family, e->model, e->flags, e->hp, e->maximum,
                e->pos.xX, e->pos.xY, e->pos.xZ);
            if ((e->interaction || e->cast_pose) && len > 0 && len < (int)sizeof item) {
                int extra = snprintf(item+len,sizeof item-len,",%u",
                    e->interaction ? (unsigned)e->interaction : e->cast_pose);
                if (extra <= 0 || extra >= (int)sizeof item-len) { truncated = 1; continue; }
                len += extra;
            }
            if (len <= 0 || len >= (int)sizeof(item) || used + len > OSO_WORLD_BYTES - 64 ||
                count == OSO_ENTITY_CAP) { truncated = 1; continue; }
            memcpy(body + used, item, len + 1);
            if (e->id==23) temple_boss=e->flags;
            if (e->id==38) temple_ice=e->flags;
            used += len;
            if (e->facing) facing[facing_count++]=e;
            /* Pair only platforms actually present in this WORLD snapshot. */
            if (e->platform && turn_count<OSO_PLATFORM_CAP) {
                const short *q=e->rotation;
                int bytes=snprintf(item,sizeof item," %ld,%d,%d,%d,%d,%d,%d,R%u",
                                   e->id,q[0],q[1],q[2],q[3],q[4],q[5],e->riders);
                if (bytes>0 && bytes<(int)sizeof item && turn_len+bytes<OSO_WORLD_BYTES-32) {
                    memcpy(turns+turn_len,item,bytes+1);
                    turn_len+=bytes;
                    ++turn_count;
                }
            }
            ++count;
        }
    }
    /* World IDs are unique. Never spend the capacity needed for a real
     * platform or include an actor omitted from a partial snapshot. */
    for (i=0;i<facing_count && turn_count<OSO_PLATFORM_CAP;i++)
        oso_append_facing(turns,OSO_WORLD_BYTES-32,&turn_len,&turn_count,facing[i]->id,facing[i]->rotation);
    if (turn_count) fprintf(out,"PLATFORM %lu %d%s\n",tick,turn_count,turns);
    fprintf(out, "WORLD %lu %d %d %d %d%s\n", tick, one ? (int)one->ucHitPoints : -1,
            two ? (int)two->ucHitPoints : -1, count, truncated, body);
    oso_temple_fight_snapshot(tick,truncated,temple_boss,temple_ice);
    oso_probe_lum();
}

/* Parse the entire bounded snapshot before writing anything to the client. */
static int oso_read_label(const char **p, char *out)
{
    int n = 0;
    while (n < 15 && oso_name_char(**p)) out[n++] = *(*p)++;
    out[n] = 0;
    return n && *(*p)++ == ',';
}

static int oso_read_pos(const char **p, MTH_tdxReal *v)
{
    char *end;
    double d;
    errno = 0;
    if (!((**p >= '0' && **p <= '9') || **p == '-' || **p == '+')) return 0;
    d = strtod(*p, &end);
    if (errno || end == *p || !oso_coord(d)) return 0;
    *p = end;
    *v = (MTH_tdxReal)d;
    return 1;
}

static int oso_parse_entity(const char **p, OsoEntity *e)
{
    long flags, hp, maximum;
    if (!oso_read_int(p, 1, 1000000, &e->id) || *(*p)++ != ',' ||
        !oso_read_label(p, e->family) || !oso_read_label(p, e->model) ||
        !oso_read_int(p, 0, 255, &flags) || *(*p)++ != ',' ||
        !oso_read_int(p, 0, 255, &hp) || *(*p)++ != ',' ||
        !oso_read_int(p, 0, 255, &maximum) || *(*p)++ != ',' ||
        !oso_read_pos(p, &e->pos.xX) || *(*p)++ != ',' ||
        !oso_read_pos(p, &e->pos.xY) || *(*p)++ != ',' ||
        !oso_read_pos(p, &e->pos.xZ)) return 0;
    e->flags = (int)flags;
    e->hp = (int)hp;
    e->maximum = (int)maximum;
    e->interaction = 0;
    e->cast_pose = 0;
    if (**p == ',') {
        long bits;
        const char *detail=++*p;
        if (!oso_read_int(p,1,99999999,&bits)) return 0;
        if (bits>255) {
            if (*detail=='0' || !oso_teensie_wire(e,(unsigned)bits)) return 0;
            e->cast_pose=(unsigned)bits;
            return 1;
        }
        if (!oso_interaction_valid((unsigned)bits)) return 0;
        if ((bits & 240) == OSO_SCRIPT_ACTION && (flags & 7) && (flags & 7) != 6) return 0;
        e->interaction = (int)bits;
    }
    return 1;
}

static void oso_set_hero_hp(HIE_tdstSuperObject *hero, int hp, int maximum)
{
    MS_tdxHandleToStandardGame s = oso_std(hero);
    if (!s || hp < 0 || hp > 255 || maximum < 0 || maximum > 255) return;
    if (maximum) {
        if (hp > maximum) return;
        if (s->ucHitPointsMaxMax && s->ucHitPointsMaxMax < maximum)
            fn_vStandardGameSetHitPointsMaxMax(s,(unsigned char)maximum);
        if (s->ucHitPointsMax != maximum)
            fn_vStandardGameSetHitPointsMax(s,(unsigned char)maximum);
    }
    if (hp <= s->ucHitPointsMax && hp != s->ucHitPoints)
        fn_vStandardGameSetHitPoints(s, (unsigned char)hp);
}

/* Never drive menus, cameras or general script controllers from a world packet.
 * Extend the list after checking a family on the corresponding engine build. */
static int oso_replicated_family(const char *family)
{
    static const char *allowed[] = {
        "Lums", "Cage",
        "grille", "boule_magique", "flamme", "baleine", "bebe_globox", "ptizetre"
    };
    unsigned i;
    for (i = 0; i < sizeof(allowed)/sizeof(allowed[0]); ++i)
        if (!strcmp(allowed[i], family)) return 1;
    return 0;
}

struct OsoMegaProfile;
static const struct OsoMegaProfile *oso_mega_profile(MS_tdxHandleToStandardGame);
static int oso_mega_mirror(const OsoEntity *,unsigned long);

static HIE_tdstSuperObject *oso_script_target(tdstEngineObject *obj)
{
    MS_tdxHandleToStandardGame s;
    HIE_tdstSuperObject *so;
    char family[16], model[16];
    if (!obj || !(s=obj->h_StandardGame) || !obj->h_3dData || !obj->h_SectInfo ||
        s->eInitFlagWhenDeadOrTaken == OI_Always || (s->ucMiscFlags & GAM_C_DesactivateAtAll))
        return NULL;
    if (oso_mega_profile(s)) return NULL;
    so = fn_h_StandardGameGetSuperObject(s);
    if (!so || (so->hFatherDyn != gp_stDynamicWorld && so->hFatherDyn != gp_stInactiveDynamicWorld) ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        HIE_fn_hGetSuperObjectObject(so) != obj) return NULL;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    if (!strcmp(model,"_") || !strcmp(family,"_")) return NULL;
    if (oso_replicated_enemy(so)) return NULL; /* Combat owns enemy retirement. */
    return oso_replicated_family(family) || oso_bound_interaction(so) ||
           fn_ucStandardGameGetPlatFormType(s) ? so : NULL;
}

int oso_world_guard_action(void *object)
{
    tdstEngineObject *obj=object;
#ifdef RAYMAN2_REGRESS
    /* Astro_00 #22 I1 disables #14 and I8 releases it on defeat. A
     * guest can run I1 before the first packet, then skip I8 while
     * following host poses. Keep the shell activable for VEHICLE. */
    if (oso_seat() && obj && obj->h_StandardGame &&
        !strcmp(g_stEngineStructure.szLevelName,"Astro_00") &&
        oso_shell_proxy_guard(fn_h_StandardGameGetSuperObject(obj->h_StandardGame))) return 1;
    if (oso_seat() && obj && oso_carmen_id(obj->h_StandardGame) &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying) return 1;
#endif
    return oso_seat() && oso_snapshot_tick() && g_stEngineStructure.eEngineMode == E_EM_ModePlaying &&
           oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
           (oso_script_target(obj) != NULL || (obj && obj->h_StandardGame &&
            oso_local_puzzle(fn_h_StandardGameGetSuperObject(obj->h_StandardGame))));
}

void oso_world_script_action(void *object, int active)
{
    tdstEngineObject *obj = (tdstEngineObject *)object;
    MS_tdxHandleToStandardGame s;
    unsigned state = active ? 2u : 1u;
    if (oso_seat() || !getenv("OSO_DIR") || g_stEngineStructure.eEngineMode != E_EM_ModePlaying ||
        !oso_script_target(obj)) return;
    s = obj->h_StandardGame;
    if (oso_script_action_tag(state,s->ucMiscFlags))
        oso_script_actions[s->otObjectPersonalType] = (unsigned char)state;
}

/* Explicit script actions are reversible. Never resurrect a killed actor
 * or infer a script decision from ordinary visibility and sector changes. */
static void oso_sync_script_action(const OsoEntity *e, HIE_tdstSuperObject *second)
{
    HIE_tdstSuperObject *roots[2], *so;
    int pass, active = !!(e->flags & GAM_C_Active);
    roots[0] = gp_stDynamicWorld;
    roots[1] = gp_stInactiveDynamicWorld;
    for (pass=0; pass<2; ++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s = oso_std(so);
            tdstEngineObject *obj;
            char family[16], model[16];
            if (!s || s->otObjectPersonalType+1 != e->id || !oso_world_actor(so,second)) continue;
            obj = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (oso_learn_pair_id(s) || !oso_world_guard_action(obj)) return;
#ifdef RAYMAN2_REGRESS
            if (oso_bast10_id(so) || oso_carmen_id(oso_std(so)) || oso_island_id(so)) return;
#endif
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            if (strcmp(family,e->family) || strcmp(model,e->model)) return;
            if (active) {
                if (!(s->ucMiscFlags & (GAM_C_Activable|GAM_C_Active)) &&
                    gp_stDynamicWorld->hGlobalMatrix && HIE_fn_hGetSuperObjectMatrix(so) &&
                    fn_p_st3dDataGetCurrentFrame(obj->h_3dData))
                    fn_vForceActiveAnObject(obj);
            } else if ((s->ucMiscFlags & GAM_C_Activable) && !so->hFirstElementDyn) {
                fn_vDesactiveAnObject(obj);
            }
            return;
        }
    }
}

/* Reconcile the two halves of a dispenser cycle even after a late join.
 * The stream can miss the inactive step, so an active placement also goes
 * through the ordinary fixed-ID transform path below. Never touch a pool. */
static void oso_sync_puzzle(const OsoEntity *e, unsigned long tick, int partial)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld}, *so;
    int pass,kind=oso_puzzle_kind(g_stEngineStructure.szLevelName,e->id,e->family,e->model);
    int button=oso_dormant_switch(g_stEngineStructure.szLevelName,e->id,e->family,e->model,
                                  e->flags,e->interaction);
    if ((!kind && !button) || tick!=oso_snapshot_tick() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    /* One path for both active and culled switches. A button signal must
     * never relocate, activate or destroy the guest's fixed object. */
    if (button && (partial || (e->flags & GAM_C_Always))) return;
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            tdstEngineObject *obj;
            int action;
            const char *event;
            if (!s || s->otObjectPersonalType+1!=e->id) continue;
            if (button) {
                if (so->hFatherDyn==roots[pass] && (s->ucMiscFlags & 7u)==(pass ? 2u : 6u) &&
                    oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) && oso_linked_button(so,6))
                    oso_apply_interaction(so,(unsigned)e->interaction);
                return;
            }
            if (!strcmp(g_stEngineStructure.szLevelName,"Morb_10") ||
                (kind==OSO_PUZZLE_PANEL && !strcmp(g_stEngineStructure.szLevelName,"Cask_10"))) {
                if ((e->flags&GAM_C_Always) || !oso_snapshot_epoch() ||
                    (kind==OSO_PUZZLE_PANEL && (s->ucMiscFlags&7u)!=(pass ? 2u : 6u))) return;
            }
            if (!strcmp(g_stEngineStructure.szLevelName,"Water_10")) {
                if ((e->flags&GAM_C_Always) || !oso_snapshot_epoch()) return;
                action=oso_water_action(kind,e->flags,e->interaction,s->ucMiscFlags);
            } else action=oso_puzzle_action(kind,e->flags,e->interaction,s->ucMiscFlags);
            if (!action || so->hFatherDyn!=roots[pass] || oso_local_puzzle(so)!=kind) return;
            obj=HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_3dData || !obj->h_SectInfo || obj->h_StandardGame!=s ||
                s->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken) return;
            /* oso_local_puzzle checked the exact reset policy for every
             * profile except Bast_22. Its fixed barrel #21 has OI_Always;
             * that is distinct from the rejected GAM_C_Always pool flag. */
            if (!strcmp(g_stEngineStructure.szLevelName,"Bast_22") &&
                s->eInitFlagWhenDeadOrTaken!=(kind==OSO_PUZZLE_PANEL ?
                    OI_WhenMapJustLoaded : OI_Always)) return;
            if (action==OSO_PUZZLE_REMOVE) {
                fn_vKillEngineObjectNotAlways(obj);
                event="REMOVE";
            } else if (action==OSO_PUZZLE_STORE) {
                /* An already culled barrel only needs its pending activation
                 * cleared. Do not tear down its animation channels twice. */
                if (s->ucMiscFlags & GAM_C_Active) fn_vDesactiveAnObject(obj);
                else fn_vStandardGameSetIsActivable(s,0);
                event="STORE";
            } else {
                if (!gp_stDynamicWorld->hGlobalMatrix || !HIE_fn_hGetSuperObjectMatrix(so) ||
                    !fn_p_st3dDataGetCurrentFrame(obj->h_3dData)) return;
                fn_vForceActiveAnObject(obj);
                event="REUSE";
            }
            oso_puzzle_log(event,tick,e->id,oso_seat(),s->ucMiscFlags);
            return;
        }
    }
}

static void oso_collectible_log(const OsoEntity *e, unsigned long tick, unsigned before,
                                MS_tdxHandleToStandardGame st)
{
    const char *path=getenv("OSO_PICKUP_APPLY_LOG");
    FILE *out=path && *path ? fopen(path,"ab") : NULL;
    if (!out) return;
    fprintf(out,"RETIRED %s %lu %d %lu %ld %s %s %d %u %u\n",
        g_stEngineStructure.szLevelName,tick,oso_seat(),oso_snapshot_epoch(),e->id,
        e->family,e->model,e->flags,before,(unsigned)st->ucMiscFlags);
    fclose(out);
}

/* The decoded row precedes the generic HP setter (which rejects 1/0).
 * Hold only two byte values until registered CELLS accepts this snapshot. */
typedef struct {
    OsoGuestSwitch stamp;
    unsigned char hp[2];
    unsigned char upper_removed;
} OsoLearnCageSample;
static unsigned long oso_learn_apply_serial;
static OsoLearnCageSample oso_learn_cages;

static void oso_learn_cage_row(const OsoEntity *e,MS_tdxHandleToStandardGame s,
                               unsigned long tick,int seat,long partial)
{
    unsigned long epoch=oso_snapshot_epoch();
    if (partial || !tick || tick!=oso_snapshot_tick() || !epoch || seat<1 || seat>4 ||
        seat!=oso_seat() || !oso_level() || _stricmp(oso_level(),"Learn_10") ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        (e->id!=78 && e->id!=64) || s->otObjectPersonalType+1!=e->id ||
        s->otObjectFamilyType!=27 || s->otObjectModelType!=36 || s->ucPlatFormType ||
        (s->ucMiscFlags&(7|GAM_C_Always))!=6 || strcmp(e->family,"Cage") ||
        strcmp(e->model,"ARG_CageLums") || e->interaction || e->cast_pose || e->maximum) return;
    if (e->id==64 && e->flags==11 && !e->hp) {
        oso_learn_cages.stamp=(OsoGuestSwitch){tick,epoch,seat};
        oso_learn_cages.upper_removed=1;
        return;
    }
    if (e->flags!=14 || (e->hp!=1 && e->hp!=2)) return;
    oso_learn_cages.stamp=(OsoGuestSwitch){tick,epoch,seat};
    oso_learn_cages.hp[e->id==64]=(unsigned char)e->hp;
}

/* GameEng.c includes entities before pickups. Keep the profile and animation
 * dependencies in pickups; WORLD only asks whether cleanup is safe now. */
static int oso_cage_cleanup(HIE_tdstSuperObject *,HIE_tdstSuperObject *,
                            tdstEngineObject *,MS_tdxHandleToStandardGame,
                            unsigned,tdxHandleToState *);

static int oso_world_cage_safe(const OsoEntity *e,unsigned long tick,
                               HIE_tdstSuperObject *so,HIE_tdstSuperObject *root,
                               tdstEngineObject *obj,MS_tdxHandleToStandardGame s)
{
    if (oso_collectible_model(e->family,e->model)!=2) return 1;
    return !e->interaction && (e->flags&(7|GAM_C_Always))==3 &&
           e->id==s->otObjectPersonalType+1 && tick && tick==oso_snapshot_tick() &&
           oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
           g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
           oso_cage_cleanup(so,root,obj,s,0,NULL);
}

/* A late guest may have no local player in the pickup's sector. An explicit
 * fixed retirement can be applied there just as during checkpoint restore.
 * Never cache a pointer or a removal across a level change. */
static int oso_sync_dormant_collectibles(const OsoEntity *entries,int count,
                                        HIE_tdstSuperObject *second,unsigned long tick)
{
    HIE_tdstSuperObject *root=gp_stInactiveDynamicWorld,*so,*next;
    int indices[OSO_ENTITY_CAP], n=0, removed=0;
    if (!root || tick!=oso_snapshot_tick() || !oso_level() ||
        _stricmp(oso_level(),g_stEngineStructure.szLevelName) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return 0;
    for (int i=0;i<count;++i) {
        const OsoEntity *e=&entries[i];
        if (!(e->flags&GAM_C_Always) && !e->interaction && (e->flags&5)==1 &&
            oso_collectible_model(e->family,e->model)) indices[n++]=i;
    }
    if (!n) return 0;
    for (so=root->hFirstElementDyn;so;so=next) {
        MS_tdxHandleToStandardGame st=oso_std(so);
        next=so->hNextBrotherDyn;
        if (!st || so->hFatherDyn!=root || (st->ucMiscFlags&7u)!=2u ||
            !oso_world_actor(so,second)) continue;
        for (int j=0;j<n;++j) {
            const OsoEntity *e=&entries[indices[j]];
            char family[16],model[16];
            tdstEngineObject *obj;
            unsigned before=st->ucMiscFlags;
            if (st->otObjectPersonalType+1!=e->id) continue;
            if (!oso_collectible_retired(e->flags,e->interaction,before,
                   st->eInitFlagWhenDeadOrTaken==OI_NeverBackWhenTaken,
                   st->eInitFlagWhenDeadOrTaken==OI_WhenMapJustLoaded)) break;
            oso_type_label(family,st->otObjectFamilyType,0);
            oso_type_label(model,st->otObjectModelType,1);
            if (strcmp(family,e->family) || strcmp(model,e->model)) break;
            obj=HIE_fn_hGetSuperObjectObject(so);
            if (!obj || !obj->h_3dData || obj->h_StandardGame!=st) break;
            if (!oso_world_cage_safe(e,tick,so,root,obj,st)) break;
            fn_vKillEngineObjectNotAlways(obj);
            oso_collectible_log(e,tick,before,st);
            ++removed;
            break;
        }
    }
    return removed;
}

extern int oso_apply_scaled_hp(void *so, int hp, int maximum);
extern int oso_enemy_frame(unsigned long);
extern int oso_dormant_enemy_pool(long,const char *,const char *,unsigned,int,int);
extern int oso_boss_pool(long,const char *,const char *,int,int);
extern int oso_boss_can_wake(void *);
extern int oso_boss_identity(void *);
extern int oso_guardian_rebased_pool(int hp,int maximum);

#ifdef OSO_BAST_GUNNER
static int oso_gunner_packet(const OsoEntity *,int);
static void oso_gunner_signal(MS_tdxHandleToStandardGame,const OsoEntity *);
#endif

static int oso_retire_dormant_enemy(const OsoEntity *e,HIE_tdstSuperObject *second,int paired)
{
    HIE_tdstSuperObject *root=gp_stInactiveDynamicWorld,*so;
    if (!root || e->interaction) return 0;
    for (so=root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame s=oso_std(so);
        char family[16],model[16];
        tdstEngineObject *obj;
        if (!s || s->otObjectPersonalType+1!=e->id) continue;
        if (so->hFatherDyn!=root || so->hFirstElementDyn ||
            (s->ucMiscFlags&7u)!=GAM_C_Activable || !oso_world_actor(so,second) ||
            !oso_replicated_enemy(so) || s->eInitFlagWhenDeadOrTaken==OI_Always ||
            !!(e->flags&GAM_C_Activable)!=(s->eInitFlagWhenDeadOrTaken!=OI_NeverBackWhenTaken)) return 0;
        if (paired) {
            if (s->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded) return 0;
            if (e->id==23) {
                if (s->otObjectFamilyType!=13 || s->otObjectModelType!=16) return 0;
            } else if (e->id!=14 || s->otObjectFamilyType!=11 || s->otObjectModelType!=13 ||
                       !oso_guardian_rebased_pool(e->hp,e->maximum)) return 0;
        }
        oso_type_label(family,s->otObjectFamilyType,0);
        oso_type_label(model,s->otObjectModelType,1);
        if (strcmp(family,e->family) || strcmp(model,e->model)) return 0;
        obj=HIE_fn_hGetSuperObjectObject(so);
        if (!obj || obj->h_StandardGame!=s || !obj->h_3dData || !obj->h_SectInfo) return 0;
#ifdef OSO_BAST_GUNNER
        int guard=oso_gunner_packet(e,0);
        if (guard<0) return 0;
        if (guard) oso_gunner_signal(s,e);
#endif
        fn_vKillEngineObjectNotAlways(obj);
        return 1;
    }
    return 0;
}

static int oso_sync_dormant_enemy(const OsoEntity *e,HIE_tdstSuperObject *second)
{
    return oso_dormant_enemy_pool(e->id,e->family,e->model,e->flags,e->hp,e->maximum) &&
           oso_retire_dormant_enemy(e,second,0);
}

/* A change of party size between hits can leave #14 with positive HP
 * outside the fixed tiers. Water #23 instead self-retires in B5 at full
 * HP. Neither a full pool nor the bit alone establishes a removal. */
static struct {
    OsoGuestSwitch frame;
    OsoEntity entry;
} oso_guardian_pending;

static int oso_stage_guardian(const OsoEntity *e,unsigned long tick,int seat)
{
    if (e->interaction || e->hp<=0 ||
        (e->flags&(7|GAM_C_Always))!=(GAM_C_DesactivateAtAll|GAM_C_Activable)) return 0;
    if (e->id==23) {
        if (strcmp(g_stEngineStructure.szLevelName,"Water_20") ||
            strcmp(e->family,"garde_tfeu") || strcmp(e->model,"STN_ouodeugwod") ||
            e->hp!=e->maximum || (e->hp!=3 && e->hp!=5 && e->hp!=6 && e->hp!=8)) return 0;
    } else if (e->id!=14 || e->hp==e->maximum-3*13 ||
               strcmp(g_stEngineStructure.szLevelName,"Helic_30") ||
               !oso_boss_pool(e->id,e->family,e->model,e->hp,e->maximum)) return 0;
    oso_guardian_pending.frame=(OsoGuestSwitch){tick,oso_snapshot_epoch(),seat};
    oso_guardian_pending.entry=*e;
    return 1;
}

static void oso_guardian_owned(unsigned long tick,const uint32_t *cells,HIE_tdstSuperObject *second)
{
    OsoGuestSwitch frame=oso_guardian_pending.frame;
    const OsoEntity *e=&oso_guardian_pending.entry;
    oso_guardian_pending.frame.tick=0;
    if (!frame.tick || frame.tick!=tick || frame.epoch!=oso_snapshot_epoch() ||
        frame.seat!=oso_seat() || !cells || !(cells[36]&(e->id==23 ? 32u : 64u)) ||
        strcmp(g_stEngineStructure.szLevelName,e->id==23 ? "Water_20" : "Helic_30") ||
        !oso_enemy_frame(tick)) return;
    oso_retire_dormant_enemy(e,second,1);
}

static void oso_sync_active_boss(const OsoEntity *e,HIE_tdstSuperObject *second,unsigned long tick)
{
    HIE_tdstSuperObject *roots[2]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*so;
    const char *reason="missing", *path;
    char family[16]="_",model[16]="_";
    int pass,flags=-1,hp=-1,maximum=-1;
    FILE *out;
    if (!(e->flags&GAM_C_Active) || (e->flags&(GAM_C_DesactivateAtAll|GAM_C_Always)) ||
        !oso_boss_pool(e->id,e->family,e->model,e->hp,e->maximum)) return;
    for (pass=0;pass<2;++pass) {
        if (!roots[pass]) continue;
        for (so=roots[pass]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame s=oso_std(so);
            tdstEngineObject *obj;
            if (!s || s->otObjectPersonalType+1!=e->id) continue;
            flags=s->ucMiscFlags;
            hp=s->ucHitPoints;
            maximum=s->ucHitPointsMax;
            if (!oso_world_actor(so,second)) { reason="ineligible"; goto report; }
            oso_type_label(family,s->otObjectFamilyType,0);
            oso_type_label(model,s->otObjectModelType,1);
            if (strcmp(family,e->family) || strcmp(model,e->model) || !oso_boss_identity(so)) {
                reason="identity"; goto report;
            }
            if (!pass && (flags&GAM_C_Active)) return;
            if (!oso_boss_can_wake(so)) { reason="inactive-or-dead"; goto report; }
            obj=(tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
            if (!obj || obj->h_StandardGame!=s || !obj->h_3dData || !obj->h_SectInfo ||
                s->eInitFlagWhenDeadOrTaken==OI_Always || so->hFatherDyn!=roots[pass] ||
                !gp_stDynamicWorld->hGlobalMatrix || !HIE_fn_hGetSuperObjectMatrix(so) ||
                !fn_p_st3dDataGetCurrentFrame(obj->h_3dData)) {
                reason="not-ready"; goto report;
            }
            fn_vForceActiveAnObject(obj);
            reason=(s->ucMiscFlags&GAM_C_Active) ? "awakened" : "not-active";
            goto report;
        }
    }
report:
    path=getenv("OSO_BOSS_APPLY_LOG");
    out=path && *path ? fopen(path,"ab") : NULL;
    if (out) {
        fprintf(out,"BOSS_APPLY %lu %ld %s %s %s %d %d %d %d %d\n",tick,
                (long)e->id,reason,family,model,flags,hp,maximum,(int)e->hp,(int)e->maximum);
        fclose(out);
    }
}

/* Shared, read-only decoding. A guest AI query may run after receipt of
 * the current pair but before the placement pass. Validate the entire
 * record, including duplicate IDs and its tail, in either path. */
static int oso_decode_world(const char *line,OsoEntity *entries,long hp[2],
                            unsigned long *stamp,long *count,long *partial)
{
    int i,j;
    long n;
    char *end;
    unsigned long tick;
    const char *p;
    if (!line || strncmp(line, "WORLD ", 6) ||
        strnlen(line, OSO_WORLD_BYTES + 1) > OSO_WORLD_BYTES) return 0;
    p = line + 6;
    if (*p < '0' || *p > '9') return 0;
    errno = 0;
    tick = strtoul(p, &end, 10);
    if (errno || !tick || tick > 4294967295ul || *end != ' ') return 0;
    p = end + 1;
    if (!oso_read_int(&p, -1, 255, &hp[0]) || *p++ != ' ' ||
        !oso_read_int(&p, -1, 255, &hp[1]) || *p++ != ' ' ||
        !oso_read_int(&p, 0, OSO_ENTITY_CAP, &n) || *p++ != ' ' ||
        !oso_read_int(&p, 0, 1, partial)) return 0;
    for (i = 0; i < n; ++i) {
        if (*p++ != ' ' || !oso_parse_entity(&p, &entries[i])) return 0;
        for (j = 0; j < i; ++j) if (entries[i].id == entries[j].id) return 0;
    }
    if (*p == '\r') ++p;
    if (*p == '\n') ++p;
    if (*p) return 0;
    *stamp=tick;
    *count=n;
    return 1;
}

static void oso_stage_learn_switch(const OsoEntity *entries,long n,unsigned long tick,int seat)
{
    unsigned tag=0;
    const OsoEntity *gate=NULL;
    unsigned long epoch=oso_snapshot_epoch();
    if (!epoch || tick!=oso_snapshot_tick() || !oso_level() || _stricmp(oso_level(),"Learn_30") ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    for (long i=0;i<n;++i) {
        const OsoEntity *e=entries+i;
        if (e->id!=31 && e->id!=32) continue;
        if ((e->flags&GAM_C_Always) || ((e->flags&7)!=2 && (e->flags&7)!=6)) return;
        if (e->id==31) {
            if (strcmp(e->family,"Cage") || strcmp(e->model,"SUN_Grille_Cage") || e->interaction) return;
            gate=e;
        }
        else if (!strcmp(e->family,"interrupteur") && !strcmp(e->model,"OLD_interrupteu") &&
                 (e->interaction==1 || e->interaction==3)) tag=(unsigned)e->interaction;
    }
    if (gate && tag) {
        oso_learn_switch.frame=(OsoGuestSwitch){tick,epoch,seat};
        oso_learn_switch.tag=tag;
        oso_learn_switch.active=!!(gate->flags&GAM_C_Active);
        oso_learn_switch.pos=gate->pos;
    }
}

#include "oso_bonus_view.h"

void oso_apply_world(const char *line)
{
    static OsoEntity entries[OSO_ENTITY_CAP];
    static OsoRotation turns[OSO_PLATFORM_CAP];
    int turn_count,enemy_frame,runner_placed;
    OsoBonusView bonus;
    long hp[2], n, partial;
    unsigned long tick;
    HIE_tdstSuperObject *so, *second, *next;
    int i, j, seat, mapped = 0, placed = 0, hp_changed = 0, removed = 0;
    static FILE *audit;
    static int checked;
    ++oso_learn_apply_serial;
    oso_learn_cages=(OsoLearnCageSample){0};
    oso_guest_switch=(OsoGuestSwitch){0};
#ifdef RAYMAN2_REGRESS
    oso_cs_reset();
#endif
    oso_ly_applied=(OsoGuestSwitch){0};
    oso_guardian_pending.frame.tick=0;
    oso_learn_switch.tag=0;
    oso_passengers=(OsoPassengerFrame){0};
    if (!gp_stDynamicWorld) return;
    seat = oso_seat();
    if (seat < 1 || seat > 4 || !oso_decode_world(line,entries,hp,&tick,&n,&partial)) return;
    if (!partial && tick==oso_snapshot_tick() && oso_level() &&
        !strcmp(oso_level(),"Bast_22") && !strcmp(g_stEngineStructure.szLevelName,"Bast_22") &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying)
        oso_ly_applied=(OsoGuestSwitch){tick,oso_snapshot_epoch(),seat};
    bonus=oso_bonus_view_begin(line,tick,hp[0],entries,n,partial);
#ifdef RAYMAN2_REGRESS
    if (!partial) oso_bast10_world(entries,n,tick,line);
    if (!partial) oso_island_world(entries,n,tick,line);
    if (!partial) oso_chase_apply(line,entries,n,tick);
#endif
    if (!partial && !strcmp(g_stEngineStructure.szLevelName,"Learn_30"))
        oso_stage_learn_switch(entries,n,tick,seat);
    turn_count = oso_rotation_frame(oso_platform_frame(tick),tick,turns);
    oso_passengers.tick=tick;
    for (j=0;j<turn_count;j++) if (turns[j].riders>0)
        for (i=0;i<n;++i) if (entries[i].id==turns[j].id &&
            (entries[i].flags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))==GAM_C_Active) {
            oso_passengers.announced|=(unsigned)turns[j].riders;
            break;
        }
    second = (HIE_tdstSuperObject *)oso_actor2();
    for (i=bonus.first_hp;i<=4;++i) {
        int maximum=0;
        int health = oso_health(i,&maximum);
        HIE_tdstSuperObject *actor = (HIE_tdstSuperObject *)oso_player_actor(i);
        if (i <= 2) {
            /* Older hosts lack MAXHP. Never combine contradictory samples. */
            if (!maximum) health = (int)hp[i-1];
            else if (health != hp[i-1]) continue;
        }
        if (actor && health>=0) oso_set_hero_hp(actor,health,maximum);
    }
    removed=oso_sync_dormant_collectibles(entries,(int)n,second,tick);
    mapped+=removed;
    enemy_frame=oso_enemy_frame(tick);
    for (i=0;i<n;++i) {
        if (oso_mega_mirror(&entries[i],tick)) { ++mapped; ++removed; continue; }
        if (enemy_frame) {
            oso_sync_active_boss(&entries[i],second,tick);
            if (!partial && oso_sync_dormant_enemy(&entries[i],second)) { ++mapped; ++removed; }
            else if (!partial && (entries[i].id==14 || entries[i].id==23))
                oso_stage_guardian(&entries[i],tick,seat);
        }
        oso_sync_puzzle(&entries[i],tick,(int)partial);
    }
    for (i=0;i<n;++i) if ((entries[i].interaction & 240) == OSO_SCRIPT_ACTION)
        oso_sync_script_action(&entries[i],second);
    for (so = gp_stDynamicWorld->hFirstElementDyn; so; so = next) {
        MS_tdxHandleToStandardGame s;
        tdstEngineObject *obj;
        OsoEntity *e;
        POS_tdstCompletePosition *m;
        char family[16], model[16];
        int enemy;
        next = so->hNextBrotherDyn;
        if (!oso_world_actor(so, second)) continue;
        s = oso_std(so);
        if (s->ucMiscFlags & GAM_C_DesactivateAtAll) continue;
#ifdef RAYMAN2_REGRESS
        if (oso_bast10_id(so)) continue;
        int carmen=oso_carmen_id(s);
        if (carmen && carmen!=19) continue;
#endif
        for (i = 0; i < n; ++i)
            if (entries[i].id == s->otObjectPersonalType + 1) break;
        if (i == n) continue;
        e = &entries[i];
#ifdef RAYMAN2_REGRESS
        /* Keep the existing baleine motion path. Only the paired puzzle
         * handler can retire Carmen or interpret her action tag. */
        if (oso_island_id(so) && (!fn_ucStandardGameGetPlatFormType(s) ||
            (e->flags&(7|GAM_C_Always))!=6 || (e->interaction>>4))) continue;
        if (carmen && (partial || tick!=oso_snapshot_tick() || !oso_snapshot_epoch() ||
            !oso_level() || strcmp(oso_level(),"Whale_05") || oso_reconnecting() ||
            (e->flags&(7|GAM_C_Always))!=6 || (e->interaction&240))) continue;
#endif
        if (oso_mega_profile(s)) continue;
        if (fn_ucStandardGameGetPlatFormType(s) && ((e->flags&GAM_C_Always) ||
            ((e->flags&GAM_C_Active) && (e->flags&GAM_C_DesactivateAtAll)))) continue;
        oso_type_label(family, s->otObjectFamilyType, 0);
        oso_type_label(model, s->otObjectModelType, 1);
        if (!strcmp(model, "_") ||
            strcmp(family, e->family) || strcmp(model, e->model)) continue;
        /* Water #33 is also a platform. Only the exact puzzle path above
         * can remove it, including on a late guest with no local hold. */
        if (e->id==33 && !strcmp(g_stEngineStructure.szLevelName,"Water_10") &&
            oso_module_item(family,model) && ((e->flags&GAM_C_DesactivateAtAll) ||
            oso_local_puzzle(so)!=OSO_PUZZLE_BARREL)) continue;
        if (e->id==83 && !strcmp(g_stEngineStructure.szLevelName,"Morb_10") &&
            ((e->flags&(7|GAM_C_Always))!=6 || !oso_snapshot_epoch() ||
             oso_local_puzzle(so)!=OSO_PUZZLE_BARREL)) continue;
        if (e->id==28 && oso_linked_button(so,6)) continue;
#ifdef RAYMAN2_REGRESS
        if (oso_cs_reserved(s)) continue;
#endif
        if (oso_learn_pair_id(s)) continue; /* Paired WORLD + CELLS only. */
#ifdef RAYMAN2_REGRESS
        if (oso_plum_mirror_apply(so,e,line,tick,partial)) continue;
#endif
        if (e->id==78 || e->id==64) oso_learn_cage_row(e,s,tick,seat,partial);
        enemy = oso_replicated_enemy(so);
#ifdef OSO_BAST_GUNNER
        int guard=oso_gunner_packet(e,partial);
        if (guard<0 || (guard && !enemy)) continue;
#endif
        /* Even an already matching pool can be the first authoritative
         * zero after a reconnect. Never bypass a refused enemy sample
         * through the ordinary collectible HP path. */
        if (enemy) {
            int changed=e->maximum!=s->ucHitPointsMax || e->hp!=s->ucHitPoints;
            if (!enemy_frame || (e->flags&GAM_C_Always) ||
                ((e->flags&GAM_C_Active) && (e->flags&GAM_C_DesactivateAtAll))) continue;
            if (oso_apply_scaled_hp(so,e->hp,e->maximum)) hp_changed+=changed;
            else if (e->maximum && !(e->flags&GAM_C_DesactivateAtAll)) continue;
#ifdef OSO_BAST_GUNNER
            else if (guard) continue;
            if (guard) oso_gunner_signal(s,e);
#endif
        } else if (e->maximum != s->ucHitPointsMax || e->hp != s->ucHitPoints) {
            if (enemy_frame && oso_apply_scaled_hp(so, e->hp, e->maximum)) ++hp_changed;
            else if (oso_replicated_family(family) && s->ucHitPoints &&
                     e->maximum == s->ucHitPointsMax && e->hp <= e->maximum) {
                fn_vStandardGameSetHitPoints(s, (unsigned char)e->hp);
                ++hp_changed;
            }
        }
        if (!enemy && !oso_replicated_family(family) && !oso_bound_interaction(so) &&
            oso_puzzle_kind(g_stEngineStructure.szLevelName,e->id,family,model)!=OSO_PUZZLE_BARREL &&
            !fn_ucStandardGameGetPlatFormType(s) &&
            (!(e->interaction >> 4) || (e->interaction & 240) == OSO_SCRIPT_ACTION)) continue;
        if (e->interaction
#ifdef OSO_BAST_GUNNER
            && !guard
#endif
            ) oso_apply_interaction(so,(unsigned)e->interaction);
        obj = (tdstEngineObject *)HIE_fn_hGetSuperObjectObject(so);
        ++mapped;
        if ((e->flags & GAM_C_DesactivateAtAll) && !(e->flags & GAM_C_Active)) {
            if (!strcmp(family,"Lums") && !strcmp(model,"Alw_Lums_Model")) {
                const OsoFixedAlw *a=oso_fixed_alw_source(g_stEngineStructure.szLevelName,
                                                        (unsigned)e->id);
                if (a && !a->reset) continue; /* Wait for all five CELLS bits. */
            }
            if (!oso_world_cage_safe(e,tick,so,gp_stDynamicWorld,obj,s)) continue;
            if ((s->ucMiscFlags & GAM_C_Active) && obj->h_3dData &&
                s->eInitFlagWhenDeadOrTaken != OI_Always) {
                unsigned before=s->ucMiscFlags;
                fn_vKillEngineObjectNotAlways(obj);
                if (oso_collectible_model(family,model)) oso_collectible_log(e,tick,before,s);
                ++removed;
            }
            continue;
        }
        m = HIE_fn_hGetSuperObjectGlobalMatrix(so);
        if (m && so->hFatherDyn && so->hFatherDyn->hGlobalMatrix && HIE_fn_hGetSuperObjectMatrix(so) &&
            (e->flags & GAM_C_Active) && (s->ucMiscFlags & GAM_C_Active)) {
            DNM_tdstDynamics *dyn = obj->h_Dynam ? fn_p_stDynamGetDynamics(obj->h_Dynam) : NULL;
            POS_fn_vSetTranslationVector(m, &e->pos);
            if (dyn) MEC_vImposeTranslation(dyn, &e->pos);
            /* The actor has already matched its fixed ID, family and model. */
            int turned=0, platform=fn_ucStandardGameGetPlatFormType(s)!=0;
            if (platform || (enemy && oso_enemy_facing(so)) ||
                (e->cast_pose && oso_teensie_current(so,line,tick,partial))
#ifdef RAYMAN2_REGRESS
                || carmen==19
#endif
            ) {
                for (j=0; j<turn_count; ++j) if (turns[j].id==e->id) {
                    double v[9];
                    short local[6];
                    if (!platform && (turns[j].riders!=-1 || !oso_read_basis(m,local))) break;
                    if (!oso_rotation_unpack(v,turns[j].v)) break;
                    MTH3D_tdstVector axis[3];
                    for (int k=0;k<3;k++) {
                        axis[k].xX=(float)v[k*3];
                        axis[k].xY=(float)v[k*3+1];
                        axis[k].xZ=(float)v[k*3+2];
                    }
                    POS_fn_vSetRotationMatrix(m,axis,axis+1,axis+2);
                    if (dyn) MEC_vImposeRotationVector(dyn,axis,axis+1,axis+2);
                    if (platform && turns[j].riders>=0) for (unsigned rider=0;rider<4;rider++) {
                        HIE_tdstSuperObject *passenger=oso_player_actor(rider+1);
                        if (turns[j].riders&(1u<<rider)) oso_passengers.support[rider]=so;
                        if (passenger && passenger->hFatherDyn==so) {
                            oso_passengers.local_parent[rider]=so;
                            oso_passengers.local_id[rider]=turns[j].id;
                        }
                    }
                    turned=1;
                    break;
                }
            }
            HIE_fn_vValidateGlobalMatrix(so);
            HIE_fn_vComputeNewRelativeMatrix(so);
            if (e->cast_pose) oso_teensie_draw(so,e->cast_pose,line,tick,partial);
            if (platform && turned && turns[j].riders>0 && !enemy &&
                tick==oso_snapshot_tick() && oso_level() &&
                !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
                g_stEngineStructure.eEngineMode==E_EM_ModePlaying) {
                int rebased=oso_platform_rebase(&oso_passengers,so,dyn,tick);
                const char *path=getenv("OSO_PASSENGER_LOG");
                FILE *log=path && *path ? fopen(path,"ab") : NULL;
                if (log) {
                    MTH3D_tdstVector *now=rebased ? POS_fn_p_stGetTranslationVector(
                        DNM_M_p_stDynamicsGetCurrentMatrix(dyn)) : NULL;
                    MTH3D_tdstVector *prev=rebased ? POS_fn_p_stGetTranslationVector(
                        DNM_M_p_stDynamicsGetPreviousMatrix(dyn)) : NULL;
                    fprintf(log,"RIDE %lu %d %ld %d %u %d %.9g %.9g %.9g %.9g %.9g %.9g\n",
                        tick,seat,e->id,turns[j].riders,
                        oso_platform_passengers(oso_passengers.local_parent,so),rebased,
                        now ? (double)now->xX : 0., now ? (double)now->xY : 0., now ? (double)now->xZ : 0.,
                        prev ? (double)prev->xX : 0., prev ? (double)prev->xY : 0., prev ? (double)prev->xZ : 0.);
                    fclose(log);
                }
            }
            if (!partial && e->id==77 && !strcmp(family,"Cage") &&
                !strcmp(model,"SUN_Grille_Cage") &&
                !_stricmp(g_stEngineStructure.szLevelName,"Learn_10")) {
                const char *path=getenv("OSO_PUZZLE_LOG");
                if (path && *path) {
                    MTH3D_tdstVector *actual=POS_fn_p_stGetTranslationVector(
                        HIE_fn_hGetSuperObjectGlobalMatrix(so));
                    FILE *log=actual ? fopen(path,"ab") : NULL;
                    if (log) {
                        fprintf(log,"GRILLE Learn_10 %lu %d %lu 77 %u %.9g %.9g %.9g\n",
                                tick,seat,oso_snapshot_epoch(),(unsigned)s->ucMiscFlags,
                                (double)actual->xX,(double)actual->xY,(double)actual->xZ);
                        fclose(log);
                    }
                }
            }
            /* Older hosts and transforms with scale or shear can supply only
               translation. Their riders still inherit the corrected position. */
            if (platform && so->hFirstElementDyn) {
                for (HIE_tdstSuperObject *child=so->hFirstElementDyn; child; child=child->hNextBrotherDyn)
                    HIE_fn_vInvalidateHierarchy(child);
                HIE_fn_vRefreshHierarchy(so);
            }
            if (turned && platform) {
                static FILE *poses;
                static int initialized;
                if (!initialized) {
                    const char *path=getenv("OSO_PLATFORM_LOG");
                    if (path && *path) poses=fopen(path,"ab");
                    initialized=1;
                }
                if (poses) {
                    short q[6];
                    MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(m);
                    if (pos && oso_read_basis(m,q))
                        fprintf(poses,"%lu %ld %.9g %.9g %.9g %d %d %d %d %d %d\n",
                            tick,e->id,(double)pos->xX,(double)pos->xY,(double)pos->xZ,
                            q[0],q[1],q[2],q[3],q[4],q[5]);
                }
            }
            if ((e->interaction >> 4) && (e->interaction & 240) != OSO_SCRIPT_ACTION) {
                static FILE *items;
                static int initialized;
                if (!initialized) {
                    const char *path=getenv("OSO_CARRY_LOG");
                    if (path && *path) items=fopen(path,"ab");
                    initialized=1;
                }
                if (items) {
                    MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(
                        HIE_fn_hGetSuperObjectGlobalMatrix(so));
                    if (pos) fprintf(items,"CARRY %lu %ld %d %s %s %.9g %.9g %.9g\n",
                        tick,e->id,e->interaction>>4,family,model,
                        (double)pos->xX,(double)pos->xY,(double)pos->xZ);
                }
            }
            if (enemy) {
                const char *path = getenv("OSO_ENEMY_LOG");
                oso_enemy_positioned(so,tick);
                if (turned && !platform) {
                    short applied[6];
                    const char *angles=getenv("OSO_FACING_LOG");
                    if (angles && *angles && oso_read_basis(HIE_fn_hGetSuperObjectGlobalMatrix(so),applied)) {
                        FILE *log=fopen(angles,"ab");
                        if (log) {
                            fprintf(log,"FACING %lu %ld %s %s %d %d %d %d %d %d\n",
                                    tick,e->id,family,model,applied[0],applied[1],applied[2],
                                    applied[3],applied[4],applied[5]);
                            fclose(log);
                        }
                    }
                }
                if (path && *path) {
                    MTH3D_tdstVector *actual = POS_fn_p_stGetTranslationVector(
                        HIE_fn_hGetSuperObjectGlobalMatrix(so));
                    if (actual && oso_coord(actual->xX) && oso_coord(actual->xY) &&
                        oso_coord(actual->xZ)) {
                        FILE *log = fopen(path,"ab");
                        if (log) {
                            fprintf(log,"ENEMY %lu %ld %s %s %.9g %.9g %.9g %u %u\n",tick,
                                    e->id,family,model,(double)actual->xX,
                                    (double)actual->xY,(double)actual->xZ,
                                    (unsigned)s->ucHitPoints,(unsigned)s->ucHitPointsMax);
                            fclose(log);
                        }
                    }
                }
            }
            ++placed;
        }
    }
    runner_placed=oso_bonus_view_apply(&bonus);
#ifdef RAYMAN2_REGRESS
    if (enemy_frame) oso_cs_apply(line,entries,n,tick,partial);
#endif
    if (!checked) {
        const char *path = getenv("OSO_APPLY_LOG");
        if (path && *path) audit = fopen(path, "ab");
        checked = 1;
    }
    if (audit) {
        MS_tdxHandleToStandardGame a = oso_std(g_stEngineStructure.g_hMainActor);
        MS_tdxHandleToStandardGame b = oso_std(second);
        if (runner_placed) {
            MS_tdxHandleToStandardGame adult=oso_std(oso_player_actor(seat));
            MTH3D_tdstVector *pos=POS_fn_p_stGetTranslationVector(
                HIE_fn_hGetSuperObjectGlobalMatrix(bonus.runner));
            fprintf(audit,"BONUS_VIEW %lu %d 13 %d %.9g %.9g %.9g\n",tick,seat,
                    adult ? (int)adult->ucHitPoints : -1,pos->xX,pos->xY,pos->xZ);
        }
        fprintf(audit, "APPLY %lu %d %d %d %ld %d %d %d %d\n", tick, seat,
            a ? (int)a->ucHitPoints : -1, b ? (int)b->ucHitPoints : -1,
            n, mapped, placed, hp_changed, removed);
        fflush(audit);
    }
}
#endif

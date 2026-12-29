/* Included in GameEng.c after the actor and life helpers. The host writes
 * level-local recovery data. Never retain process-owned handles in a file. */
#ifndef OSO_CHECKPOINT_H
#define OSO_CHECKPOINT_H
#include "SAI/SAI.h"
#include "GAM/Actions/3dData.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OSO_CP_SAVE(key) 1
#define OSO_CP_LOAD(key) 1

static int oso_cp_native;
static unsigned oso_cp_pending;
static unsigned long oso_cp_owner;
static uint64_t oso_cp_generation;
extern int oso_scripted_entry(void);
static MTH3D_tdstVector oso_cp_marker;
static unsigned long oso_cp_previous;
void oso_cp_clock(unsigned long tick)
{
    oso_cp_previous=tick;
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_clock(tick);
    oso_survivor_clock(tick);
#endif
}

static int oso_cp_valid(MTH3D_tdstVector v)
{
    return oso_coord(v.xX) && oso_coord(v.xY) && oso_coord(v.xZ);
}

static int oso_cp_host(void)
{
    const char *dir = getenv("OSO_DIR");
    return !oso_seat() && dir && *dir && getenv("R2_REGRESS_OUT") &&
           oso_life_enabled() && !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu;
}

static double oso_cp_distance(MTH3D_tdstVector a, MTH3D_tdstVector b)
{
    double x=a.xX-b.xX, y=a.xY-b.xY, z=a.xZ-b.xZ;
    return x*x+y*y+z*z;
}

#include "oso_placement.h"

void oso_cp_placement(void *actor, void *target)
{
    HIE_tdstSuperObject *so = (HIE_tdstSuperObject *)target;
    unsigned bit;
    int slot;
    if (!oso_cp_host() || !(bit=oso_life_slot(actor))) return;
    if (oso_cp_pending==bit) oso_cp_pending=0;
    if (!so || !so->hGlobalMatrix) return;
    slot=oso_cp_source(bit,oso_active_roster()&15u);
    if (slot<0) return;
    /* Copy the real script-selected resurrection point before the life hook
     * consumes PlayerIsDeadWithPlacement. Never keep a script's object pointer. */
    oso_cp_marker = *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
    oso_cp_pending = oso_cp_valid(oso_cp_marker) ? bit : 0;
    oso_cp_owner = oso_owner_id(slot);
    oso_cp_generation = oso_actor_generation(slot+1);
}

static int oso_cp_path(char *path, const char *name)
{
    const char *dir = getenv("OSO_DIR");
    if (!dir || strlen(dir) + strlen(name) + 2 > 4096) return 0;
    sprintf(path,"%s/%s",dir,name);
    return 1;
}

static FILE *oso_cp_file(const char *name, const char *mode)
{
    char path[4096];
    return oso_cp_path(path,name) ? fopen(path,mode) : NULL;
}

int oso_cp_departure(const char *target, unsigned long tick)
{
#ifdef OSO_HAS_ENTRY
    char path[4096];
    int ok, failure=0, ledger_required=0;
    FILE *f;
    if (oso_seat()) return 0;
#ifdef OSO_HEALTH_RUNTIME
    if (oso_health_requested()) failure=-1;
#endif
#ifdef OSO_CREDIT_H
    if (oso_world_required()) failure=-1;
    /* A positive native yellow count must have matching persistent IDs
     * and weight records. Empty visits can legitimately have no ledger. */
    ledger_required=oso_yellow_count()>0;
    if (ledger_required) failure=-1;
#endif
    if (!oso_cp_path(path,"collectibles.exit")) return failure;
    remove(path);
    if (tick && (f=fopen(path,"wb")) != NULL) {
        ok=oso_saved_ledger(f,tick);
        if (fclose(f) || !ok) {
            remove(path);
            if (ok || ledger_required) return -1;
        }
    } else if (ledger_required) return -1;
    if (!oso_cp_path(path,"checkpoint-state.exit")) return failure;
    remove(path);
    if (!tick || !(f=fopen(path,"wb"))) return failure;
    ok=oso_saved_transfer(f,target,tick);
    if (fclose(f) || !ok) { remove(path); return failure; }
    return 1;
#else
    (void)target; (void)tick;
    return 0;
#endif
}

static void oso_cp_log(const char *event, const char *row, const char *source)
{
    FILE *f = oso_cp_file("checkpoint.log","a");
    if (f) { fprintf(f,"%s %s %s\n",event,row,source); fclose(f); }
}

static unsigned long oso_cp_publish_key(void)
{
    const char *base = getenv("OSO_TICK_BASE");
    return 1 + (oso_cp_previous ? oso_cp_previous : (base ? strtoul(base,NULL,10) : 0));
}

extern int oso_rhop_second_arena(void);
extern int oso_world_cell_value(unsigned index,unsigned *value);
#ifdef OSO_HAS_CHECKPOINT_HEALTH
static int oso_replay_capture(const OsoSaved *,unsigned);

/* Archived P2 contact, all other stored seats on the same outside
 * support. CP1 only serializes the first pair. Never manufacture poses. */
static int oso_escort_ordinary(const MTH3D_tdstVector *p,int cp2)
{
    MTH3D_tdstVector plant,bridge;
    unsigned i;
    plant.xX=16730.6211f; plant.xY=-3356.79907f; plant.xZ=-18582.457f;
    bridge.xX=16807.25f; bridge.xY=-3390.75195f; bridge.xZ=-18568.5234f;
    for (i=0;i<(cp2 ? 4u : 2u);i++)
        if (oso_cp_distance(plant,p[i])<=3.5*3.5 ||
            oso_cp_distance(bridge,p[i])<=3.5*3.5) return 0;
    return 1;
}

static int oso_replay_shape(unsigned uid,const MTH3D_tdstVector *p,int cp2)
{
    MTH3D_tdstVector a;
    double prior;
    if (uid==56) {
        a.xX=16730.6211f; a.xY=-3356.79907f; a.xZ=-18582.457f;
    } else if (uid==76) {
        a.xX=16807.25f; a.xY=-3390.75195f; a.xZ=-18568.5234f;
    } else return 0;
    if (cp2 && (oso_cp_distance(p[0],p[2])!=0 || oso_cp_distance(p[0],p[3])!=0)) return 0;
    prior=oso_cp_distance(a,p[0]);
    return prior>2.25 && prior<=3.5*3.5 && oso_cp_distance(a,p[1])<=2.25 &&
           oso_cp_distance(p[0],p[1])<=4.0;
}

static int oso_replay_contact(HIE_tdstSuperObject *so,MTH3D_tdstVector a,
                              unsigned active,int owner,MTH3D_tdstVector *p)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    if (!st || st->h_SuperObject!=so || so->hFatherDyn!=gp_stDynamicWorld ||
        st->otObjectFamilyType!=29 || st->otObjectModelType!=41 || owner!=1 ||
        !oso_health_requested() || active!=oso_active_roster() || (active&3)!=3) return 0;
    if (st->otObjectPersonalType==55 && a.xX==16730.6211f &&
        a.xY==-3356.79907f && a.xZ==-18582.457f && oso_replay_shape(56,p,active&12)) return 56;
    if (st->otObjectPersonalType==75 && a.xX==16807.25f &&
        a.xY==-3390.75195f && a.xZ==-18568.5234f && oso_replay_shape(76,p,active&12)) return 76;
    return 0;
}
#endif

static int oso_cp_publish_marker(MTH3D_tdstVector *pos, const char *source, unsigned marker)
{
    char tmp[4096], final[4096], row[512];
    unsigned long key = oso_cp_publish_key();
    int ok;
    FILE *out;
    if (!_stricmp(g_stEngineStructure.szLevelName,"GLob_10")) {
        unsigned word;
#ifdef OSO_HAS_CHECKPOINT_HEALTH
        if (oso_health_requested() &&
            (!oso_world_cell_value(35,&word) || (word & (1u<<22)))) return 0;
#endif
        if (!oso_world_cell_value(29,&word)) return 0;
        if (word & (1u<<29)) {
            int closed=oso_glob_capture==OSO_GLOB_CLOSED;
            oso_glob_capture=OSO_GLOB_CLOSED;
            if (!closed || !marker || strcmp(source,"OVERLAP")) return 0;
        } else {
            if (oso_glob_capture!=OSO_GLOB_IDLE) return 0;
#ifdef OSO_HAS_CHECKPOINT_HEALTH
            if (oso_health_requested() && !oso_escort_ordinary(pos,oso_active_roster()&12)) return 0;
#endif
            marker=0;
        }
    } else {
        marker=0;
    }
    /* Keep the pre-arena restore pair intact while the vehicle and its
     * script state cannot be represented by this checkpoint format. */
    if (oso_rhop_second_arena() || oso_razor_recovery_active() ||
        oso_shell_active() || oso_ski_active() || oso_mine_active() ||
        !key || !oso_cp_valid(pos[0]) || !oso_cp_valid(pos[1]) ||
        !oso_cp_path(tmp,"checkpoint.tmp") || !oso_cp_path(final,"checkpoint.txt")) return 0;
    if (oso_active_roster() & 12u) {
        if (!oso_cp_valid(pos[2]) || !oso_cp_valid(pos[3])) return 0;
        ok = snprintf(row,sizeof(row),"CP2 %.15s %lu %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g",
            g_stEngineStructure.szLevelName,key,pos[0].xX,pos[0].xY,pos[0].xZ,
            pos[1].xX,pos[1].xY,pos[1].xZ,pos[2].xX,pos[2].xY,pos[2].xZ,
            pos[3].xX,pos[3].xY,pos[3].xZ);
    } else {
        ok = snprintf(row,sizeof(row),"CP1 %.15s %lu %.9g %.9g %.9g %.9g %.9g %.9g",
            g_stEngineStructure.szLevelName,key,pos[0].xX,pos[0].xY,pos[0].xZ,
            pos[1].xX,pos[1].xY,pos[1].xZ);
    }
    if (ok <= 0 || (size_t)ok >= sizeof row) return 0;
    if (!_stricmp(g_stEngineStructure.szLevelName,"GLob_10")) {
        strcpy(oso_glob_row,row);
    } else {
        out = fopen(tmp,"wb");
        if (!out) return 0;
        ok = fprintf(out,"%s\n",row)==(int)strlen(row)+1;
#ifdef OSO_WIPE_RUNTIME_H
        oso_wipe_row_size=strlen(row)+1;
        memcpy(oso_wipe_row,row,oso_wipe_row_size);
        oso_wipe_row[oso_wipe_row_size-1]='\n';
#endif
        if (fclose(out) || !ok) return 0;
    }
#ifdef OSO_HAS_CHECKPOINT_HEALTH
    if (marker) {
        if (!oso_checkpoint_capture_checked(key,marker,oso_replay_capture)) return 0;
    } else
#endif
    if (!OSO_CP_SAVE(key)) return 0;
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_charge_reset();
    oso_wipe_trace.valid=0;
#endif
    if (_stricmp(g_stEngineStructure.szLevelName,"GLob_10") &&
        !MoveFileExA(tmp,final,MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 0;
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_commit();
#endif
    oso_cp_log("CAPTURE",row,source);
#ifdef OSO_CP_CAGE_GRANT
    {
        unsigned index;
        unsigned long gate=oso_cp_gate_due();
        if (gate) {
            oso_cp_gate_saved=gate;
            if (oso_life_log) fprintf(oso_life_log,"GATE_SAVE %lu %s %lu\n",key,source,gate);
        }
        for (index=0;index<OSO_CAGE_COUNT;index++) {
            const OsoCageProfile *p=oso_cage_profiles+index;
            unsigned long grant=oso_cp_cage_due(index);
            if (!grant) continue;
            oso_cp_saved_cage[index]=grant;
            if (!oso_life_log) continue;
            if (!strcmp(p->level,"Learn_10"))
                fprintf(oso_life_log,"%s %lu %s %lu\n",
                        p->id==64 ? "CAGE2_SAVE" : "CAGE_SAVE",key,source,grant);
            else fprintf(oso_life_log,"RESCUE_SAVE %lu %s %lu %s %u %u\n",
                         key,source,grant,p->level,p->id,p->key);
        }
    }
#endif
#if defined(OSO_GRAPPLE_PROGRESS_H) && defined(OSO_HAS_ENTRY) && defined(OSO_CREDIT_H)
    /* A natural checkpoint on this frame already contains the award.
     * A failed publication must leave the request pending. */
    if (oso_world_required() && oso_grapple_checkpoint_due()) {
        if (oso_life_log) fprintf(oso_life_log,"GRAPPLE_SAVE %lu %s\n",key,source);
        oso_grapple_checkpoint_saved();
    }
#endif
    return 1;
}

static int oso_cp_publish(MTH3D_tdstVector *pos, const char *source)
{
    return oso_cp_publish_marker(pos,source,0);
}

static int oso_cp_check_failure(int preview,int seat,const char *reason)
{
    if (getenv("OSO_SAVE_SURVEY")) {
        char stage[48];
        snprintf(stage,sizeof stage,"%s %d",preview?"PREVIEW":"RESTORE",seat);
        oso_cp_log("CHECK",stage,reason);
    }
    return 0;
}

#if defined(OSO_HAS_ENTRY) && defined(OSO_CREDIT_H)
#include "oso_landing.h"

/* Reuse the verified controller and landing recognition used for party
 * regrouping. Without the frame-one controller and hero there is no intro
 * to hold. The normal Learn_10 landing is around native frame 1521. */
static int oso_cp_learn_release(void)
{
    if (oso_landing.phase==OSO_LEARN_START || oso_landing.phase==OSO_LEARN_ENTER) return -1;
    return oso_cp_learn_status();
}
#endif

#ifdef OSO_DEATH_HEALTH_H
/* Read all actors after the last sector callback. Neither the placement
 * targets nor the consumed health plan are evidence of live values. */
static void oso_cp_health_receipts(HIE_tdstSuperObject **heroes,unsigned long key,int previous)
{
    FILE *out=oso_health_receipts();
    unsigned char *table[3];
    MS_tdxHandleToStandardGame fixed;
    unsigned i;
    if (!out) return;
    fixed=oso_health_registered(table);
    for (i=0;i<4;i++) {
        HIE_tdstSuperObject *so=heroes[i];
        MS_tdxHandleToStandardGame st;
        OsoHealth hp;
        double x,y,z;
        if (!so || so!=oso_player_actor(i+1) || !(st=oso_std(so)) || st->h_SuperObject!=so ||
            !oso_player_position(i+1,&x,&y,&z)) continue;
        hp=oso_health_read(st);
        oso_health_receipt_id(out,"PLACED",i+1,oso_owner_id(i),oso_actor_generation(i+1),st);
        fprintf(out,"%lu %s %.9g %.9g %.9g %u %u %u %u %u %u %d %d %d\n",
                key,previous ? "PREVIOUS" : getenv("OSO_WIPE_DELTA") ? "WIPE" : "PRIMARY",
                x,y,z,oso_actor_yaw(i+1),oso_actor_anim(i+1),hp.h,hp.c,hp.l,hp.b,
                fixed ? *table[0] : -1,fixed ? *table[1] : -1,fixed ? *table[2] : -1);
    }
    fclose(out);
}
#endif

#ifdef OSO_HAS_CHECKPOINT_HEALTH
struct OsoEscortPlan {
    HIE_tdstSuperObject **heroes;
    MTH3D_tdstVector *pos,origin;
    int cp2,replay;
};
static int oso_escort_plan(const OsoSaved *,OsoEscortPlan *);
#endif
static int oso_cp_restore(HIE_tdstSuperObject **heroes, const char *row, int previous, int preview,
                          const OsoStand *landing)
{
    unsigned long key;
    MTH3D_tdstVector p[4];
    DNM_tdstDynamics *dyn[4];
    MS_tdxHandleToStandardGame st[4];
    int i,placed_health=0;
    if (!oso_cp_decode(row,p,&key) || !oso_cp_roster(heroes,oso_active_roster()&15u)) return 0;
    for (i=0;i<4;++i) {
        HIE_tdstSuperObject *so = heroes[i];
        if (!so) continue;
        dyn[i] = oso_life_dyn(so);
        st[i] = oso_std(so);
        if (!dyn[i] || !st[i] || !st[i]->ucHitPointsMax || !so->hGlobalMatrix || !so->hLocalMatrix)
            return oso_cp_check_failure(preview,i+1,"HERO");
        if (so->hFatherDyn != gp_stDynamicWorld)
            return oso_cp_check_failure(preview,i+1,"ATTACHED");
        if (!GAM_fn_hGetCurrentSector(so) || !oso_cp_target(p[i]))
            return oso_cp_check_failure(preview,i+1,"SECTOR");
    }
    if (preview) {
#ifdef OSO_HAS_ENTRY
        const char *base=getenv("OSO_TICK_BASE");
        MS_tdxHandleToStandardGame registration=NULL;
        char boundary[16];
        if (previous || !base) return 0;
        if (heroes[0]) {
            snprintf(boundary,sizeof boundary,"%lu",key);
            if (strcmp(base,boundary)) return 0;
            registration=st[0];
        }
#ifdef OSO_LANDING_H
        else registration=oso_cp_observer_registration(row,p,key,base);
#endif
        if (!registration || !oso_checkpoint_restore_mode(key,"bin",registration)) return 0;
#ifdef OSO_LANDING_H
        if (!heroes[0] && (oso_world_preview.death || !oso_cp_past_movie())) {
            oso_end_world_preview();
            return 0;
        }
        oso_landing.preview=oso_landing.phase==OSO_LAND_START && oso_world_preview.active &&
                            oso_world_preview.death && oso_cp_spawn_row(row,p) && oso_cp_past_movie();
#endif
        return 1;
#else
        return 0;
#endif
    }
#ifdef OSO_LANDING_H
    if (!previous && oso_landing.preview) {
        if (!landing || landing->tick!=oso_sim || !oso_cp_spawn_row(row,p))
            return oso_cp_check_failure(0,1,"LANDING");
        for (i=0;i<4;i++) if (heroes[i] && !oso_cp_mobile(heroes[i]))
            return oso_cp_check_failure(0,i+1,"BUSY");
    }
#endif
#ifdef OSO_HAS_CHECKPOINT_HEALTH
    {
        OsoEscortPlan plan={0};
        plan.heroes=heroes;
        plan.pos=p;
        plan.cp2=!strncmp(row,"CP2 ",4);
        if (!oso_checkpoint_restore_pair(key,previous ? "previous" : "bin",NULL,&placed_health,
                                         oso_escort_plan,&plan)) return 0;
        if (plan.replay) {
            for (i=0;i<4;i++) p[i]=plan.origin;
            oso_cp_log("REPLAY","GLob_10","ESCORT_FROM_HAND_BACK");
        }
    }
#else
    if (previous) {
#ifdef OSO_HAS_ENTRY
        if (!oso_checkpoint_restore_from(key,"previous")) return 0;
#else
        return 0;
#endif
    } else if (!OSO_CP_LOAD(key)) return 0;
#endif
#ifdef OSO_LANDING_H
    if (!previous && oso_landing.preview && oso_world_preview.hash==oso_restored_hash &&
        oso_cp_past_movie()) {
        for (i=0;i<4;i++) p[i]=landing->pos;
        oso_cp_note_landing("RESTORE",oso_active_roster()&15u,landing);
    }
#endif
    for (i=0;i<4;++i) {
        MTH3D_tdstVector query;
        if (!heroes[i]) continue;
        query=p[i];
#ifdef OSO_LANDING_H
        if (!_stricmp(g_stEngineStructure.szLevelName,"Bast_22"))
            oso_cp_floor_sector(p[i],&query);
#endif
        MEC_vInitTranslation(dyn[i], heroes[i], &p[i]);
        fn_vSectInfoInitForSingleCharacter(heroes[i], &query);
        if (!placed_health) fn_vStandardGameSetHitPoints(st[i],st[i]->ucHitPointsMax);
    }
    oso_cp_remember_origin(p);
    memset(oso_stands,0,sizeof oso_stands);
#ifdef OSO_WIPE_RUNTIME_H
    oso_wipe_commit();
#ifdef OSO_DEATH_HEALTH_H
    if (placed_health) oso_cp_health_receipts(heroes,key,previous);
#endif
#endif
    return 1;
}

static int oso_cp_try_restore(FILE *in, HIE_tdstSuperObject **heroes, int previous, int preview,
                              const OsoStand *landing)
{
    char row[512] = {0};
    int ok = fgets(row,sizeof row,in) && fgetc(in)==EOF && !ferror(in);
#ifdef OSO_WIPE_RUNTIME_H
    if (!preview) {
        oso_wipe_row_size=ok && ftell(in)==(long)strlen(row) ? strlen(row) : 0;
        memcpy(oso_wipe_row,row,oso_wipe_row_size);
    }
#endif
    fclose(in);
    row[strcspn(row,"\r\n")]=0;
    ok = ok && oso_cp_restore(heroes,row,previous,preview,landing);
    if (preview) {
        if (ok) oso_cp_log("PREVIEW",row,"WORLD");
        return ok;
    }
    oso_cp_log(ok ? "RESTORE" : "REJECT",row,previous ? "PREVIOUS" : "WIPE");
    return ok;
}

#if defined(OSO_HAS_ENTRY) && defined(OSO_CREDIT_H)
static int oso_cp_absent(const char *name)
{
    char path[4096];
    return oso_cp_path(path,name) && GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES &&
           GetLastError()==ERROR_FILE_NOT_FOUND;
}
#endif

static int oso_cp_applied_player;

#ifdef OSO_HAS_ENTRY
/* A verified World preview may send the hero into the native fight intro.
 * The script attaches the actor before returning it to the dynamic world.
 * Give that handoff up to one second. Never move an attached actor, force
 * a dismount, publish a new checkpoint or acknowledge the pending restore. */
static int oso_cp_wait_for_release(OsoStand *landing)
{
    unsigned active=oso_active_roster()&15u, i;
    int attached=0;
    if (!oso_sim || oso_sim>60 || !(active&1u) || !oso_cp_host() ||
        oso_dead_mask() || oso_life_wiped() || !SECT_hFatherSector) return 0;
    for (i=0;i<4;++i) if (active & (1u<<i)) {
        HIE_tdstSuperObject *so=(HIE_tdstSuperObject *)oso_player_actor(i+1);
        if (!so || !so->hFatherDyn || !so->hGlobalMatrix || !so->hLocalMatrix ||
            !oso_life_dyn(so) || !oso_std(so)) return 0;
        if (so->hFatherDyn!=gp_stDynamicWorld) attached=1;
    }
#ifdef OSO_LANDING_H
    if (oso_landing.preview && !attached) {
        OsoStand stand;
        if (oso_cp_confirm_landing(oso_player_actor(1),&stand)) *landing=stand;
        else if (oso_sim<60) return 1;
    }
#endif
    if (getenv("OSO_SAVE_SURVEY") && (oso_sim==1 || !attached || oso_sim==60)) {
        char step[16];
        snprintf(step,sizeof step,"%lu",oso_sim);
        oso_cp_log("PREVIEW_STEP",step,attached?"ATTACHED":"READY");
    }
    return attached;
}
#endif

/* The private campaign launcher starts a new process per map. Replay a
 * verified World-only entry once, after roster initialization and before
 * platform/actor logic can observe the destination's default values.
 * The ordinary checkpoint restore still validates and commits the complete
 * pair after this pass. A clean revisit may supply the same World tuple
 * before scripts, but never preview a fallback or apply actor ledgers here. */
static void oso_cp_first_update(void)
{
#if defined(OSO_HAS_ENTRY) && defined(OSO_CREDIT_H)
    static int checked;
    const char *level, *expected, *trace, *campaign, *restart, *late, *base;
    FILE *entry, *out;
    if (checked || oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying)
        return;
    level=g_stEngineStructure.szLevelName;
    if (!*level || !_stricmp(level,"Menu")) return;
    checked=1;
    oso_cp_entry_start();
    campaign=getenv("OSO_CAMPAIGN");
    restart=getenv("OSO_RESTART");
    expected=getenv("OSO_EXPECT_MAP");
#ifdef OSO_RESCUE_REPLAY_H
    /* A generator's first AI pass tests ownership exactly once. Delay it
     * until the arrival or a fallback has been resolved on this host. */
    oso_replay_pending=restart && !strcmp(restart,"1") &&
        expected && !_stricmp(level,expected) && getenv("OSO_DIR") &&
        getenv("R2_REGRESS_OUT") &&
        ((campaign && !strcmp(campaign,"1")) || !_stricmp(level,"Morb_00")) &&
        (!oso_cp_absent("restore.txt") || !oso_cp_absent("checkpoint-state.entry") ||
         !oso_cp_absent("collectibles.entry"));
#endif
    if (!campaign || strcmp(campaign,"1") ||
        !restart || strcmp(restart,"1") || !expected || _stricmp(level,expected) ||
        !oso_cp_host() || oso_sim || !SECT_hFatherSector || !oso_cp_absent("wipe.txt")) return;
    if (!oso_cp_absent("restore.txt")) {
        HIE_tdstSuperObject *heroes[4]={NULL};
        unsigned i,active=oso_active_roster() & 15u;
        /* Never preview a full checkpoint over a pending actor ledger. A
         * pure World arrival below is independent of the deferred ledger. */
        oso_cp_open_arm("Water_10",oso_cp_flight_status,300);
        /* Ski_10's opening moves fixed Ray on its second turn, then
         * launches him across the bridge. Apply CP2 to the whole party
         * only after the native R14 -> R5 -> R3 -> R1 -> R4 landing. */
        oso_cp_open_arm("Ski_10",oso_cp_flight_status,300);
        oso_cp_open_arm("Learn_30",oso_cp_flight_status,300);
        oso_cp_open_arm("Learn_10",oso_cp_learn_release,1800);
        oso_cp_open_arm("GLob_10",oso_cp_glob_status,360);
        if (oso_cp_opening.stage || !oso_cp_absent("collectibles.entry")) return;
        if (!active || (!(active & 1u) && _stricmp(level,"Rhop_10"))) return;
        for (i=0;i<4;++i) if (active & (1u<<i)) {
            heroes[i]=(HIE_tdstSuperObject *)oso_player_actor(i+1);
            if (!heroes[i]) return;
        }
        entry=oso_cp_file("restore.txt","rb");
        if (entry) oso_cp_try_restore(entry,heroes,0,1,NULL);
        return;
    }
    if (!oso_cp_absent("restore-previous.txt")) return;
    entry=oso_cp_file("checkpoint-state.entry","rb");
    if (!entry) return;
    trace=getenv("OSO_ENTRY_TRACE");
    out=trace && !strcmp(trace,"1") ? oso_cp_file("entry-update.log","a") : NULL;
    if (out) {
        fprintf(out,"ENTRY %s\n",level);
        oso_publish_flags(out,1);
        oso_publish_cells(out,1);
    }
    late=out ? getenv("OSO_TEST_LATE_ENTRY") : NULL;
    base=getenv("OSO_TICK_BASE");
    if ((!late || strcmp(late,"1")) && (!base || *base) &&
        oso_saved_transfer_mode(entry,level,0,base ? base : "")) {
        oso_cp_applied_player=1;
#ifdef OSO_RESCUE_REPLAY_H
        /* A player-only arrival has no deferred credit replacement. */
        oso_replay_fixed_ready=oso_cp_absent("collectibles.entry");
#endif
        oso_cp_log("ENTRY",level,"PLAYER");
    }
    fclose(entry);
    if (out) {
        fprintf(out,"APPLIED %d\n",oso_cp_applied_player);
        oso_publish_flags(out,2);
        oso_publish_cells(out,2);
        fclose(out);
    }
#endif
}

#ifdef OSO_HEALTH_RUNTIME
/* Never publish a default-health frame after a rejected entry. The supervisor
 * leaves the committed save in place if a fresh process cannot load it. */
static void oso_cp_health_step(void)
{
    const char *level=g_stEngineStructure.szLevelName;
    if (oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !*level || !_stricmp(level,"Menu") || !oso_health_requested()) return;
    if ((!oso_cp_applied_player && getenv("OSO_HEALTH_ENTRY")) || !oso_health_pending()) {
        oso_cp_log("REJECT",level,"HEALTH");
        exit(EXIT_FAILURE);
    }
}
#endif

static void oso_cp_entry(void)
{
#ifdef OSO_HAS_ENTRY
    FILE *in = oso_cp_applied_player ? NULL : oso_cp_file("checkpoint-state.entry","rb");
#ifdef OSO_WIPE_RUNTIME_H
    if (!oso_cp_applied_player && getenv("OSO_WIPE_DELTA")) exit(EXIT_FAILURE);
#endif
    oso_save_survey("ENTRY");
    if (in) {
        int ok = oso_saved_transfer(in,g_stEngineStructure.szLevelName,0);
        fclose(in);
        oso_cp_log(ok ? "ENTRY" : "REJECT",g_stEngineStructure.szLevelName,"PLAYER");
#ifdef OSO_HEALTH_RUNTIME
        if (!ok && oso_health_requested()) exit(EXIT_FAILURE);
#endif
    }
    in = oso_cp_file("collectibles.entry","rb");
    if (in) {
        int ok = oso_saved_ledger_mode(in,0,oso_cp_applied_player);
        fclose(in);
        oso_cp_log(ok ? "REVISIT" : "REJECT",g_stEngineStructure.szLevelName,"COLLECTIBLES");
#ifdef OSO_HEALTH_RUNTIME
        if (!ok && oso_health_requested()) exit(EXIT_FAILURE);
#endif
    }
#ifdef OSO_WIPE_RUNTIME_H
    if (oso_cp_applied_player) oso_wipe_confirm();
#endif
#endif
}

static int oso_cp_sai(HIE_tdstSuperObject *hero, int slot, MTH3D_tdstVector *pos)
{
    static int initialized[4];
    static unsigned long owner[4];
    static uint64_t generation[4];
    static MTH3D_tdstVector last[4];
    tdstEngineObject *obj;
    MS_tdxHandleTo3dData data;
    POS_tdstCompletePosition *m;
    if (!hero) { initialized[slot]=0; return 0; }
    if (owner[slot]!=oso_owner_id(slot) || generation[slot]!=oso_actor_generation(slot+1)) {
        generation[slot]=oso_actor_generation(slot+1);
        owner[slot]=oso_owner_id(slot);
        initialized[slot]=0;
    }
    obj = HIE_fn_hGetSuperObjectObject(hero);
    if (!obj || !obj->h_3dData) return 0;
    data = (MS_tdxHandleTo3dData)obj->h_3dData;
    m = (POS_tdstCompletePosition *)SAI_fn_p_vGetTableValuePointerOf(
        &data->stGLIObjectMatrix,M_3dData_SAIFlags);
    if (!m) return 0;
    *pos = *POS_fn_p_stGetTranslationVector(m);
    if (!oso_cp_valid(*pos)) return 0;
    if (!initialized[slot]) { initialized[slot]=1; last[slot]=*pos; return 0; }
    if (oso_cp_distance(last[slot],*pos)<0.0001) return 0;
    last[slot] = *pos;
    return 1;
}

static int oso_cp_read_restore;

/* A full Globox save can own awards absent from the previous checkpoint
 * and from map entry. No default frame may escape if both placements fail. */
static void oso_cp_require_escort(void)
{
    const char *required=getenv("OSO_ESCORT_REQUIRED");
    if (required && !strcmp(required,"1")) {
        oso_cp_log("REJECT",g_stEngineStructure.szLevelName,"ESCORT_AWARDS");
        exit(EXIT_FAILURE);
    }
}

unsigned oso_arrival_input_hold(void)
{
#ifdef OSO_LANDING_H
    return oso_cp_learn_hold();
#else
    return 0;
#endif
}

/* During a verified opening, suppress only outgoing world snapshots. The
 * actor, lease and AI loops keep running. Never acknowledge a timed-out
 * placement, even if a later enemy action eventually releases the hero. */
static int oso_cp_world_pending(void)
{
    FILE *result;
    if (!oso_cp_opening.stage) {
        if (!oso_cp_read_restore) {
            /* The launcher visits Menu before the requested map. No
             * placement was attempted there. Keep publication suppressed
             * without touching the map's opening clock or restore files. */
            const char *level=g_stEngineStructure.szLevelName;
            const char *required=getenv("OSO_ESCORT_REQUIRED");
            if (required && !strcmp(required,"1") && (!*level || !_stricmp(level,"Menu"))) {
                const char *expected=getenv("OSO_EXPECT_MAP");
                const char *campaign=getenv("OSO_CAMPAIGN");
                const char *restart=getenv("OSO_RESTART");
                if (expected && !_stricmp(expected,"GLob_10") && campaign && !strcmp(campaign,"1") &&
                    restart && !strcmp(restart,"1")) {
#ifdef OSO_WIPE_RUNTIME_H
                    if (getenv("OSO_WIPE_DELTA") && !oso_wipe_applied &&
                        (oso_sim>60 || oso_life_wiped())) exit(EXIT_FAILURE);
#endif
                    return 1;
                }
            }
            oso_cp_require_escort();
        }
#ifdef OSO_WIPE_RUNTIME_H
        if (getenv("OSO_WIPE_DELTA") && !oso_wipe_applied) {
            if (oso_sim>60 || oso_life_wiped()) exit(EXIT_FAILURE);
            return 1;
        }
#endif
        return 0;
    }
    if (oso_cp_open_hold()) return 1;
    oso_cp_opening.stage=OSO_CP_OPEN_OFF;
    oso_cp_read_restore=1;
    oso_cp_log("REJECT",oso_cp_opening.level,"OPENING");
    oso_cp_require_escort();
#ifdef OSO_WIPE_RUNTIME_H
    if (getenv("OSO_WIPE_DELTA")) exit(EXIT_FAILURE);
#endif
    if (!_stricmp(g_stEngineStructure.szLevelName,oso_cp_opening.level) && !oso_life_wiped())
        oso_cp_entry();
    result=oso_cp_file("restore-result.txt","wb");
    if (result) { fputs("FAIL\n",result); fclose(result); }
    return 0;
}

static void oso_cp_tick(void)
{
    static int forced_done;
    static long last_id = -1;
    /* Fixed actors share one ID space for this map process. Record only
     * committed overlaps, in the same simulation clock as OsoStand. */
    static unsigned long marker_ticks[C_AlwaysObjectType];
    HIE_tdstSuperObject *heroes[4] = {NULL}, *so;
    MTH3D_tdstVector p[4], anchor;
    OsoStand floor[4];
    int i, supported[4] = {0}, native_owner = -1, first = -1;
    unsigned active, pending=oso_cp_pending;
    const char *test;
    OsoStand landing={0};
    /* A delayed marker cannot outlive this roster or a pending resume. */
    oso_cp_pending=0;
    if (oso_shell_active() || oso_ski_active()) {
#ifdef OSO_HAS_ENTRY
        /* These rides start in the first AI pass. An applied player entry
         * excludes both placement files. World I1 has now run, so finish the
         * revisit before mounted pickups or an exit without a dismount. */
        if (!oso_cp_read_restore && oso_cp_applied_player && oso_sim &&
            oso_cp_host() && SECT_hFatherSector &&
            (!_stricmp(g_stEngineStructure.szLevelName,"Ski_60") ||
             !_stricmp(g_stEngineStructure.szLevelName,"Astro_10"))) {
            oso_cp_read_restore=1;
            oso_cp_entry();
        }
#endif
        return;
    }
    if (oso_mine_active() || oso_razor_recovery_active()) return;
#ifdef OSO_HAS_ENTRY
    if (oso_world_preview.active && oso_cp_wait_for_release(&landing)) return;
    /* Retract the live-only preview before reading the authoritative pair
     * again, including on an early return or a rejected primary. */
    if (!oso_end_world_preview()) {
        landing.tick=0;
        oso_cp_log("REJECT",g_stEngineStructure.szLevelName,"PREVIEW_LAYOUT");
    }
#endif
    if (!oso_sim || !oso_cp_host() || !SECT_hFatherSector || oso_cp_open_wait()) return;
    active = oso_active_roster() & 15u;
    if (!active) return;
    for (i=0;i<4;++i) {
        if (!(active & (1u << i))) continue;
        if (first < 0) first = i;
        heroes[i] = (HIE_tdstSuperObject *)oso_player_actor(i + 1);
        if (!heroes[i] || !heroes[i]->hGlobalMatrix || !oso_life_dyn(heroes[i]) ||
            !GAM_fn_hGetCurrentSector(heroes[i])) return;
        p[i] = *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(heroes[i]));
        supported[i] = oso_life_floor(heroes[i],&floor[i]);
    }
    if (!oso_cp_roster(heroes,active)) return;
    for (i=0;i<4;++i) if (!heroes[i]) p[i] = p[first];
    for (i=0;i<4;++i) {
        MTH3D_tdstVector marker;
        if (oso_cp_sai(heroes[i],i,&marker) && native_owner<0) {
            anchor = marker;
            native_owner = i;
        }
    }
    if (!oso_cp_read_restore) {
        FILE *in;
        if (oso_cp_opening.stage) {
            if (oso_scene_active() || oso_scripted_entry() || oso_encounter_kind() ||
                oso_dead_mask() || oso_life_wiped()) return;
            oso_cp_opening.stage=OSO_CP_OPEN_OFF;
            oso_cp_log("OPENING",oso_cp_opening.level,"RELEASE");
        }
        in = oso_cp_file("restore.txt","rb");
        oso_cp_read_restore = 1;
        if (!in) oso_cp_require_escort();
        if (in) {
            int ok = oso_cp_try_restore(in,heroes,0,0,&landing);
            int previous = 0;
#ifdef OSO_LANDING_H
            oso_landing.phase=OSO_LAND_OFF;
#endif
            /* Resolve every candidate before the first post-recovery frame.
             * Never apply map-entry scalars on top of a full checkpoint. */
#ifdef OSO_WIPE_RUNTIME_H
            if (!ok && getenv("OSO_WIPE_DELTA")) exit(EXIT_FAILURE);
#endif
            if (!ok && (in = oso_cp_file("restore-previous.txt","rb")) != NULL)
                previous = oso_cp_try_restore(in,heroes,1,0,NULL);
            if (!ok && !previous) {
                oso_cp_require_escort();
                oso_cp_entry();
            }
            in = oso_cp_file("restore-result.txt","wb");
            if (in) {
                int written=fputs(ok ? "OK\n" : previous ? "PREVIOUS\n" : "FAIL\n",in)>=0;
                if (fclose(in) || !written) exit(EXIT_FAILURE);
            } else {
                oso_cp_require_escort();
            }
#ifdef OSO_WIPE_RUNTIME_H
            if (!in && getenv("OSO_WIPE_DELTA")) exit(EXIT_FAILURE);
            if (ok) oso_wipe_confirm();
#endif
            return;
        }
        oso_cp_entry();
    }
#ifdef OSO_LANDING_H
    oso_cp_gather_opening(heroes,p);
#endif
    /* A wipe must not replace the recovery point with the death frame.
     * Resume scripted encounters from the preceding stable checkpoint:
     * action cursors and boss phase transitions are not scalar save data. */
    if (oso_life_wiped() || oso_scene_active() || oso_encounter_kind() || oso_scripted_entry()) {
        return;
    }
    if (pending || native_owner>=0) {
        int owner=oso_cp_source(pending,active);
        int placement=owner>=0 && oso_cp_owner==oso_owner_id(owner) &&
                      oso_cp_generation==oso_actor_generation(owner+1);
        if (placement) anchor=oso_cp_marker;
        else owner=native_owner;
        if (owner<0 || !oso_cp_script_positions(p,active,owner,anchor,floor,supported)) return;
        if (oso_cp_publish(p,placement ? "PLACEMENT" : "SAI")) oso_cp_native=1;
        return;
    }
    if (oso_dead_mask()) return;
#if defined(OSO_GRAPPLE_PROGRESS_H) && defined(OSO_LANDING_H)
    if (oso_grapple_checkpoint_due() && oso_world_required() &&
        oso_cp_party_ready(heroes,floor,supported,active) && oso_cp_publish(p,"GRAPPLE")) return;
#endif
#if defined(OSO_CP_CAGE_GRANT) && defined(OSO_LANDING_H)
    if (oso_cp_cage_pending() && oso_cp_party_ready(heroes,floor,supported,active) &&
        oso_cp_publish(p,"CAGE")) return;
    if (oso_cp_gate_due() && oso_cp_party_ready(heroes,floor,supported,active) &&
        oso_cp_publish(p,"GATE")) return;
#endif
    test = getenv("OSO_TEST_CHECKPOINT");
    if (test && !forced_done && !getenv("OSO_TICK_BASE")) {
        unsigned long at = strtoul(test,NULL,10);
        if (at == 1) at = 90;
        if (at && oso_sim >= at) {
            forced_done = oso_cp_publish(p,"TEST");
            return;
        }
    }
    if (oso_cp_native || forced_done || !gp_stDynamicWorld) return;
    for (so=gp_stDynamicWorld->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        MS_tdxHandleToStandardGame st = oso_std(so);
        char model[16], family[16];
        if (!st || !so->hGlobalMatrix || !(st->ucMiscFlags & GAM_C_Active) ||
            (st->ucMiscFlags & (GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            st->otObjectPersonalType == last_id || st->otObjectPersonalType < 0 ||
            st->otObjectPersonalType >= C_AlwaysObjectType ||
            st->otObjectModelType < 0 || st->otObjectFamilyType < 0) continue;
        anchor = *POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so));
        for (i=0;i<4;++i)
            if (supported[i] && oso_cp_distance(anchor,p[i]) <= 2.25) break;
        if (i == 4) continue;
        oso_type_label(model,st->otObjectModelType,1);
        oso_type_label(family,st->otObjectFamilyType,0);
        if (!strcmp(model,"CHR_CheckP") && !strcmp(family,"GenCheckpoint")) {
            long id=st->otObjectPersonalType;
            int eligible[4],owner,j;
            for (j=0;j<4;j++) {
                eligible[j]=supported[j];
#ifdef OSO_LANDING_H
                if (eligible[j] && !oso_cp_mobile(heroes[j])) eligible[j]=0;
#endif
            }
            owner=oso_cp_overlap_positions(p,active,anchor,floor,eligible,marker_ticks[id]);
            if (owner<0) continue;
#ifdef OSO_HAS_CHECKPOINT_HEALTH
            if (oso_cp_publish_marker(p,"OVERLAP",!_stricmp(g_stEngineStructure.szLevelName,"GLob_10") ?
                    oso_replay_contact(so,anchor,active,owner,p) : 0)) {
#else
            if (oso_cp_publish(p,"OVERLAP")) {
#endif
                last_id=id;
                marker_ticks[id]=oso_sim;
                if (oso_life_log) {
                    OsoStand *prior=oso_last_support(owner,&floor[owner]);
                    if (prior)
                        fprintf(oso_life_log,"MARKER_SAVE %s %lu %ld %d %u %d %.9g %.9g %.9g %.9g %.9g %.9g\n",
                                g_stEngineStructure.szLevelName,oso_cp_publish_key(),last_id+1,owner+1,active,
                                oso_cp_origin.active,anchor.xX,anchor.xY,anchor.xZ,
                                prior->pos.xX,prior->pos.xY,prior->pos.xZ);
                }
            }
            return;
        }
    }
}
#endif

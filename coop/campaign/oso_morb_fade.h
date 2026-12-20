/* GameEng.c after oso_director.h. Morb_00 #81/#82 and GLob_30 #46
 * share the three rule shapes. Only evaluate private, immediate copies
 * of I2/I3. See morb_fade_profiles.py and canopy_profiles.py. */
#ifndef OSO_MORB_FADE_H
#define OSO_MORB_FADE_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* PC depth, type, operand. Real operands are IEEE bits. Negative tokens
 * denote relocations, never replacement values for the game. */
typedef struct { unsigned char depth,type; int arg; } OsoFadeNode;
enum { MF_I2=-1, MF_I3=-2, MF_HERO=-3, MF_GLOB=-4, MF_MORB=-5 };
static const OsoFadeNode oso_fade_init[]={
    {1,4,341},{2,12,8},{1,4,69},{2,28,MF_I2},{0,8,0}
};
static const OsoFadeNode oso_fade_entry[]={
    {1,0,0},{2,1,6},{3,3,3},{4,0,12},{3,13,0x41a00000},{1,0,8},
    {2,4,341},{3,12,1},{2,2,24},{3,0,12},{3,4,11},{4,12,1},
    {2,4,69},{3,28,MF_I3},{0,8,0}
};
static const OsoFadeNode oso_fade_plane[]={
    {1,2,11},{2,11,0},{2,3,32},{3,2,4},{4,2,2},{5,2,24},
    {6,0,12},{6,3,5},{7,0,11},{5,12,36},{3,12,0},{3,12,255},
    {1,2,24},{2,0,12},{2,4,11},{3,12,1},
    {1,2,24},{2,0,12},{2,4,12},{3,11,0},
    {1,0,0},{2,1,6},{3,11,0},{3,13,0x437a0000},{1,0,8},
    {2,2,11},{3,2,12},{4,23,MF_HERO},{4,11,16},{3,12,0},
    {2,0,4},{3,1,8},{4,11,0},{4,13,0},{2,0,8},
    {3,4,1},{4,23,MF_HERO},{4,3,43},{5,23,MF_HERO},
    {3,0,0},{4,1,75},{5,12,30},{3,0,8},
    {4,4,343},{5,12,210},{5,12,1},{4,4,86},{5,20,MF_GLOB},
    {3,0,9},{4,4,343},{5,12,118},{5,12,1},{4,4,86},{5,20,MF_MORB},{0,8,0}
};
static const char *const oso_fade_names[]={"ARG_Transparence_Light_I1","ARG_Transparence_Light_I2"};

typedef struct {
    HIE_tdstSuperObject *actor,*world,*main,*hero;
    AI_tdstIntelligence *ai;
    AI_tdstComport *table;
    AI_tdstNodeInterpret *entry,*plane;
    tdstEngineObject *recipient;
    MS_tdxHandleToStandardGame standard;
    MS_tdxHandleTo3dData draw;
    char *alpha,*vars;
    unsigned long owner,connection;
    uint64_t lease;
    long submap,mask,draw_mask;
    float before,last;
    unsigned seat,index;
    int displayed;
} OsoFade;
static OsoFade oso_fades[2];

/* No command in either tree schedules an action, macro or continuation. */
typedef struct {
    OsoFade *pin;
    AI_tdstNodeInterpret *copy;
    unsigned long frame;
    unsigned hp;
    int entering,previous,sampled,saving,consumed,failed;
} OsoFadeRun;
static OsoFadeRun *oso_fade_run;
int oso_morb_fade_running;

static void oso_fr_reset(void);
void oso_morb_fade_reset(void)
{
    oso_fr_reset();
    if (oso_fade_run) oso_fade_run->failed=1;
    memset(oso_fades,0,sizeof oso_fades);
}

static int oso_fade_index(HIE_tdstSuperObject *actor)
{
    MS_tdxHandleToStandardGame st;
    const char *dir,*opt;
    int index;
    /* Slots are visit-local. Reserve malformed records too, so that a
     * mismatched #46 cannot fall through to a generic controller exit. */
    if (oso_director_map_equal(g_stEngineStructure.szLevelName,"Morb_00")) {
        if (oso_seat() || !(st=oso_std(actor)) || st->otObjectPersonalType<80 ||
            st->otObjectPersonalType>81) return -1;
        index=(int)st->otObjectPersonalType-80;
    } else if (oso_director_map_equal(g_stEngineStructure.szLevelName,"GLob_30")) {
        if (oso_seat() || !(st=oso_std(actor)) || st->otObjectPersonalType!=45) return -1;
        index=0;
    } else return -1;
    dir=getenv("OSO_DIR");
    opt=getenv("OSO_CAMPAIGN");
    return dir && *dir && opt && !strcmp(opt,"1") ? index : -1;
}

static int oso_fade_shape(OsoFade *s,AI_tdstNodeInterpret *n,const OsoFadeNode *spec)
{
    for (;;++spec,++n) {
        if (n->eType!=spec->type || n->ucDepth!=spec->depth) return 0;
        switch (spec->arg) {
        case MF_I2: if (n->uParam.pComport!=s->table+1) return 0; break;
        case MF_I3: if (n->uParam.pComport!=s->table+2) return 0; break;
        case MF_HERO:
            if (n->uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(s->main)) return 0;
            break;
        case MF_GLOB: case MF_MORB:
            if (!n->uParam.szString || strcmp(n->uParam.szString,
                spec->arg==MF_GLOB ? "glob_10" : "morb_10$01$00")) return 0;
            break;
        default:
            if (n->uParam.lValue!=spec->arg) return 0;
            if (!spec->depth) return 1;
        }
    }
}

static AI_tdstMind *oso_fade_mind(tdstEngineObject *obj)
{
    return obj && obj->h_Brain ? obj->h_Brain->p_stMind : NULL;
}

/* Re-resolve the physical instance, not just its shared script. The one
 * float lives in the current DSG buffer; there is no instance init buffer. */
static int oso_fade_controller(OsoFade *s,int bind)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame st;
    const char *name,*expected=getenv("OSO_EXPECT_MAP");
    AI_tdstMind *mind;
    AI_tdstScriptAI *script;
    AI_tdstComport *c;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    int found=0,i;
    int canopy=oso_director_map_equal(g_stEngineStructure.szLevelName,"GLob_30");
    long personal=canopy ? 45 : 80+(long)s->index;
    if (s->index>(canopy ? 0u : 1u) || !s->actor || !s->world || s->world!=gp_stDynamicWorld ||
        !oso_director_host() || !expected || !oso_director_map_equal(expected,canopy ? "GLob_30" : "Morb_00") ||
        !oso_visit_started || !oso_world_required() || oso_world_preview.active ||
        oso_stage==OSO_ENCOUNTER_DEFEATED || oso_collect==2 || oso_life_wiped() ||
        oso_reconnecting() || oso_scene_active() || oso_control_sequence() ||
        g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.lSubMapNumber!=s->submap || g_stEngineStructure.g_hNextMainActor ||
        s->main!=g_stEngineStructure.g_hMainActor || !(st=oso_std(s->main)) ||
        st->h_SuperObject!=s->main || st->otObjectPersonalType || st->otObjectFamilyType ||
        st->otObjectModelType || (st->ucMiscFlags&GAM_C_Always)) return 0;
    for (so=s->world->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
        st=oso_std(so);
        if (!st || st->otObjectPersonalType!=personal) continue;
        if (found || so!=s->actor || so->hFatherDyn!=s->world || !so->hGlobalMatrix ||
            st->h_SuperObject!=so || st->otObjectFamilyType!=(canopy ? 16 : 26) ||
            st->otObjectModelType!=(canopy ? 24 : 35) ||
            (canopy && !(st->ulCustomBits&(1ul<<29))) ||
            !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
            (st->ulCustomBits&GAM_C_CustBitNoAI) ||
            !(name=fn_szFindPersonalTypeNameOfPersonalType(st->otObjectPersonalType)) ||
            strcmp(name,oso_fade_names[s->index])) return 0;
        found=1;
    }
    if (!found || !(mind=oso_fade_mind(HIE_fn_hGetSuperObjectObject(s->actor))) ||
        mind->p_stIntelligence!=s->ai || mind->p_stReflex || !s->ai || s->ai->p_stCurrentSchedule ||
        !s->ai->p_p_stScriptAI || !(script=*s->ai->p_p_stScriptAI) || script->ulNbComport!=3 ||
        !(c=script->p_stComport) || !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        mem->p_cDsgMemBufferInit || !mem->p_p_stDsgVar || !(model=*mem->p_p_stDsgVar) ||
        model->ucNbDsgVar!=1 || model->ulSize!=4 || !(v=model->p_stDsgVarInfo) ||
        v->ulOffsetInDsgMem || v->eDsgVarTypeId!=7 || v->eSaveType) return 0;
    for (i=0;i<3;i++) if (c[i].ucNbRules!=1 || c[i].p_stSchedule ||
        !c[i].p_stRules || !c[i].p_stRules->p_stNodeInterpret) return 0;
    if (bind) {
        s->table=c;
        s->alpha=mem->p_cDsgMemBuffer;
        s->entry=c[1].p_stRules->p_stNodeInterpret;
        s->plane=c[2].p_stRules->p_stNodeInterpret;
    }
    return s->table==c && s->alpha==mem->p_cDsgMemBuffer &&
        s->entry==c[1].p_stRules->p_stNodeInterpret && s->plane==c[2].p_stRules->p_stNodeInterpret &&
        oso_fade_shape(s,c->p_stRules->p_stNodeInterpret,oso_fade_init) &&
        oso_fade_shape(s,s->entry,oso_fade_entry) && oso_fade_shape(s,s->plane,oso_fade_plane);
}

/* Reuse the director's Morb live/unique body checks and the relay socket
 * generation check from direct exits. A reconnect can retain owner AND lease. */
static int oso_fade_body(OsoFade *s,unsigned seat,unsigned live,int bind)
{
    HIE_tdstSuperObject *hero=oso_morb_hero(seat,live);
    tdstEngineObject *obj,*main;
    AI_tdstMind *m,*base;
    AI_tdstDsgMem *mem,*src;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    if (!hero || !s->main || !(main=HIE_fn_hGetSuperObjectObject(s->main)) ||
        !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !obj->h_3dData ||
        !(base=oso_fade_mind(main)) || !(m=oso_fade_mind(obj)) ||
        !m->p_stAIModel || m->p_stAIModel!=base->p_stAIModel ||
        !(mem=m->p_stDsgMem) || !(src=base->p_stDsgMem) || !mem->p_cDsgMemBuffer ||
        !mem->p_p_stDsgVar || mem->p_p_stDsgVar!=src->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=115 || model->ulSize!=523 ||
        !(v=model->p_stDsgVarInfo) || v[16].ulOffsetInDsgMem!=515 ||
        v[16].eDsgVarTypeId || v[16].eSaveType ||
        (seat!=1 && (obj->h_3dData==main->h_3dData || mem->p_cDsgMemBuffer==src->p_cDsgMemBuffer)))
        return 0;
    if (bind) {
        s->seat=seat;
        s->hero=hero;
        s->owner=oso_owner_id(seat-1);
        s->lease=oso_actor_generation(seat);
        s->recipient=obj;
        s->standard=oso_std(hero);
        s->draw=obj->h_3dData;
        s->vars=mem->p_cDsgMemBuffer;
    }
    return hero==s->hero && obj==s->recipient && s->standard==oso_std(hero) &&
        s->draw==obj->h_3dData && mem->p_cDsgMemBuffer==s->vars &&
        s->owner==oso_owner_id(seat-1) && s->lease==oso_actor_generation(seat);
}

static int oso_fade_live(OsoFade *s)
{
    return s->seat && s->world==gp_stDynamicWorld && s->main==g_stEngineStructure.g_hMainActor &&
        oso_fade_body(s,s->seat,oso_campaign_live(1)&~oso_fresh_clones(),0);
}

static int oso_fade_connected(OsoFade *s)
{
    return s->connection && s->connection==oso_direct_connection(s->seat);
}

static int oso_fade_paused(void)
{
    return oso_party_paused() || GAM_g_bEngineFrozen || GAM_g_bInGameMenu;
}

#include "oso_fade_recovery.h"

/* Cancellation only revokes the proof; do not write
 * behavior, alpha DSG, DSG16 or HP. Undo our display only on the same live
 * lease, and only if nobody else has since changed the transparency. */
static void oso_fade_cancel(OsoFade *s)
{
    oso_fr_cancel(s);
    if (s->displayed && oso_director_host() && !oso_reconnecting() && !oso_life_wiped() &&
        !g_stEngineStructure.g_hNextMainActor && s->submap==g_stEngineStructure.lSubMapNumber &&
        oso_fade_live(s) && oso_fade_connected(s) &&
        !(s->hero->lDrawModeMask&GLI_C_lIsNotGrided) && !(s->draw->lDrawMask&GLI_C_lIsNotGrided) &&
        s->hero->fTransparenceLevel==s->last) {
        s->hero->lDrawModeMask|=s->mask&GLI_C_lIsNotGrided;
        s->draw->lDrawMask|=s->draw_mask&GLI_C_lIsNotGrided;
        s->hero->fTransparenceLevel=s->before;
        PLA_fn_vUpdateTransparencyForModules(s->hero);
    }
    *s=(OsoFade){0};
}

/* Also run on reconnect frames, when the engine skips actor AI. */
static void oso_morb_fade_tick(void)
{
    unsigned i;
    oso_fr_poll();
    for (i=0;i<2;i++) {
        OsoFade *s=oso_fades+i;
        if (s->seat && (!oso_fade_controller(s,0) || !oso_fr_watch(s,1) ||
            s->ai->p_stCurrentComport!=s->table+2 || s->ai->p_stPrevComport!=s->table+1))
            oso_fade_cancel(s);
    }
}

/* Choose only the operand of the native I2 comparison. No radius or
 * signed-plane test here. Equal distances keep the lower seat. */
static int oso_fade_choose_except(OsoFade *s,unsigned long blocked_bits)
{
    unsigned seat,live=oso_campaign_live(1)&~oso_fresh_clones();
    float best=MTH_C_InfinitPlus;
    for (seat=1;seat<=4;seat++) {
        OsoFade candidate=*s;
        float square;
        if (!oso_fade_body(&candidate,seat,live,1) ||
            (candidate.standard->ulCustomBits&blocked_bits)) continue;
        square=oso_morb_square(s->actor,candidate.hero);
        if (square>=0 && square<best) { best=square; *s=candidate; }
    }
    return s->seat!=0;
}

static int oso_fade_choose(OsoFade *s) { return oso_fade_choose_except(s,0); }

static int oso_fade_current(OsoFadeRun *r)
{
    OsoFade *s=r->pin;
    MS_tdxHandleToStandardGame st;
    int i=r->entering ? 1 : 2;
    return !r->failed && !r->consumed && !oso_fade_paused() &&
        r->frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
        g_ucNRule==1 && !ucIsInSchedule && !g_ucIsInMacro && g_p_stIntelligence==s->ai &&
        !g_stEngineStructure.g_hNextMainActor && s->submap==g_stEngineStructure.lSubMapNumber &&
        (st=oso_std(s->actor)) && st->h_SuperObject==s->actor && (st->ucMiscFlags&GAM_C_Active) &&
        !(st->ucMiscFlags&GAM_C_DesactivateAtAll) && !(st->ulCustomBits&GAM_C_CustBitNoAI) &&
        (st->otObjectPersonalType!=45 || (st->ulCustomBits&(1ul<<29))) &&
        s->ai->p_stCurrentComport==s->table+i && s->ai->p_stPrevComport==s->table+i-1 &&
        (r->entering ? oso_fade_live(s) && (!s->connection || oso_fade_connected(s)) :
         oso_fr_watch(s,0));
}

/* Function.c after native evaluation. I2 measures controller -> hero.
 * I3 reverses the pair: Me is the target, whose inverse rotation supplies
 * signed local Y. Only native control flow can establish the trigger. */
void oso_morb_fade_sample(void *actor,void *origin,void *target,void *next,int axis,float d)
{
    OsoFadeRun *r=oso_fade_run;
    if (!r || r->pin->actor!=actor) return;
    if (r->previous!=0 || r->sampled || !oso_fade_current(r) ||
        !(d>-MTH_C_InfinitPlus && d<MTH_C_InfinitPlus) ||
        (r->entering ? axis || next!=r->copy+4 || origin!=actor || target!=r->pin->hero || d<0 :
         !axis || next!=r->copy+9 || origin!=r->pin->hero || target!=actor)) r->failed=1;
    else r->sampled=1;
}

/* Inside the existing combat/HP guards. Verify the evaluated recipient
 * and value before writing, then require evidence the setter actually ran. */
int oso_morb_fade_hp(void *actor,void *next,void *object,long hp)
{
    OsoFadeRun *r=oso_fade_run;
    if (!r) return oso_fade_index(actor)<0;
    if (actor!=r->pin->actor || r->entering || r->previous!=35 || r->saving || r->hp ||
        next!=r->copy+39 || object!=r->pin->recipient || !oso_fade_current(r) ||
        !oso_fr_watch(r->pin,0) || hp!=(long)r->pin->standard->ucHitPoints) {
        r->failed=1;
        return 0;
    }
    oso_fr_forget(r->pin->index);
    r->saving=1;
    return 1;
}

void oso_morb_fade_saved(void *actor,void *next,void *object,unsigned hp)
{
    OsoFadeRun *r=oso_fade_run;
    if (!r || actor!=r->pin->actor) return;
    if (!r->saving || r->previous!=35 || r->hp || next!=r->copy+39 ||
        object!=r->pin->recipient || !oso_fade_current(r) ||
        hp!=r->pin->standard->ucHitPoints || hp!=r->pin->standard->ucSaveHitPoints) r->failed=1;
    else r->hp=hp;
}

static int oso_fade_saved(OsoFadeRun *r)
{
    return r->hp && r->hp==r->pin->standard->ucHitPoints &&
        r->hp==r->pin->standard->ucSaveHitPoints;
}

/* Observe commands reached by the real interpreter. If8 uses gcGlobAleat,
 * not a frame modulus. The two SetUsedExitIdentifier commands are distinct. */
int oso_morb_fade_step(void *actor,AI_tdstNodeInterpret *node)
{
    OsoFadeRun *r=oso_fade_run;
    OsoFade *s;
    int prev,at;
    float alpha;
    if (!r || actor!=r->pin->actor) return 1;
    s=r->pin;
    if (r->consumed) return !r->failed && r->previous==46 && node==r->copy+48; /* native Else skip */
    oso_fr_after_save(r);
    if (!oso_fade_current(r)) goto fail;
    prev=r->previous;
    for (at=0;at<(r->entering ? 14 : 54);at++) if (node==r->copy+at) break;
    r->previous=at;
    if (at==0 && prev==-1) return 1;
    if (r->entering) {
        if (at==6 && prev==0 && r->sampled && (s->connection=oso_direct_connection(s->seat))) return 1;
        if (at==8 && prev==6) {
            s->before=s->last=s->hero->fTransparenceLevel;
            s->mask=s->hero->lDrawModeMask;
            s->draw_mask=s->draw->lDrawMask;
            s->displayed=1;
            return 1;
        }
        if (at==12 && prev==8 && !(s->hero->lDrawModeMask&GLI_C_lIsNotGrided) &&
            oso_fade_connected(s)) return 1;
        goto fail;
    }
    memcpy(&alpha,s->alpha,sizeof alpha);
    if (!r->sampled || !(alpha>=0 && alpha<=255)) goto fail;
    switch (at) {
    case 12: if (prev==0) return 1; break;
    case 16: if (prev==12 && !(s->hero->lDrawModeMask&GLI_C_lIsNotGrided)) return 1; break;
    case 20:
        if (prev==16 && s->hero->fTransparenceLevel==alpha) {
            oso_fr_effect(s,20);
            s->last=alpha;
            return 1;
        }
        break;
    case 25: if (prev==20 && alpha<250) return 1; break;
    case 30: if (prev==25 && !s->vars[515]) { oso_fr_effect(s,30); return 1; } break;
    case 35: if (prev==30 && alpha==0) return 1; break;
    case 39: if (prev==35 && oso_fade_saved(r)) return 1; break;
    case 43: case 49:
        if (prev==39 && !!(oso_std(s->actor)->ulCustomBits&(1ul<<29))==(at==43) &&
            oso_fade_saved(r) && oso_fade_connected(s)) return 1;
        break;
    case 46: case 52: if (prev==at-3 && oso_fade_saved(r)) return 1; break;
    }
fail:
    r->failed=1;
    return 0;
}

/* Additional veto only. Consume even on rejection. The original authority,
 * save lock, native ChangeMap, and campaign transfer still own the exit. */
int oso_morb_fade_allow(void *actor,void *next,int autosave,const char *literal)
{
    OsoFadeRun *r=oso_fade_run;
    OsoFade *s;
    int i=oso_fade_index(actor),ok,glob,at;
    if (!r) {
        if (i<0 && actor && (actor==oso_fades[0].actor || actor==oso_fades[1].actor))
            i=actor==oso_fades[0].actor ? 0 : 1;
        if (i<0) return 1;
        oso_fade_cancel(oso_fades+i);
        return 0;
    }
    s=r->pin;
    at=r->previous;
    glob=at==46;
    ok=i>=0 && s==oso_fades+i && actor==s->actor && autosave==1 && !r->entering &&
        (glob || at==52) && next==r->copy+at+2 && literal==s->plane[at+1].uParam.szString &&
        oso_fade_current(r) && oso_fade_controller(s,0) && oso_fade_connected(s) &&
        oso_fade_saved(r) && !s->vars[515] && s->hero->fTransparenceLevel==0 &&
        !!(oso_std(s->actor)->ulCustomBits&(1ul<<29))==glob &&
        g_stEngineStructure.ucPreviousLevel==(glob ? 210 : 118) &&
        g_stEngineStructure.ucExitIdToQuitPrevLevel==1;
    r->consumed=1;
    if (!ok) r->failed=1;
    oso_ai_observe(s->actor,1,"MORB_FADE_EXIT_SEAT",ok ? (int)s->seat : 0);
    return ok;
}

/* Intell.c after rule lookup. 0 passes through, 1 evaluated, -1 finishes
 * just this rule. Re-entry requires the real I2 comparison and I2->I3 edge. */
int oso_morb_fade_rule(HIE_tdstSuperObject *actor,AI_tdstIntelligence *ai,
                       AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int at_start)
{
    AI_tdstNodeInterpret copy[55];
    OsoFadeRun run={0};
    OsoFade *s;
    AI_tdstComport *c;
    int i,index=oso_fade_index(actor);
    if (index<0) {
        if (!actor || (actor!=oso_fades[0].actor && actor!=oso_fades[1].actor)) return 0;
        oso_fade_cancel(oso_fades+(actor==oso_fades[1].actor));
        return -1;
    }
    s=oso_fades+index;
    if (oso_fade_run) { oso_fade_run->failed=1; return -1; }
    if (!ai || !tree || !at_start || g_p_stIntelligence!=ai || g_ucNRule!=1 ||
        g_ucIsInMacro || ucIsInSchedule || !ai->p_p_stScriptAI || !*ai->p_p_stScriptAI ||
        (*ai->p_p_stScriptAI)->ulNbComport!=3 || !(c=(*ai->p_p_stScriptAI)->p_stComport)) goto reject;
    if (oso_fr_wait((unsigned)index,actor,ai,tree)) return -1;
    if (ai->p_stCurrentComport==c) {
        oso_fade_cancel(s);
        return 0; /* native frequency 8, ChangeMyComport(I2) */
    }
    run.entering=ai->p_stCurrentComport==c+1;
    if (run.entering) {
        oso_fade_cancel(s);
        s->index=(unsigned)index;
        s->actor=actor;
        s->main=g_stEngineStructure.g_hMainActor;
        s->world=gp_stDynamicWorld;
        s->submap=g_stEngineStructure.lSubMapNumber;
        s->ai=ai;
    }
    if (actor!=s->actor || ai!=s->ai || !oso_fade_controller(s,run.entering) ||
        tree!=(run.entering ? s->entry : s->plane) ||
        (run.entering ? !oso_fade_choose(s) : !oso_fr_watch(s,0))) goto reject;
    /* A menu is not an I3 cancellation. Keep only a still-current pin;
     * never carry an unevaluated I2 candidate through the pause. */
    if (oso_fade_paused()) {
        if (run.entering || ai->p_stCurrentComport!=c+2 || ai->p_stPrevComport!=c+1) goto reject;
        return -1;
    }
    run.pin=s;
    run.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    run.copy=copy;
    run.previous=-1;
    if (!oso_fade_current(&run)) goto reject;
    for (i=0;i<(run.entering ? 15 : 55);i++) {
        copy[i]=tree[i];
        copy[i].uwNodeToSkip=0;
        if (copy[i].eType==E_ti_PersoRef ||
            (copy[i].eType==E_ti_KeyWord && copy[i].uParam.lValue==eKeyWord_MainActor)) {
            copy[i].eType=E_ti_PersoRef;
            copy[i].uParam.p_stEngObjValue=s->recipient;
        }
    }
    oso_fade_run=&run;
    oso_morb_fade_running=1;
    fn_p_stIntelligenceEvalTreeEngine(actor,copy,value);
    oso_morb_fade_running=0;
    oso_fade_run=NULL;
    if (run.failed) goto reject;
    if (run.consumed) {
        /* Accepted cross-map requests have synchronously left ModePlaying.
         * A later policy/save-lock veto also consumes this traversal. */
        oso_fade_cancel(s);
    } else if (run.entering) {
        if (run.previous==0 && ai->p_stCurrentComport==c+1) *s=(OsoFade){0};
        else if (run.previous==12 && ai->p_stPrevComport==c+1 && ai->p_stCurrentComport==c+2 &&
                 oso_fade_live(s) && oso_fade_connected(s)) {
            oso_fr_edge(s);
            oso_ai_observe(actor,1,"MORB_FADE_OWNER_SEAT",(int)s->seat);
        } else goto reject;
    } else if ((run.previous!=20 && run.previous!=30) || !oso_fade_current(&run)) goto reject;
    return 1;
reject:
    oso_fade_cancel(s);
    return -1;
}
#endif

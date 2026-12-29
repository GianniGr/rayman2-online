/* GameEng.c via oso_director.h, after the Poloc DSG reader.
 * The guest exception admits one ordinary AI pass. Only the authoritative
 * interpreter can open a vote. Neither path writes a bit, DSG or comport. */
#ifndef OSO_LY_RESCUE_H
#define OSO_LY_RESCUE_H
#include <stddef.h>
#include <string.h>

static void oso_dispatch(const OsoRule *);
static struct {
    HIE_tdstSuperObject *world,*inactive,*machine,*thx,*ray,*proxy,*speaker;
    AI_tdstMind *controller,*movie,*reader;
    unsigned long frame,token;
    unsigned page;
    int complete,showing,answered,invalid;
} oso_ly;

static void oso_ly_reset(void)
{
    memset(&oso_ly,0,sizeof oso_ly);
    oso_ly_applied=(OsoGuestSwitch){0};
}

/* Find by identity first. A second copy even on the opposite list, a
 * recycled personal number, or a stale wrapper invalidates the lookup. */
static HIE_tdstSuperObject *oso_ly_find(long id,long family,long model,const char *name)
{
    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld},*so,*found=NULL;
    const char *label;
    int i;
    if (!roots[0] || !roots[1] || roots[0]==roots[1]) return NULL;
    for (i=0;i<2;++i) {
        for (so=roots[i]->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (!st || st->otObjectPersonalType!=id-1) continue;
            if (found || so->hFatherDyn!=roots[i] || st->h_SuperObject!=so ||
                st->otObjectFamilyType!=family || st->otObjectModelType!=model ||
                (st->ucMiscFlags&GAM_C_Always) || (i && (st->ucMiscFlags&GAM_C_Active)) ||
                !(label=fn_szFindPersonalTypeNameOfPersonalType(id-1)) || strcmp(label,name))
                return NULL;
            found=so;
        }
    }
    return found;
}

static AI_tdstMind *oso_ly_mind(HIE_tdstSuperObject *so,unsigned count,unsigned fields,
                                unsigned bytes,unsigned from,unsigned to)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    AI_tdstMind *m;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *c;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *vars;
    if (!st || so->hFatherDyn!=gp_stDynamicWorld ||
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll|GAM_C_Always))!=GAM_C_Active ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_Brain || !(m=obj->h_Brain->p_stMind) ||
        !(ai=m->p_stIntelligence) || !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport!=count || !(c=table->p_stComport) || ai->p_stCurrentSchedule ||
        !from || !to || from>count || to>count || ai->p_stPrevComport!=c+from-1 ||
        ai->p_stCurrentComport!=c+to-1 || !(mem=m->p_stDsgMem) || !mem->p_p_stDsgVar ||
        !(vars=*mem->p_p_stDsgVar) || vars->ucNbDsgVar!=fields || vars->ulSize!=bytes ||
        !vars->p_stDsgVarInfo || !mem->p_cDsgMemBuffer) return NULL;
    return m;
}

static int oso_ly_rule(AI_tdstMind *m,unsigned rule)
{
    return m && g_p_stIntelligence==m->p_stIntelligence && g_ucNRule==rule &&
           !g_ucIsInMacro && !ucIsInSchedule;
}

static int oso_ly_link(AI_tdstMind *m,unsigned index,unsigned offset,void *expected)
{
    const char *field=oso_poloc_field(m,index,eDsgVarType_Perso,sizeof expected);
    return expected && field && field==m->p_stDsgMem->p_cDsgMemBuffer+offset &&
           !memcmp(field,&expected,sizeof expected);
}

/* DSG2..5 are four consecutive Perso slots at 92,96,100,104 on PC.
 * The isolated fixture can also represent those slots with wide pointers. */
static int oso_ly_cast_link(AI_tdstMind *m,unsigned index,void *expected)
{
    return oso_ly_link(m,index,92+(index-2)*(unsigned)sizeof expected,expected);
}

static int oso_ly_value(AI_tdstMind *m,unsigned index,unsigned offset,unsigned type,int value)
{
    size_t size=type==eDsgVarType_Integer ? sizeof(int) : 1;
    const char *field=oso_poloc_field(m,index,type,size);
    return field && field==m->p_stDsgMem->p_cDsgMemBuffer+offset &&
           (size==1 ? (unsigned char)*field==value : !memcmp(field,&value,size));
}

/* I2r1 resets the counter; r1..3 reference ENGINE objects, not the
 * SuperObject pointers used in DSG. Check each relocated operand. */
static int oso_ly_panels(AI_tdstComport *c,unsigned retired)
{
    static const long ids[]={19,22,23};
    static const char *const names[]={
        "OLP_Sparadrap_Machine_1","OLP_Sparadrap_machine_2","OLP_Sparadrap_Machine_3"};
    unsigned i;
    for (i=0;i<3;++i) {
        HIE_tdstSuperObject *panel=oso_ly_find(ids[i],14,18,names[i]);
        MS_tdxHandleToStandardGame st=oso_std(panel);
        AI_tdstNodeInterpret *n=c->p_stRules[i].p_stNodeInterpret;
        int active,rule=0;
        if (!st || !n || oso_local_puzzle(panel)!=OSO_PUZZLE_PANEL ||
            st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
            st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded) return 0;
        active=panel->hFatherDyn==gp_stDynamicWorld;
        if (!(retired&(1u<<i))) {
            if (oso_ly_mind(panel,3,2,5,1,2)) rule=2;
            else if (oso_ly_mind(panel,3,2,5,2,3)) rule=3;
            else return 0;
        } else if (!oso_panel_retired(ids[i],st->ucMiscFlags)) return 0;
        if (!oso_panel_observable(ids[i],st->ucMiscFlags,active,rule)) return 0;
        if (!i) {
            if (n[0].eType!=2 || n[0].uParam.lValue!=11 || n[1].eType!=11 ||
                n[1].uParam.lValue || n[2].eType!=12 || n[2].uParam.lValue) return 0;
            n+=3;
        }
        if (n[0].eType!=0 || n[0].uParam.lValue!=1 || n[1].eType!=E_ti_Condition ||
            n[1].uId.eCondId!=eCond_IsValidObject || n[2].eType!=E_ti_PersoRef ||
            n[2].uParam.p_stEngObjValue!=HIE_fn_hGetSuperObjectObject(panel) ||
            n[3].eType!=0 || n[3].uParam.lValue!=8 || n[4].eType!=2 ||
            n[4].uParam.lValue!=9 || n[5].eType!=11 || n[5].uParam.lValue ||
            n[6].ucDepth) return 0;
    }
    return 1;
}

static AI_tdstNodeInterpret *oso_ly_machine(AI_tdstMind *m,unsigned retired)
{
    AI_tdstComport *c=(*m->p_stIntelligence->p_p_stScriptAI)->p_stComport;
    AI_tdstNodeInterpret *n;
    if (m->p_stReflex || c[0].ucNbRules!=1 || !c[0].p_stRules ||
        !(n=c[0].p_stRules[0].p_stNodeInterpret) || n[0].eType!=4 || n[0].uParam.lValue!=69 ||
        n[1].eType!=28 || n[1].uParam.pComport!=c+1 || n[2].ucDepth ||
        c[1].ucNbRules!=5 || !c[1].p_stRules || c[2].ucNbRules!=4 || c[3].ucNbRules!=2 ||
        !oso_ly_panels(c+1,retired) || !(n=c[1].p_stRules[3].p_stNodeInterpret) ||
        n[0].eType!=0 || n[0].uParam.lValue || n[1].eType!=1 || n[1].uParam.lValue!=4 ||
        n[2].eType!=11 || n[2].uParam.lValue || n[3].eType!=12 || n[3].uParam.lValue!=3 ||
        n[31].eType!=4 || n[31].uId.eProcedureId!=eProc_ChangeOneCustomBit ||
        n[32].eType!=12 || n[32].uParam.lValue!=28 || n[33].eType!=12 || n[33].uParam.lValue!=1 ||
        n[34].eType!=4 || n[34].uParam.lValue!=69 || n[35].eType!=28 ||
        n[35].uParam.pComport!=c+2 || n[36].ucDepth) return NULL;
    return n;
}

/* Called inside the existing online, free-play, live-roster, visible-root
 * and unblocked unseen-frozen gate. Receipt can precede application, so
 * decode the CURRENT full pair and require exact local agreement now. */
static int oso_ly_guest_due(HIE_tdstSuperObject *so)
{
    static OsoEntity entries[OSO_ENTITY_CAP];
    MS_tdxHandleToStandardGame st=oso_std(so);
    unsigned long tick,stamp;
    long hp[2],count,partial,i;
    int seat=oso_seat();
    unsigned seen=0,retired=0;
    AI_tdstMind *m;
    char record[256];
    if (!st || st->otObjectPersonalType!=47 || seat<1 || seat>4 || seat!=oso_view_slot ||
        !oso_view_actors[seat-1] || oso_view_actors[seat-1]!=oso_player_actor(seat) ||
        strcmp(g_stEngineStructure.szLevelName,"Bast_22") || !oso_level() ||
        strcmp(oso_level(),"Bast_22") || !(tick=oso_snapshot_tick()) ||
        !oso_ly_applied.tick || oso_ly_applied.tick>tick || oso_ly_applied.seat!=seat ||
        !oso_ly_applied.epoch || oso_ly_applied.epoch!=oso_snapshot_epoch() ||
        (st->ucMiscFlags&(7u|GAM_C_AlwaysActive|GAM_C_TooFar))!=(6u|GAM_C_AlwaysActive) ||
        (st->ulCustomBits&(GAM_C_CustBitAIUser1|GAM_C_CustBitUsesTransparencyZone|
         GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility))!=
        (GAM_C_CustBitUsesTransparencyZone|GAM_C_CustBitUnseenFrozen|GAM_C_CustBitOutOfVisibility) ||
        st->eInitFlagWhenOutOfZone!=OI_WhenPlayerGoOutOfActionZone ||
        st->eInitFlagWhenDeadOrTaken!=OI_WhenPlayerGoOutOfActionZone ||
        st->ucTransparencyZoneMin!=20 || st->ucTransparencyZoneMax!=30 ||
        st->ucHitPoints || st->ucHitPointsMax || st->ucHitPointsMaxMax ||
        !oso_interaction_record(so,record) ||
        strcmp(record,"Bast_22:48:Gen_SDZ:SDZ_FX_Bast20") ||
        so!=oso_ly_find(48,32,38,"SDZ_FX_Bast20") ||
        (!(m=oso_ly_mind(so,4,19,64,1,1)) && !(m=oso_ly_mind(so,4,19,64,1,2))) ||
        !oso_decode_world(oso_world_line(),entries,hp,&stamp,&count,&partial) ||
        partial || stamp!=tick) return 0;
    for (i=0;i<count;++i) {
        const OsoEntity *e=entries+i;
        unsigned bit=oso_machine_panel(e->id);
        if (e->id==48) {
            if (strcmp(e->family,"Gen_SDZ") || strcmp(e->model,"SDZ_FX_Bast20") ||
                (e->flags&(7u|GAM_C_AlwaysActive))!=(6u|GAM_C_AlwaysActive)) return 0;
            bit=8;
        } else if (bit) {
            if (oso_puzzle_kind("Bast_22",e->id,e->family,e->model)!=OSO_PUZZLE_PANEL) return 0;
            if (oso_panel_retired(e->id,e->flags)) retired|=bit;
            else if ((e->flags&7)!=6) return 0;
        } else continue;
        if ((seen&bit) || (e->flags&GAM_C_Always) || e->interaction || e->hp || e->maximum)
            return 0;
        seen|=bit;
    }
    return seen==15 && oso_ly_machine(m,retired)!=NULL;
}

static int oso_ly_visit(void)
{
    return oso_visit_started && oso_director_host() &&
           !strcmp(g_stEngineStructure.szLevelName,"Bast_22") &&
           oso_ly.world && oso_ly.world==gp_stDynamicWorld &&
           oso_ly.inactive==gp_stInactiveDynamicWorld;
}

/* Only the native r4 rising assignment immediately preceding I2 -> I3.
 * r5's two-panel/hero shortcut leads to I4 and has no such receipt. */
void oso_ly_bit(void *actor,void *target,void *next,unsigned long before,unsigned long after)
{
    HIE_tdstSuperObject *machine=actor,*thx;
    AI_tdstMind *m,*movie;
    AI_tdstNodeInterpret *n;
    if (!actor || actor!=target || (before&GAM_C_CustBitAIUser1) ||
        (before^after)!=GAM_C_CustBitAIUser1 || oso_ly.machine || oso_cut ||
        strcmp(g_stEngineStructure.szLevelName,"Bast_22") || !oso_director_host() ||
        !oso_visit_started || !oso_grapple_progress.machine || oso_grapple_progress.invalid ||
        oso_grapple_progress.panels!=7 || oso_grapple_progress.ly!=6 || oso_grapple_world()!=0 ||
        actor!=oso_ly_find(48,32,38,"SDZ_FX_Bast20") || oso_std(machine)->ulCustomBits!=after ||
        !(m=oso_ly_mind(machine,4,19,64,1,2)) || !oso_ly_rule(m,4) ||
        !oso_ly_value(m,0,0,eDsgVarType_Integer,3) ||
        !(n=oso_ly_machine(m,7)) || next!=n+34 ||
        !(thx=oso_ly_find(45,29,35,"SDZ_OLD_THX_Ly2")) ||
        !(movie=oso_ly_mind(thx,9,120,4147,1,6)) ||
        !oso_ly_link(m,12,32,thx) || !oso_ly_cast_link(movie,2,machine)) return;
    oso_ly.world=gp_stDynamicWorld;
    oso_ly.inactive=gp_stInactiveDynamicWorld;
    oso_ly.machine=machine;
    oso_ly.controller=m;
    oso_ly.thx=thx;
    oso_ly.movie=movie;
    oso_ly.frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
}

/* Reserve the whole accepted movie, including timed text and pauses.
 * The keyboard path must never turn this decision into an Enter burst. */
static unsigned long oso_ly_prompt(void)
{
    return oso_ly.token && oso_cut==oso_ly.token && oso_scene_id()==oso_cut &&
           oso_movie_actor==45 && !oso_cut_group && !oso_scene_destination &&
           oso_ly_visit() ? oso_cut : 0;
}

static int oso_ly_playing(void)
{
    return !oso_outer && !oso_entry_actor && !oso_final_group && oso_stage==OSO_ENCOUNTER_IDLE &&
           !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
           !oso_reconnecting() && !oso_life_wiped() && !g_stEngineStructure.g_hNextMainActor &&
           oso_campaign_survivors() && oso_grapple_world()==0;
}

static int oso_ly_text(AI_tdstMind *m,unsigned index,unsigned offset,unsigned page,int value)
{
    const char *field=oso_poloc_field(m,index,eDsgVarType_TextArray,
        offsetof(tdstArray,d_ArrayElement)+40*sizeof(C_TypeOfArrayElement));
    const tdstArray *text=(const tdstArray *)field;
    return field && field==m->p_stDsgMem->p_cDsgMemBuffer+offset &&
           text->eType==eDsgVarType_Text && text->ucMaxSize==40 && page<40 &&
           text->d_ArrayElement[page].lValue==value;
}

static int oso_ly_cast(void)
{
    AI_tdstMind *m=oso_ly.movie;
    MS_tdxHandleToStandardGame ray=oso_std(g_stEngineStructure.g_hMainActor);
    unsigned i;
    if (!ray || !oso_ly.ray || ray->h_SuperObject!=oso_ly.ray ||
        g_stEngineStructure.g_hMainActor!=oso_ly.ray ||
        ray->otObjectPersonalType || ray->otObjectFamilyType || ray->otObjectModelType ||
        (ray->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        (ray->ulCustomBits&0x12000ul)!=0x12000ul ||
        oso_ly.thx!=oso_ly_find(45,29,35,"SDZ_OLD_THX_Ly2") ||
        m!=oso_ly_mind(oso_ly.thx,9,120,4147,6,4) ||
        oso_ly.machine!=oso_ly_find(48,32,38,"SDZ_FX_Bast20") ||
        oso_ly.controller!=oso_ly_mind(oso_ly.machine,4,19,64,2,3) ||
        !(oso_std(oso_ly.machine)->ulCustomBits&GAM_C_CustBitAIUser1) ||
        !oso_ly.proxy || oso_ly.proxy!=oso_ly_find(46,30,36,"SDZ_SUN_RayDum_Ly2") ||
        !oso_ly.speaker || oso_ly.speaker!=oso_ly_find(49,29,39,"SDZ_Ly2_BlaBla") ||
        !oso_ly_cast_link(m,2,oso_ly.machine) || !oso_ly_cast_link(m,3,oso_ly.ray) ||
        !oso_ly_cast_link(m,4,oso_ly.proxy) || !oso_ly_cast_link(m,5,oso_ly.speaker) ||
        !oso_ly_value(m,14,4141,eDsgVarType_0To255,12) ||
        !oso_ly_value(m,49,2384,eDsgVarType_Integer,1095)) return 0;
    for (i=0;i<12;++i) if (!oso_ly_text(m,15,104+4*sizeof(void *),i,20268+(int)i)) return 0;
    return 1;
}

static int oso_ly_blocking(unsigned page)
{
    return page<10 || (page>=11 && page<=20) || page==23;
}

static void oso_ly_caption(void *actor,const OsoRule *r,unsigned long count)
{
    AI_tdstMind *m;
    if (!actor || actor!=oso_ly.speaker || r->family!=29 || r->model!=39 || count!=3 ||
        actor!=oso_ly_find(49,29,39,"SDZ_Ly2_BlaBla") ||
        !(m=oso_ly_mind(actor,3,15,1026,r->from,r->to)) ||
        (oso_ly.reader && m!=oso_ly.reader)) goto invalid;
    /* I1 -> I2 may already have run before the machine was hit. */
    if (r->from==1 && r->to==2 && !oso_ly.reader && !oso_ly.page) return;
    if (r->from==2 && r->to==3 && !oso_ly.showing && oso_ly.page<24 && oso_ly_rule(m,1) &&
        oso_ly_value(m,8,1025,eDsgVarType_0To255,oso_ly.page)) {
        oso_ly.reader=m;
        oso_ly.showing=1;
        oso_ly.answered=0;
        return;
    }
    if (r->from==3 && r->to==2 && oso_ly.showing && oso_ly_rule(m,2) &&
        oso_ly.answered==oso_ly_blocking(oso_ly.page) &&
        oso_ly_value(m,8,1025,eDsgVarType_0To255,oso_ly.page+1)) {
        ++oso_ly.page;
        oso_ly.showing=0;
        return;
    }
invalid:
    oso_ly.invalid=1;
}

/* After progress/EDGE, before the general OLD_THX fallback. A hero reflex
 * may run later or return before I4r3 finishes; it owns neither boundary. */
static int oso_ly_edge(void *actor,OsoRule *r,unsigned long count)
{
    if (strcmp(r->level,"Bast_22")) return 0;
    if (r->reflex) return !!oso_ly.token;
    if (r->actor==48 && oso_ly.machine && !oso_ly.complete) {
        if (actor==oso_ly.machine && r->family==32 && r->model==38 && count==4 &&
            r->from==2 && r->to==3 && oso_ly_visit() && oso_grapple_progress.complete &&
            oso_ly.frame==g_stEngineStructure.stEngineTimer.ulTrameNumber &&
            actor==oso_ly_find(48,32,38,"SDZ_FX_Bast20") &&
            oso_ly.controller==oso_ly_mind(actor,4,19,64,2,3) && oso_ly_rule(oso_ly.controller,4))
            oso_ly.complete=1;
        else oso_ly.invalid=1;
    }
    if (r->actor==49 && oso_ly_prompt()) oso_ly_caption(actor,r,count);
    if (r->actor!=45) return !!oso_ly.token;
    if (!oso_ly_visit() || actor!=oso_ly.thx || r->family!=29 || r->model!=35 || count!=9 ||
        r->group || r->event[0] || r->destination[0]) return 1;
    if (oso_ly.token) {
        if (oso_ly_prompt() && r->from==4 && r->to==2 &&
            actor==oso_ly_find(45,29,35,"SDZ_OLD_THX_Ly2") &&
            oso_ly.movie==oso_ly_mind(actor,9,120,4147,4,2) && oso_ly_rule(oso_ly.movie,3)) {
            strcpy(r->event,"END_SCENE");
            oso_dispatch(r);
            if (!oso_cut) {
                oso_movie_actor=0;
                oso_ly_reset();
            }
        }
        return 1;
    }
    if (!oso_ly.complete || oso_ly.invalid || oso_grapple_progress.invalid || oso_cut ||
        oso_scene_id() || oso_movie_actor || oso_scene_destination || r->from!=6 || r->to!=4 ||
        !oso_ly_playing()) return 1;
    oso_ly.ray=g_stEngineStructure.g_hMainActor;
    oso_ly.proxy=oso_ly_find(46,30,36,"SDZ_SUN_RayDum_Ly2");
    oso_ly.speaker=oso_ly_find(49,29,39,"SDZ_Ly2_BlaBla");
    /* I6 activates both fixed actors before selecting I4. #46 can later
     * kill itself on message 99; do not make that a scene-end condition. */
    if (!oso_ly_cast() || !oso_ly_rule(oso_ly.movie,1) ||
        (oso_std(oso_ly.proxy)->ucMiscFlags&7u)!=6u ||
        (oso_std(oso_ly.speaker)->ucMiscFlags&7u)!=6u) return 1;
    oso_movie_actor=45;
    strcpy(r->event,"SCENE");
    oso_dispatch(r);
    if (oso_cut && oso_cut==oso_scene_id()) oso_ly.token=oso_cut;
    else oso_movie_actor=0;
    return 1;
}

/* Only the I3r1 /E5: poll. DSG8 skips text ID 201; pages 10,21,22 are
 * timed. The interpreter clears DSG9 and emits /E4: itself. */
long oso_ly_button(void *actor,void *entry,void *next,int just,long native)
{
    unsigned long token;
    unsigned page=oso_ly.page;
    AI_tdstMind *m=oso_ly.reader;
    AI_tdstComport *c;
    AI_tdstNodeInterpret *n;
#ifdef OSO_LESSON_HOST
    oso_lesson_poll(actor,entry,next,just,native);
#endif
    if (!actor || !oso_ly.token || !entry || !IPT_g_hInputStructure.d_stEntryElementArray ||
        IPT_g_hInputStructure.ulNumberOfEntryElement<=(just ? 20u : 21u) ||
        entry!=IPT_g_hInputStructure.d_stEntryElementArray+(just ? 20 : 21) ||
        !oso_ly_visit()) return native;
    if (just) return actor==oso_ly.thx ? 0 : native;
    if (actor!=oso_ly.speaker) return native;
    if (!(token=oso_ly_prompt()) || !oso_ly_playing() || oso_ly.invalid ||
        !oso_ly.showing || oso_ly.answered || !oso_ly_blocking(page) ||
        !oso_ly_cast() || !m || m!=oso_ly_mind(actor,3,15,1026,2,3) || !oso_ly_rule(m,1) ||
        !oso_ly_value(m,8,1025,eDsgVarType_0To255,page) ||
        !oso_ly_value(m,9,1024,eDsgVarType_Boolean,1) ||
        !oso_ly_text(m,0,0,page,180+(int)page+(page>=21))) return 0;
    c=g_p_stIntelligence->p_stCurrentComport;
    if (c->ucNbRules!=2 || !c->p_stRules || !(n=c->p_stRules[0].p_stNodeInterpret) ||
        next!=n+39 || n[37].eType!=E_ti_Condition || n[37].uId.eCondId!=eCond_PressedBut ||
        n[38].eType!=E_ti_Button || n[38].uId.hInputAction!=entry ||
        !oso_campaign_page_vote(token)) return 0;
    oso_ly.answered=1;
    return 1;
}
#endif

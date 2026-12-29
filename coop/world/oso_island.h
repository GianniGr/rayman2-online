#ifndef OSO_ISLAND_H
#define OSO_ISLAND_H
#ifdef RAYMAN2_REGRESS
/* PC Ile_10. The two graphs are independent, including across sector
 * changes. Never infer a switch from a door or replay a count on join. */
static const struct {
    int id,family,model,channels;
    const char *group,*name;
} oso_island_sites[]={
    {31,18,23,10,"interrupteur","OLD_interrupteu"},
    {32,18,23,10,"interrupteur","OLD_interrupteu"},
    {33,16,24,0,"Gen_MIC","MIC_GenNInterru"},
    {30,17,22,3,"porte","OLD_porte"},
    {38,22,28,1,"sparadrap","MIC_sparadrap"},
    {37,21,27,3,"porte_bois","CEB_porte_bois"}
};

static int oso_island_id(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st;
    char name[16];
    if (_stricmp(g_stEngineStructure.szLevelName,"Ile_10") || !(st=oso_std(so)) ||
        st->otObjectPersonalType<29 || st->otObjectPersonalType>37 ||
        st->eInitFlagWhenDeadOrTaken!=OI_WhenMapJustLoaded ||
        st->eInitFlagWhenOutOfZone!=OI_NeverBackWhenTaken ||
        (st->ucMiscFlags&GAM_C_Always) || fn_h_StandardGameGetSuperObject(st)!=so) return 0;
    for (int i=0;i<6;i++) {
        if (st->otObjectPersonalType!=oso_island_sites[i].id-1 ||
            st->otObjectFamilyType!=oso_island_sites[i].family ||
            st->otObjectModelType!=oso_island_sites[i].model) continue;
        oso_type_label(name,st->otObjectFamilyType,0);
        if (strcmp(name,oso_island_sites[i].group)) return 0;
        oso_type_label(name,st->otObjectModelType,1);
        return strcmp(name,oso_island_sites[i].name) ? 0 : oso_island_sites[i].id;
    }
    return 0;
}

static int oso_island_host(void)
{
    const char *n;
    return !oso_seat() && gp_stDynamicWorld && oso_impact_online() &&
        (n=getenv("OSO_PLAYERS")) && *n>='2' && *n<='4' && !n[1];
}

static int oso_island_play(void)
{
    return !GAM_g_bEngineFrozen && !GAM_g_bInGameMenu && !oso_party_paused() &&
        !oso_scene_active() && !oso_team_wipe() && !oso_reconnecting() &&
        !g_stEngineStructure.xDemoMode && !g_stEngineStructure.g_hNextMainActor;
}

static HIE_tdstSuperObject *oso_island_hero(unsigned seat)
{
    HIE_tdstSuperObject *s=oso_player_actor(seat);
    unsigned bit=1u<<(seat-1);
    return (oso_combat_roster()&bit) && oso_key_player(seat,s) && oso_living_hero(s,bit) &&
        !oso_std(s)->otObjectFamilyType && !oso_std(s)->otObjectModelType &&
        !HIE_fn_SO_bIsSuperimposed(s) && !oso_shell_staged(s) && !oso_ski_staged(s) &&
        !oso_mine_staged(s) && !oso_razor_recovery_staged(s) ? s : NULL;
}

static int oso_island_word(AI_tdstMind *m,int field,int type,uint32_t expected)
{
    uint32_t v;
    const unsigned char *p=oso_key_field(m,7,field,type,sizeof v);
    if (!p) return 0;
    memcpy(&v,p,sizeof v);
    return v==expected;
}

static int oso_island_button(HIE_tdstSuperObject *so)
{
    AI_tdstMind *m=oso_key_mind(so);
    return oso_island_word(m,0,eDsgVarType_Integer,1) &&
        oso_island_word(m,1,eDsgVarType_Integer,0) && oso_key_bool(m,7,2)==1 &&
        oso_island_word(m,3,eDsgVarType_Float,0x40400000u) &&
        oso_bast10_link(m,7,4,NULL)==1 && oso_bast10_link(m,7,5,so)==1 &&
        oso_bast10_bool(m,7,6)>=0;
}

/* The left switch can start UnseenFrozen. I1r3 sets NoAIWhenTooFar
 * on BOTH plates. Admit only the AI pass; ia_dnm still checks NoAI,
 * the ordinary brain frequency, visibility for mechanics, etc. */
int oso_island_due(void *actor)
{
    HIE_tdstSuperObject *s=actor;
    int id=oso_island_id(s),phase;
    if ((id!=31 && id!=32) || !oso_island_host() || !oso_island_play() ||
        s->hFatherDyn!=gp_stDynamicWorld || !s->hGlobalMatrix ||
        (oso_std(s)->ucMiscFlags&7)!=6 || (oso_std(s)->ulCustomBits&GAM_C_CustBitNoAI) ||
        !oso_island_button(s)) return 0;
    phase=oso_barrel_rule(oso_key_mind(s)->p_stIntelligence);
    if (phase!=1 && phase!=3) return 0;
    for (unsigned seat=2;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_island_hero(seat);
        MTH3D_tdstVector delta;
        if (!hero) continue;
        MTH3D_M_vSubVector(&delta,POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix),
            POS_fn_vGetTranslationVectorReadOnly(s->hGlobalMatrix));
        if (MTH_M_bLess(MTH3D_M_xNorm1Vector(&delta),
                MTH_M_xLongToReal(fn_ucStandardGameGetTooFarLimit(oso_std(s))))) return 1;
    }
    return 0;
}

/* I1 sets UnseenFrozenAnimPlayer on #37. Its 1000 ms script wait is
 * independent of the clip. Keep the actual opening visible to remote views. */
static int oso_island_motion(HIE_tdstSuperObject *s)
{
    return oso_island_id(s)==37 && oso_island_host() && oso_island_play() &&
        s->hFatherDyn==gp_stDynamicWorld && (oso_std(s)->ucMiscFlags&7)==6 &&
        oso_key_mind(s) && oso_barrel_rule(oso_key_mind(s)->p_stIntelligence)==3;
}

typedef struct { HIE_tdstSuperObject *so[6]; } OsoIslandGraph;

/* Compare loaded Perso slots with enumerated fixed children, including
 * dormant actors. Never dereference a script-supplied link. */
static int oso_island_graph(OsoIslandGraph *g,int inner)
{
    HIE_tdstSuperObject *roots[]={gp_stDynamicWorld,gp_stInactiveDynamicWorld};
    int first=inner ? 4 : 0,last=inner ? 6 : 4;
    AI_tdstMind *m;
    *g=(OsoIslandGraph){0};
    for (int r=0;r<2;r++) if (roots[r])
        for (HIE_tdstSuperObject *s=roots[r]->hFirstElementDyn;s;s=s->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(s);
            if (!st) continue;
            for (int i=first;i<last;i++) if (st->otObjectPersonalType==oso_island_sites[i].id-1) {
                int flags=st->ucMiscFlags&7;
                if (g->so[i] || s->hFatherDyn!=roots[r] || !oso_island_id(s) ||
                    !oso_key_mind(s) || HIE_fn_SO_bIsSuperimposed(s) ||
                    (flags!=(r ? 2 : 6) && !(inner && flags==3))) return 0;
                g->so[i]=s;
            }
        }
    for (int i=first;i<last;i++) if (!g->so[i]) return 0;
    if (inner) return oso_bast10_link(oso_key_mind(g->so[5]),1,0,g->so[4])==1;
    m=oso_key_mind(g->so[2]);
    for (int i=0;i<=6;i++)
        if (oso_bast10_link(m,13,i,i==1 || i==2 ? g->so[i-1] : NULL)!=1) return 0;
    if (oso_key_bool(m,13,7)!=0 || oso_key_bool(m,13,8)!=1 || oso_key_byte(m,13,9)!=2 ||
        !oso_island_button(g->so[0]) || !oso_island_button(g->so[1])) return 0;
    for (int i=0;i<2;i++)
        if (oso_key_bool(oso_key_mind(g->so[i]),7,6)!=oso_bast10_bit(g->so[i])) return 0;
    m=oso_key_mind(g->so[3]);
    return oso_bast10_link(m,7,2,g->so[2])==1 && oso_key_bool(m,7,3)==1 &&
        oso_island_word(m,0,eDsgVarType_Integer,300) && oso_island_word(m,6,eDsgVarType_Integer,1);
}

void *oso_island_running;
static AI_tdstNodeInterpret *oso_island_root;
static tdstEngineObject *oso_island_target;

void *oso_island_main(void *actor,void *node)
{
    return actor && actor==oso_island_running && oso_island_root &&
        (node==oso_island_root+8 || node==oso_island_root+12 || node==oso_island_root+51)
        ? oso_island_target : NULL;
}

/* I3 has no waits, macros or writes on a miss. Let the interpreter
 * test each eligible hero, stopping on the first successful native edge.
 * The center and optional signed Ultra distance share ONE recipient. */
int oso_island_rule(HIE_tdstSuperObject *s,AI_tdstIntelligence *ai,
                    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int start)
{
    int id=oso_island_id(s),ran=0;
    OsoIslandGraph g;
    AI_tdstComport *a;
    if ((id!=31 && id!=32) || !oso_island_host() || !oso_key_mind(s) ||
        ai!=oso_key_mind(s)->p_stIntelligence || oso_barrel_rule(ai)!=3) return 0;
    if (!start || oso_island_running || !oso_island_play() || !s->hGlobalMatrix ||
        (oso_std(s)->ucMiscFlags&7)!=6 || oso_bast10_bit(s) ||
        (oso_std(s)->ulCustomBits&GAM_C_CustBitNoAI) ||
        !(a=oso_mushroom_table(ai,6)) || !tree || tree!=oso_whale_root(a+2,1,0) ||
        !oso_whale_tree(tree,85,0x39558501u) || !oso_island_graph(&g,0) ||
        g.so[id-31]!=s) return -1;
    for (unsigned seat=1;seat<=4;seat++) {
        HIE_tdstSuperObject *hero=oso_island_hero(seat);
        if (!hero) continue;
        oso_island_root=tree;
        oso_island_target=HIE_fn_hGetSuperObjectObject(hero);
        oso_island_running=s;
        fn_p_stIntelligenceEvalTreeEngine(s,tree,value);
        oso_island_running=NULL;
        oso_island_target=NULL;
        oso_island_root=NULL;
        ran=1;
        if (oso_bast10_bit(s) || oso_key_bool(oso_key_mind(s),7,6) ||
            (oso_std(s)->ulCustomBits&GAM_C_CustBitNoAI) ||
            M_GetSetParam_ActionReturnValue(value)!=C_TREE_FINISHED) break;
    }
    return ran ? 1 : -1;
}

/* Low-nibble DETAILS only. The controller's tag is its own bit 28,
 * not a prediction from the two switches. The inner door and strip
 * can retire separately; an inactive but activable row is not a kill. */
enum { IS_CLOSED=5, IS_EARLY=7, IS_LATE=13, IS_OPEN=15 };
typedef struct {
    OsoGuestSwitch stamp;
    int tags[6];
    HIE_tdstSuperObject *inner_actor[2];
} OsoIslandDisplay;
static OsoIslandDisplay oso_island_display[2];

static void oso_island_reset(void)
{
    memset(oso_island_display,0,sizeof oso_island_display);
}

static int oso_island_owns(HIE_tdstSuperObject *s)
{
    int id;
    OsoGuestSwitch *stamp;
    if (!oso_seat() || !(id=oso_island_id(s)) || id==33) return 0;
    stamp=&oso_island_display[id>=37].stamp;
    return stamp->tick && stamp->seat==oso_seat() && stamp->epoch==oso_snapshot_epoch() &&
        oso_level() && !_stricmp(oso_level(),"Ile_10");
}

int oso_island_hide(void *actor)
{
    int id;
    if (!oso_island_display[1].stamp.tick || !oso_island_owns(actor)) return 0;
    id=oso_island_id(actor);
    return (id==37 || id==38) && oso_island_display[1].tags[id==37 ? 5 : 4]==IS_OPEN;
}

/* A late guest may still have the closed physical modules. The host
 * retires the strip and the wooden door independently. Use the same
 * accepted graph as drawing, without modifying the saved module flags. */
int oso_island_passage(void *actor)
{
    OsoIslandDisplay *v=&oso_island_display[1];
    HIE_tdstSuperObject *s=actor;
    int slot;
    if (!s || (s!=v->inner_actor[0] && s!=v->inner_actor[1])) return 0;
    slot=s==v->inner_actor[0] ? 0 : 1;
    return v->tags[4+slot]==IS_OPEN && v->stamp.tick<=oso_snapshot_tick() &&
        !oso_reconnecting() && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        s->hFatherDyn==gp_stDynamicWorld && !HIE_fn_SO_bIsSuperimposed(s) &&
        oso_island_owns(s) && oso_island_id(s)==oso_island_sites[4+slot].id;
}

/* I3r2 ZoomPerso: sample the first and third powers of .6. Only the
 * render stack, never the character's local/global matrix, is scaled. */
float oso_island_zoom(void *actor)
{
    int tag=oso_island_display[1].tags[4];
    if ((tag!=IS_EARLY && tag!=IS_LATE) || oso_island_id(actor)!=38 ||
        !oso_island_owns(actor)) return 0;
    return tag==IS_EARLY ? 0.6f : 0.216f;
}

static int oso_island_door(HIE_tdstSuperObject *s,int inner)
{
    MS_tdxHandleTo3dData d=M_GetMSHandle(s,3dData);
    tdstAnim3d *clip;
    int phase=oso_barrel_rule(oso_key_mind(s)->p_stIntelligence),num;
    if (inner && (oso_std(s)->ucMiscFlags&7)==3) return IS_OPEN;
    if (!d || !d->h_CurrentState || !(clip=d->h_CurrentState->p_stAnim)) return 0;
    num=clip->uwNumOfA3dGENERAL;
    if (num==(inner ? 361 : 346)) return IS_CLOSED;
    if (phase!=(inner ? 3 : 4)) return 0;
    if (!inner && num==348) return IS_OPEN;
    if (num!=(inner ? 362 : 349) || clip->uwNumberOfFrames!=(inner ? 23 : 20) ||
        d->uwCurrentFrame>=clip->uwNumberOfFrames) return 0;
    return d->uwCurrentFrame<clip->uwNumberOfFrames/2 ? IS_EARLY : IS_LATE;
}

static int oso_island_tags(OsoIslandGraph *g,int inner,int t[6])
{
    if (inner) {
        int gone=(oso_std(g->so[4])->ucMiscFlags&7)==3;
        t[4]=gone ? IS_OPEN : IS_CLOSED;
        if (!gone && oso_bast10_bit(g->so[4])) {
            float scale;
            const unsigned char *p=oso_key_field(oso_key_mind(g->so[4]),2,1,eDsgVarType_Float,sizeof scale);
            if (!p) return 0;
            memcpy(&scale,p,sizeof scale);
            if (!(scale>0 && scale<=1)) return 0;
            t[4]=scale>0.3f ? IS_EARLY : IS_LATE;
        }
        t[5]=oso_island_door(g->so[5],1);
        return t[5] && (t[5]==IS_CLOSED || t[4]!=IS_CLOSED);
    }
    for (int i=0;i<3;i++) t[i]=oso_bast10_bit(g->so[i]) ? IS_OPEN : IS_CLOSED;
    if (t[2]==IS_OPEN)
        for (int i=10;i<=12;i++) if (oso_key_byte(oso_key_mind(g->so[2]),13,i)!=2) return 0;
    t[3]=oso_island_door(g->so[3],0);
    return t[3] && (t[3]==IS_CLOSED || t[2]==IS_OPEN) &&
        (t[2]==IS_CLOSED || (t[0]==IS_OPEN && t[1]==IS_OPEN));
}

/* Resolve local assets without executing actions or changing DSG, host
 * links, collisions, support, or sector lifetimes. Reapply on snapshots
 * so a guest entering a culled sector also gets the current pose. */
static int oso_island_pose(OsoIslandGraph *g,int inner,const int t[6])
{
    tdstAnim3d *clip[6]={0};
    unsigned short frame[6]={0};
    int first=inner ? 4 : 0,last=inner ? 6 : 4;
    if (inner) {
        if ((t[4]!=IS_OPEN && t[4]!=IS_CLOSED && t[4]!=IS_EARLY && t[4]!=IS_LATE) ||
            (t[5]!=IS_CLOSED && t[4]==IS_CLOSED)) return 0;
    } else {
        for (int i=0;i<3;i++) if (t[i]!=IS_CLOSED && t[i]!=IS_OPEN) return 0;
        if ((t[2]==IS_OPEN && (t[0]!=IS_OPEN || t[1]!=IS_OPEN)) ||
            (t[3]!=IS_CLOSED && t[2]!=IS_OPEN)) return 0;
    }
    for (int i=first;i<last;i++) {
        HIE_tdstSuperObject *s=g->so[i];
        MS_tdxHandleTo3dData d=M_GetMSHandle(s,3dData);
        tdxHandleToState state;
        int steps=0,num,length=1;
        if (i==2 || (inner && t[i]==IS_OPEN)) continue;
        if (i<2) {
            steps=t[i]==IS_OPEN ? 6 : 5;
            num=t[i]==IS_OPEN ? 354 : 355;
            length=t[i]==IS_OPEN ? 3 : 1;
        } else if (i==4) num=363;
        else if (t[i]==IS_CLOSED) num=inner ? 361 : 346;
        else if (t[i]==IS_OPEN) { steps=3; num=348; }
        else if (t[i]==IS_EARLY || t[i]==IS_LATE) {
            steps=inner ? 1 : 5;
            num=inner ? 362 : 349;
            length=inner ? 23 : 20;
            frame[i]=(unsigned short)(t[i]==IS_EARLY ? length/4 : length*3/4);
        } else return 0;
        if (!d || !(state=d->h_InitialState) ||
            d->ulNumberOfChannels!=oso_island_sites[i].channels) return 0;
        while (steps--) if (!(state=LST2_M_StaticGetNextElement(state))) return 0;
        if (!state->p_stAnim || state->p_stAnim->uwNumOfA3dGENERAL!=num ||
            state->p_stAnim->uwNumberOfFrames!=length || state->p_stAnim->d_stMorphDataArray)
            return 0;
        if (!(oso_std(s)->ucMiscFlags&GAM_C_Active)) continue;
        if (!s->hGlobalMatrix || !d->stFrame3d.p_stArrayOfElts3d || !d->h_CurrentObjectsTable ||
            d->h_CurrentObjectsTable!=d->h_InitialObjectsTable ||
            state->p_stAnim->ucMaxNumberOfElements>d->wSizeOfArrayOfElts3d) return 0;
        clip[i]=state->p_stAnim;
    }
    for (int i=first;i<last;i++) if (clip[i]) {
        PLA_fn_vInitAllChildInHeapNewAnim(g->so[i],clip[i],frame[i]);
        PLA_fn_vDoFrame(clip[i],frame[i],g->so[i]);
    }
    return 1;
}

static void oso_island_group(OsoEntity *rows,long count,unsigned long tick,int seat,int inner)
{
    int first=inner ? 4 : 0,last=inner ? 6 : 4,t[6]={0};
    OsoIslandDisplay *view=oso_island_display+inner;
    unsigned long epoch=oso_snapshot_epoch();
    OsoEntity *row[6]={0};
    OsoIslandGraph g;
    int same=seat && view->stamp.epoch==epoch && view->stamp.seat==seat;
    if (same && tick<view->stamp.tick) return;
    for (int i=first;i<last;i++) {
        for (long j=0;j<count;j++) if (rows[j].id==oso_island_sites[i].id) {
            int flags=rows[j].flags&(7|GAM_C_Always);
            if (row[i] || (flags!=6 && flags!=2 && !(inner && flags==3)) ||
                strcmp(rows[j].family,oso_island_sites[i].group) ||
                strcmp(rows[j].model,oso_island_sites[i].name)) return;
            row[i]=rows+j;
            t[i]=row[i]->interaction;
            if (seat && inner && ((flags==3)!=(t[i]==IS_OPEN))) return;
        }
        if (!row[i] || (!seat && t[i])) return;
        if (same && tick==view->stamp.tick && t[i]!=view->tags[i]) return;
    }
    if (!oso_island_graph(&g,inner)) return;
    if (!seat) {
        if (!oso_island_tags(&g,inner,t)) return;
        for (int i=first;i<last;i++) {
            row[i]->interaction=t[i];
            if (!row[i]->priority) row[i]->priority=1;
        }
    } else if (oso_island_pose(&g,inner,t)) {
        view->stamp=(OsoGuestSwitch){tick,epoch,seat};
        memcpy(view->tags,t,sizeof t);
        if (inner) {
            view->inner_actor[0]=g.so[4];
            view->inner_actor[1]=g.so[5];
        }
    }
}

static void oso_island_world(OsoEntity *rows,long count,unsigned long tick,const char *line)
{
    int seat;
    if (_stricmp(g_stEngineStructure.szLevelName,"Ile_10") || !gp_stDynamicWorld || !tick ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying) return;
    seat=oso_seat();
    if (line) {
        if (seat<1 || seat>4 || !oso_snapshot_epoch() || line!=oso_world_line() ||
            tick!=oso_snapshot_tick() || oso_reconnecting() || oso_scene_active() ||
            !oso_level() || _stricmp(oso_level(),"Ile_10")) return;
    } else if (!oso_island_host()) return;
    for (int i=0;i<2;i++) oso_island_group(rows,count,tick,seat,i);
}
#endif
#endif

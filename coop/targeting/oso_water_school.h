#ifndef OSO_WATER_SCHOOL_H
#define OSO_WATER_SCHOOL_H
/* Water_10 actor 41 only, after life and combat in GameEng.c.
 * The native school has one mutable timer and no transition back to
 * waiting. Keep its threshold test and run the effect per eligible hero. */
#ifdef RAYMAN2_REGRESS
typedef struct {
    HIE_tdstSuperObject *hero, *world;
    uint64_t lease;
    unsigned long started;
    unsigned camera, initial_hp, lethal;
} OsoWaterFall;
static OsoWaterFall oso_water_falls[4];
/* The native main actor remains the allocation template while spectating.
 * Remember its precise reaction past CLEAR, until it returns to play. */
static OsoWaterFall oso_water_template;
typedef struct {
    HIE_tdstSuperObject *hero, *world;
    uint64_t lease;
    unsigned long owner;
    unsigned hp;
} OsoWaterJoin;
static OsoWaterJoin oso_water_joins[4];

static void oso_water_event(unsigned i, const char *event)
{
    HIE_tdstSuperObject *hero=oso_player_actor(i+1);
    if (oso_life_log) {
        unsigned clip=hero ? oso_death_clip(hero) : 0;
        fprintf(oso_life_log,"SCHOOL %lu %u %s %u\n",(unsigned long)GAM_g_ulEngineTrameNumber,
                i+1,event,clip ? clip-1 : 0);
        fflush(oso_life_log);
    }
}

static int oso_water_behavior(HIE_tdstSuperObject *actor,void *expected,unsigned ordinal)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(actor);
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *actions;
    if (!obj || !obj->h_Brain || !obj->h_Brain->p_stMind ||
        !(ai=obj->h_Brain->p_stMind->p_stIntelligence) || (expected && expected!=ai) ||
        !ai->p_p_stScriptAI || !(table=*ai->p_p_stScriptAI) ||
        table->ulNbComport<ordinal || !(actions=(AI_tdstComport *)table->p_stComport)) return 0;
    return ai->p_stCurrentComport==actions+ordinal-1;
}

static int oso_water_current(unsigned i)
{
    OsoWaterFall *f=&oso_water_falls[i];
    return f->hero && f->world==gp_stDynamicWorld && f->hero==oso_player_actor(i+1) &&
           f->lease==oso_actor_generation(i+1) && !strcmp(g_stEngineStructure.szLevelName,"Water_10");
}

static void oso_water_arrivals(void)
{
    unsigned fresh=oso_fresh_clones() & 14u, i;
    HIE_tdstSuperObject *source=oso_water_template.hero;
    if (!fresh || !source || oso_seat() || oso_water_template.world!=gp_stDynamicWorld ||
        strcmp(g_stEngineStructure.szLevelName,"Water_10") ||
        source!=g_stEngineStructure.g_hMainActor || !oso_life_enabled() ||
        oso_encounter_kind()!=OSO_FREE_PLAY || !oso_water_behavior(source,NULL,22) ||
        !oso_reflex(source,1)) return;
    for (i=1;i<4;i++) {
        unsigned bit=1u<<i;
        HIE_tdstSuperObject *hero;
        MS_tdxHandleToStandardGame st;
        tdstEngineObject *obj;
        unsigned hp;
        uint64_t lease;
        if (!(fresh&bit) || !(hero=oso_player_actor(i+1)) || hero==source ||
            !(lease=oso_actor_generation(i+1)) || !oso_water_behavior(hero,NULL,22) ||
            !oso_reflex(hero,1) || !(st=oso_std(hero)) ||
            st->otObjectFamilyType || st->otObjectModelType || !(st->ucMiscFlags&GAM_C_Always))
            continue;
        /* A fresh clone copied P1's behavior, health and designer variables.
         * Never run its inherited death script. The normal respawn transaction
         * checks a living teammate's floor and sector, resets AI22/R1 and
         * clears old contacts. Only positions come from the survivor. */
        obj=HIE_fn_hGetSuperObjectObject(hero);
        hp=oso_returns[i].hp;
        if (!hp || hp>st->ucHitPointsMax || (oso_life.dead&bit)) hp=st->ucHitPointsMax;
        oso_water_joins[i]=(OsoWaterJoin){hero,gp_stDynamicWorld,lease,oso_owner_id(i),hp};
        if (!(oso_life.dead&bit)) oso_life.ticks[i]=0;
        oso_life.dead |= bit;
        oso_death_pose[i]=oso_death_clip(hero);
        fn_vStandardGameSetHitPoints(st,0);
        /* The clone owns a private variable buffer and initial values. */
        fn_vReinitDesignerVariablesWithFlags(obj->h_Brain->p_stMind,OTI_WhenGameStart);
        if (oso_life_log)
            fprintf(oso_life_log,"WATER_JOIN %lu %u WAIT %u\n",
                    (unsigned long)GAM_g_ulEngineTrameNumber,i+1,hp);
    }
}

static void oso_water_finish_join(unsigned i)
{
    OsoWaterJoin *join=&oso_water_joins[i];
    MS_tdxHandleToStandardGame st;
    if (!join->hero) return;
    if (join->world==gp_stDynamicWorld && join->hero==oso_player_actor(i+1) &&
        join->lease==oso_actor_generation(i+1) && join->owner==oso_owner_id(i) &&
        !strcmp(g_stEngineStructure.szLevelName,"Water_10")) {
        if ((oso_life.dead|oso_new_deaths)&(1u<<i)) return;
        st=oso_std(join->hero);
        if (st && st->ucHitPoints && oso_water_behavior(join->hero,NULL,2) && oso_reflex(join->hero,4)) {
            if (join->hp && join->hp<st->ucHitPoints) {
                fn_vStandardGameSetHitPoints(st,join->hp);
                oso_returns[i].hp=join->hp;
            }
            if (oso_life_log)
                fprintf(oso_life_log,"WATER_JOIN %lu %u READY %u\n",
                        (unsigned long)GAM_g_ulEngineTrameNumber,i+1,(unsigned)st->ucHitPoints);
        }
    }
    *join=(OsoWaterJoin){0};
}

static void oso_water_update(void)
{
    unsigned i;
    if (oso_water_template.hero && (oso_water_template.world!=gp_stDynamicWorld ||
        oso_water_template.hero!=g_stEngineStructure.g_hMainActor ||
        !oso_water_behavior(oso_water_template.hero,NULL,22)))
        oso_water_template=(OsoWaterFall){0};
    for (i=0;i<4;i++) {
        OsoWaterFall *f=&oso_water_falls[i];
        unsigned long age=(unsigned long)GAM_g_ulEngineTrameNumber-f->started;
        oso_water_finish_join(i);
        if (!f->hero) continue;
        if (!oso_water_current(i)) *f=(OsoWaterFall){0};
        else if ((oso_life.dead|oso_new_deaths)&(1u<<i)) {
            oso_water_event(i,"CLEAR");
            *f=(OsoWaterFall){0};
        } else if (age>(f->lethal ? 360u : 240u) ||
                   (age>12 && !oso_water_behavior(f->hero,NULL,22))) {
            /* The lethal sequence runs 140, 142, 141 and 143 for roughly
             * 260 ticks. The ordinary hit uses only clip 143. */
            /* A missed collider can be retried on a later native poll.
             * Never fabricate a death when the hero did not react. */
            oso_water_event(i,"TIMEOUT");
            *f=(OsoWaterFall){0};
        }
    }
}
#else
static void oso_water_arrivals(void) {}
static void oso_water_update(void) {}
#endif

/* A null intelligence asks about mechanics only. With a non-null
 * intelligence this is a camera operation in the verified hero AI22. */
int oso_water_pending(void *actor,void *intelligence)
{
#ifdef RAYMAN2_REGRESS
    unsigned i;
    if (!actor || (!oso_water_falls[0].hero && !oso_water_falls[1].hero &&
                   !oso_water_falls[2].hero && !oso_water_falls[3].hero) || oso_seat()) return 0;
    for (i=0;i<4;i++) {
        OsoWaterFall *f=&oso_water_falls[i];
        if (actor!=f->hero || !oso_water_current(i)) continue;
        if (!intelligence) return 1;
        if (!oso_water_behavior(f->hero,intelligence,22)) return 0;
        if (!f->camera) oso_water_event(i,"CAMERA");
        f->camera=1;
        if (!i) oso_water_template=*f;
        return 1;
    }
#else
    (void)actor; (void)intelligence;
#endif
    return 0;
}

#ifdef RAYMAN2_REGRESS
/* The PC loader can add the Dreamcast vibration request to the hero's
 * behavior 22 and again to its death macro. Check each insertion separately. */
static int oso_water_rumble(AI_tdstNodeInterpret *node,int frequency,int power)
{
#ifdef GAM_C_uwProcedureRumble
    return node[0].eType==E_ti_Procedure &&
           node[0].uId.eProcedureId==GAM_C_uwProcedureRumble &&
           node[1].eType==E_ti_Constant && node[1].uParam.lValue==frequency &&
           node[2].eType==E_ti_Constant && node[2].uParam.lValue==power &&
           node[3].eType==E_ti_Constant && node[3].uParam.lValue==1;
#else
    (void)node; (void)frequency; (void)power;
    return 0;
#endif
}
#endif

/* Only called for first-entry, non-nested macro references in rule one.
 * Return the original command for normal execution, NULL for an empty
 * macro, or the native PlayerIsDead command in the terminal macro. */
void *oso_water_macro(void *actor,void *intelligence,void *site,void *start)
{
#ifdef RAYMAN2_REGRESS
    AI_tdstIntelligence *ai=intelligence;
    AI_tdstNodeInterpret *node=site,*macro=start,*root;
    MS_tdxHandleToStandardGame st;
    unsigned i;
    if (!actor || !ai || !node || !macro || !oso_water_pending(actor,NULL) ||
        !oso_life_enabled() || !(st=oso_std((HIE_tdstSuperObject *)actor))) return start;
    for (i=0;i<4;i++) {
        OsoWaterFall *f=&oso_water_falls[i];
        if (actor!=f->hero || !oso_water_current(i)) continue;
        if ((oso_life.dead|oso_new_deaths)&(1u<<i)) return start;
        if (!oso_water_behavior(f->hero,ai,node->ucDepth==2 ? 15 : 22) ||
            AI_M_GetNbRules(ai)!=1 || !AI_M_GetRules(ai) ||
            !(root=AI_M_GetNodeInterpret(AI_M_GetRuleN(ai,0)))) return start;
        if (node->ucDepth==2) {
            /* AI15 already subtracted real[0] from this hero. The two
             * following power macros would modify shared World[42]. */
            tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(f->hero);
            MS_tdxHandleToCollSet c=obj->h_CollSet;
            if (!c || fn_ucCollSetGetColliderType(c)!=50 ||
                fn_xCollSetGetColliderReal(c,0)!=MTH_M_xLongToReal(2)) return start;
            if (node==root+126 && st->ucHitPoints && macro[0].eType==E_ti_Operator &&
                macro[0].uId.eOperatorId==eOperator_Affect && macro[2].eType==E_ti_Function &&
                macro[2].uId.eFuncId==eFunc_GetNumberOfBooleanInArray) return NULL;
            if (node==root+146 && !st->ucHitPoints && f->initial_hp<=2 &&
                macro[0].eType==E_ti_Procedure && macro[0].uId.eProcedureId==eProc_SetBooleanInArray) {
                f->lethal=1;
                return NULL;
            }
        } else if (node->ucDepth==3 && f->lethal && f->camera && !st->ucHitPoints &&
                   node==root+(oso_water_rumble(root+30,45,2) ? 36 : 32)) {
            if (oso_water_rumble(macro,30,0)) macro+=4;
            if (macro[0].eType!=E_ti_KeyWord || macro[0].uId.eKeyWordId!=eKeyWord_If ||
                macro[1].eType!=E_ti_Function || macro[1].uId.eFuncId!=eFunc_GetHitPoints ||
                macro[16].eType!=E_ti_Procedure || macro[16].uId.eProcedureId!=eProc_PlayerIsDead ||
                macro[17].eType!=E_ti_KeyWord || macro[17].uId.eKeyWordId!=eKeyWord_Else) return start;
            /* The native actions have ended. Reuse the non-placement
             * death command and its Else/BreakAI tail. The zero-HP branch
             * would clear World[29] and enter camera behaviors 44/45. */
            if (oso_life_log)
                fprintf(oso_life_log,"LOW_HP %lu %u %u\n",(unsigned long)GAM_g_ulEngineTrameNumber,
                        i+1,f->initial_hp);
            return macro+16;
        }
        return start;
    }
#else
    (void)actor; (void)intelligence; (void)site;
#endif
    return start;
}

long oso_water_school(void *caller,float surface,long native)
{
#ifdef RAYMAN2_REGRESS
    HIE_tdstSuperObject *school=caller, *sector;
    MS_tdxHandleToStandardGame st;
    const MTH3D_tdstVector *origin;
    unsigned live,i;
    if (!school || strcmp(g_stEngineStructure.szLevelName,"Water_10") ||
        !(st=oso_std(school)) || st->otObjectPersonalType!=40 ||
        st->otObjectFamilyType!=25 || st->otObjectModelType!=34 ||
        !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&(GAM_C_Always|GAM_C_DesactivateAtAll)) ||
        !school->hGlobalMatrix || !oso_water_behavior(school,NULL,2)) return native;
    origin=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(school));
    if (!origin || !(origin->xX>-136.915f && origin->xX<-136.911f &&
        origin->xY>-240.894f && origin->xY<-240.890f &&
        surface>-78.310f && surface<-78.307f && surface==origin->xZ-0.5f)) return native;
    /* A guest displays authoritative life and pose updates. Do not start
     * the single-player AI3 or its camera freeze on any presentation peer. */
    if (oso_seat()) return 0;
    if (!oso_impact_online()) return native;
    if (!oso_life_enabled()) return oso_active_roster() ? native : 0;
    /* Only the campaign host may replace the single-player transition.
     * The school never writes hero references, camera flags or its timer. */
    if (oso_party_paused() || oso_scene_active() || oso_scripted_entry() ||
        oso_encounter_kind()!=OSO_FREE_PLAY || !gp_stDynamicWorld ||
        !(sector=GAM_fn_hGetCurrentSector(school))) return 0;
    live=oso_combat_roster() & oso_active_roster() & ~(oso_life.dead|oso_new_deaths);
    for (i=0;i<4;i++) {
        HIE_tdstSuperObject *hero;
        tdstEngineObject *obj;
        MS_tdxHandleToCollSet collider;
        const MTH3D_tdstVector *pos;
        uint64_t lease;
        unsigned previous;
        if (!(live&(1u<<i)) || oso_water_current(i) ||
            !(hero=oso_player_actor(i+1)) || !(lease=oso_actor_generation(i+1)) ||
            !hero->hGlobalMatrix || GAM_fn_hGetCurrentSector(hero)!=sector ||
            !(st=oso_std(hero)) || st->otObjectFamilyType || st->otObjectModelType ||
            !(st->ucMiscFlags&GAM_C_Active) || (st->ucMiscFlags&GAM_C_DesactivateAtAll) ||
            !st->ucHitPoints || (st->ulCustomBits&GAM_C_CustBitNoAI) ||
            !(obj=HIE_fn_hGetSuperObjectObject(hero)) || !(collider=obj->h_CollSet)) continue;
        pos=POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hero));
        if (!oso_stand_valid(pos) || !MTH_M_bLess(pos->xZ,surface)) continue;
        previous=fn_ucCollSetGetColliderPriority(collider);
        if (previous>10 || !oso_impact_write(school,hero,collider,previous,10)) continue;
        /* AI3's two native writes, without entering its repeating timer. */
        fn_vCollSetSetColliderPriority(collider,10);
        fn_vCollSetSetColliderType(collider,50);
        fn_vCollSetSetColliderReal(collider,0,MTH_M_xLongToReal(2));
        oso_water_falls[i]=(OsoWaterFall){hero,gp_stDynamicWorld,lease,
            (unsigned long)GAM_g_ulEngineTrameNumber,0,st->ucHitPoints,0};
        oso_water_event(i,"HIT");
    }
    return 0;
#else
    (void)caller; (void)surface;
    return native;
#endif
}

void oso_water_reset(void)
{
#ifdef RAYMAN2_REGRESS
    memset(oso_water_falls,0,sizeof oso_water_falls);
    memset(oso_water_joins,0,sizeof oso_water_joins);
    oso_water_template=(OsoWaterFall){0};
#endif
}
#endif

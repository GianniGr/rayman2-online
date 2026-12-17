#ifndef OSO_SPECIAL_LUM_H
#define OSO_SPECIAL_LUM_H
/* Include from oso_pickups.h after the native cage helpers and Lum recipient.
 * Morb_00 I2 uses two literal Rayman operands, not two MainActor queries.
 * Only the native interpreter may set either World ownership or health. */
#define OSO_SPECIAL_LEVEL "Morb_00"
enum { OSO_SPECIAL_ID=106, OSO_SPECIAL_KEY=1014, OSO_SPECIAL_WORD=(OSO_SPECIAL_KEY-1)/32 };

static int oso_special_site(MS_tdxHandleToStandardGame s)
{
    return s && s->otObjectPersonalType==OSO_SPECIAL_ID-1 &&
           s->otObjectFamilyType==9 && s->otObjectModelType==34 && !(s->ucMiscFlags&GAM_C_Always) &&
           oso_basic_level(OSO_SPECIAL_LEVEL,g_stEngineStructure.szLevelName);
}

/* Same fixed identity before contact, after retirement and on either guest
 * root. Never follow d2 (a Perso); d6 is the running idle timer. */
static int oso_special_actor(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame s=oso_std(so);
    AI_tdstDsgMem *m;
    AI_tdstDsgVar *model;
    tdstEngineObject *obj;
    char family[16],label[16];
    if (!oso_special_site(s) || s->eInitFlagWhenOutOfZone!=5 || s->eInitFlagWhenDeadOrTaken!=3 ||
        !oso_world_actor(so,(HIE_tdstSuperObject *)oso_actor2()) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || obj->h_StandardGame!=s ||
        !obj->h_3dData || !(m=oso_cage_lum_mem(so))) return 0;
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(label,s->otObjectModelType,1);
    if (strcmp(family,"Lums") || strcmp(label,"CHR_lums_basic")) return 0;
    model=*m->p_p_stDsgVar;
    if (!oso_basic_shape(model->ulSize,model->ucNbDsgVar)) return 0;
    for (unsigned i=0;i<7;i++) {
        AI_tdstDsgVarInfo *v=model->p_stDsgVarInfo+i;
        if (!oso_basic_field(i,v->ulOffsetInDsgMem,v->eDsgVarTypeId,v->eSaveType,v->eInitType))
            return 0;
    }
    return oso_cage_lum_integer(m,0)==1 && oso_cage_lum_integer(m,4)==0x40a00000u &&
           oso_cage_lum_integer(m,12)==OSO_SPECIAL_KEY &&
           !m->p_cDsgMemBuffer[20] && !m->p_cDsgMemBuffer[21];
}

/* Only from the accepted CELLS loop, after its level/tick/epoch/root checks.
 * One bit of evidence; zero yellow weight. The caller owns retirement. */
static int oso_special_display(HIE_tdstSuperObject *so,const uint32_t *cells)
{
    return oso_seat() && oso_owned_key(cells,OSO_SPECIAL_KEY,1) && oso_special_actor(so);
}

enum { OSO_SPECIAL_START, OSO_SPECIAL_READ, OSO_SPECIAL_PENDING, OSO_SPECIAL_SET, OSO_SPECIAL_INVALID };
typedef struct {
    HIE_tdstSuperObject *lum,*owner,*world;
    unsigned long tick;
    uint64_t lease;
    unsigned seat,hp,maximum,phase;
    OsoCageLumWorld before;
} OsoSpecialLum;

/* Stack lifetime: valid only during the one synchronous native reaction. */
static OsoSpecialLum *oso_special_watch;

static int oso_special_scope(const OsoSpecialLum *c)
{
    MS_tdxHandleToStandardGame h;
    if (oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !c->tick || c->tick!=(unsigned long)GAM_g_ulEngineTrameNumber ||
        oso_running_pickup!=c->lum || oso_reaction_kind!=1 ||
        c->seat<1 || c->seat>4 || !c->lease || c->lease!=oso_actor_generation(c->seat) ||
        !c->owner || c->owner!=oso_pickup_owner || c->owner!=oso_player_actor(c->seat) ||
        !(oso_active_roster() & ~(unsigned)oso_dead_mask() & (1u<<(c->seat-1))) ||
        !(h=oso_std(c->owner)) || !h->ucHitPoints || h->ucHitPoints>h->ucHitPointsMax ||
        (h->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        oso_shell_staged(c->owner) || oso_ski_staged(c->owner) || oso_mine_staged(c->owner) ||
        oso_razor_recovery_staged(c->owner))
        return 0;
    for (unsigned i=1;i<=4;i++)
        if (i!=c->seat && oso_player_actor(i)==c->owner) return 0;
    return oso_special_actor(c->lum);
}

/* I2 node 76. Redirect the object read by the existing GetHitPointsMax;
 * the interpreter still evaluates both arguments and computes the amount. */
void *oso_special_lum_max(void *source,void *target)
{
    OsoSpecialLum *c=oso_special_watch;
    HIE_tdstSuperObject *main=g_stEngineStructure.g_hMainActor;
    if (!c || source!=c->lum) return target;
    if (c->phase==OSO_SPECIAL_START && oso_pickup_reads &&
        oso_special_scope(c) && oso_learn_rule(c->lum)==2 &&
        main && target && target==HIE_fn_hGetSuperObjectObject(main) &&
        oso_std(c->owner)->ucHitPointsMax==c->maximum) {
        c->phase=OSO_SPECIAL_READ;
        return HIE_fn_hGetSuperObjectObject(c->owner);
    }
    c->phase=OSO_SPECIAL_INVALID;
    return target;
}

/* After oso_lum_recipient, before combat_begin. Never substitute an amount
 * or accept a stale owner, an unrelated setter, or a duplicate fill. */
int oso_special_lum_allow(void *source,void *target,unsigned amount)
{
    OsoSpecialLum *c=oso_special_watch;
    unsigned word;
    if (!c || source!=c->lum) return 1;
    if (c->phase==OSO_SPECIAL_READ && oso_special_scope(c) &&
        target==HIE_fn_hGetSuperObjectObject(c->owner) &&
        amount==c->maximum && oso_std(c->owner)->ucHitPointsMax==amount &&
        oso_std(c->owner)->ucHitPoints==c->hp &&
        oso_world_cell_value(OSO_SPECIAL_WORD,&word) &&
        word==(c->before.cells[OSO_SPECIAL_WORD]|oso_lum_mask(OSO_SPECIAL_KEY,1))) {
        c->phase=OSO_SPECIAL_PENDING;
        return 1;
    }
    c->phase=OSO_SPECIAL_INVALID;
    return 0;
}

/* Inside the accepted combat branch, immediately AFTER fn_vSetHitPoints.
 * HP equality alone is insufficient: the collector can already be full. */
void oso_special_lum_set(void *source,void *actor,unsigned amount)
{
    OsoSpecialLum *c=oso_special_watch;
    if (c && source==c->lum)
        c->phase=c->phase==OSO_SPECIAL_PENDING && actor==c->owner && amount==c->maximum &&
                 oso_special_scope(c) && oso_std(c->owner)->ucHitPoints==amount
                 ? OSO_SPECIAL_SET : OSO_SPECIAL_INVALID;
}

static int oso_special_delta(const OsoCageLumWorld *before,const OsoCageLumWorld *after)
{
    if (before->remaining!=after->remaining || before->ordinal!=after->ordinal ||
        oso_owned_key(before->cells,OSO_SPECIAL_KEY,1)) return 0;
    for (unsigned i=0;i<45;i++) {
        unsigned mask=i==OSO_SPECIAL_WORD ? oso_lum_mask(OSO_SPECIAL_KEY,1) : 0;
        if ((before->cells[i]^after->cells[i])!=mask) return 0;
    }
    return 1;
}

/* True admits only the existing unweighted fixed contact. Keep #106 out of
 * the basic and generated grant tables, even when W43 is already zero. */
static int oso_special_react(HIE_tdstSuperObject *so,unsigned seat)
{
    OsoSpecialLum c={0};
    OsoCageLumWorld after;
    MS_tdxHandleToStandardGame s=oso_std(so),h;
    const char *path;
    FILE *log;
    if (!s || oso_special_watch || oso_pickup_reads || !gp_stDynamicWorld ||
        so->hFatherDyn!=gp_stDynamicWorld || so->hFirstElementDyn ||
        (s->ucMiscFlags&7u)!=6u || seat<1 || seat>4 ||
        GAM_g_bEngineFrozen || GAM_g_bInGameMenu || oso_party_paused() || oso_scene_active())
        return 0;
    c.lum=so;
    c.owner=oso_pickup_owner;
    c.seat=seat;
    c.lease=oso_actor_generation(seat);
    c.tick=(unsigned long)GAM_g_ulEngineTrameNumber;
    if (!oso_special_scope(&c) || !(c.world=oso_credit_world()) ||
        !oso_cage_lum_snapshot(c.world,&c.before)) return 0;
    if (oso_owned_key(c.before.cells,OSO_SPECIAL_KEY,1)) {
        fn_vKillEngineObjectNotAlways(HIE_fn_hGetSuperObjectObject(so));
        return 0;
    }
    h=oso_std(c.owner);
    c.hp=h->ucHitPoints;
    c.maximum=h->ucHitPointsMax;
    /* Permit the host's normal off-camera AI poll only within native d1.
     * The script still decides whether the strict distance test passes. */
    if (seat>1 && so->hGlobalMatrix && c.owner->hGlobalMatrix) {
        MTH3D_tdstVector delta;
        MTH3D_M_vSubVector(&delta,
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(so)),
            POS_fn_p_stGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(c.owner)));
        if (MTH3D_M_xSqrVector(&delta)<=25.) oso_gate_candidate=so;
    }
    oso_special_watch=&c;
    oso_cage_lum_react(so,seat);
    oso_special_watch=NULL;
    oso_gate_candidate=NULL;
    if (c.phase!=OSO_SPECIAL_SET || !oso_pickup_reads || !oso_special_scope(&c) ||
        oso_std(so)!=s || oso_std(c.owner)!=h || h->ucHitPoints!=c.maximum ||
        h->ucHitPointsMax!=c.maximum ||
        (s->ucMiscFlags&7u)!=3u ||
        !oso_cage_lum_snapshot(c.world,&after) || !oso_special_delta(&c.before,&after)) return 0;
    path=getenv("OSO_CREDIT_LOG");
    if (path && *path && (log=fopen(path,"ab"))) {
        fprintf(log,"SPECIAL %s %lu %u %u %llu %u %u %u %u %u %u %u %u\n",
                OSO_SPECIAL_LEVEL,c.tick,(unsigned)OSO_SPECIAL_ID,seat,(unsigned long long)c.lease,
                (unsigned)OSO_SPECIAL_KEY,(unsigned)c.before.cells[OSO_SPECIAL_WORD],
                (unsigned)after.cells[OSO_SPECIAL_WORD],c.hp,(unsigned)h->ucHitPoints,c.maximum,
                (unsigned)after.remaining,(unsigned)after.ordinal);
        fclose(log);
    }
    return 1;
}
#endif

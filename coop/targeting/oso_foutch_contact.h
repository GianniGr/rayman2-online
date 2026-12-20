/* Helic_30 PC: only the two immediate Alw_Feu hit rules, not a generic
 * projectile family. Included after the director and oso_jano_contact.h. */
#ifndef OSO_FOUTCH_CONTACT_H
#define OSO_FOUTCH_CONTACT_H

/* A landed variant 6 generates four variant 7s then kills itself. Keep
 * the CHILD allocation serial, not a dereferenceable parent or victim.
 * The native pool clears serials on release and never reuses a serial. */
typedef struct {
    uint64_t serial;
    void *generator;
    unsigned long fight;
} OsoFireChild;
static OsoFireChild oso_fire_children[1024];

static int oso_fire_index(HIE_tdstSuperObject *so)
{
    MS_tdxHandleToStandardGame st=so ? oso_std(so) : NULL;
    unsigned long i;
    if (!st || st->otObjectFamilyType!=10 || st->otObjectModelType!=10 ||
        st->otObjectPersonalType<C_AlwaysObjectType || !(st->ucMiscFlags&GAM_C_Always) ||
        st->h_SuperObject!=so) return -1;
    i=st->otObjectPersonalType-C_AlwaysObjectType;
    return i<sizeof oso_fire_children/sizeof *oso_fire_children ? (int)i : -1;
}

void oso_foutch_child(void *parent,void *child,void *next)
{
    int i,j;
    AI_tdstMind *m;
    AI_tdstNodeInterpret *n;
    uint64_t serial;
    if (!oso_guardian_fight.token || !child || !parent || !next || oso_seat() ||
        (i=oso_fire_index(child))<0 || (j=oso_fire_index(parent))<0 || i==j ||
        !oso_guardian_fight_bound() || !oso_guardian_playing() ||
        !oso_jano_contact_serial(j,parent,oso_guardian_fight.body) ||
        !(serial=oso_jano_contact_serial(i,child,parent)) ||
        !(m=oso_mine_movie_mind(parent,9,0,5,12,66)) ||
        !oso_ly_value(m,5,64,eDsgVarType_0To255,6) ||
        !(n=oso_clark_nodes(m,1,1)) ||
        (next!=n+21 && next!=n+54 && next!=n+89 && next!=n+123)) return;
    n=next;
    if (oso_tm_arg(n-3,3,66) && n[-2].eType==E_ti_PersoRef && oso_tm_arg(n-1,11,8) &&
        oso_tm_arg(n+1,1,57) && oso_tm_arg(n+2,11,10) &&
        oso_tm_arg(n+8,11,10) && oso_tm_arg(n+9,11,5) && oso_tm_arg(n+10,12,7))
        oso_fire_children[i]=(OsoFireChild){serial,parent,oso_guardian_fight.token};
}

typedef struct {
    HIE_tdstSuperObject *shot,*hero,*root;
    AI_tdstIntelligence *ai;
    AI_tdstNodeInterpret *copy;
    tdstEngineObject *recipient;
    void *collider,*generator;
    uint64_t serial,lease;
    unsigned long owner,frame,token;
    unsigned index,seat,first;
    int hit,invalid;
} OsoFireTurn;
static OsoFireTurn *oso_fire_turn;
void *oso_foutch_running;

/* Reject aliased mailboxes even if only one of the seats is still alive. */
static HIE_tdstSuperObject *oso_fire_hero(unsigned seat)
{
    unsigned live=oso_campaign_live(1)&~oso_fresh_clones();
    HIE_tdstSuperObject *so=oso_morb_hero(seat,live);
    tdstEngineObject *obj,*other;
    if (!so || so->hFatherDyn!=gp_stDynamicWorld || HIE_fn_SO_bIsSuperimposed(so) ||
        oso_skip_character_collision(oso_foutch_running,so) ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_CollSet) return NULL;
    for (unsigned i=1;i<=4;i++) if (i!=seat) {
        HIE_tdstSuperObject *peer=i==1 ? g_stEngineStructure.g_hMainActor : oso_player_actor(i);
        if (peer && (other=HIE_fn_hGetSuperObjectObject(peer)) &&
            other->h_CollSet==obj->h_CollSet) return NULL;
    }
    return so;
}

/* C24 and the inner timer/distance condition run in the interpreter.
 * Revalidate at command boundaries, including before the first Ultra.
 * The original priority test may still reject any of the three writes. */
int oso_foutch_step(AI_tdstNodeInterpret *node)
{
    OsoFireTurn *r=oso_fire_turn;
    if (!r || r->invalid) return 0;
    if (r->root!=gp_stDynamicWorld || GAM_g_ulEngineTrameNumber!=r->frame ||
        !oso_guardian_fight_bound() || r->token!=oso_guardian_fight.token ||
        !oso_guardian_playing() || r->ai!=g_p_stIntelligence || g_ucNRule!=3 ||
        g_ucIsInMacro || ucIsInSchedule ||
        r->serial!=oso_jano_contact_serial(r->index,r->shot,r->generator) ||
        oso_fire_index(r->shot)!=(int)r->index ||
        oso_fire_hero(r->seat)!=r->hero || oso_actor_generation(r->seat)!=r->lease ||
        oso_owner_id(r->seat-1)!=r->owner || HIE_fn_hGetSuperObjectObject(r->hero)!=r->recipient ||
        r->recipient->h_CollSet!=r->collider) {
        r->invalid=1;
        return 0;
    }
    if (node==r->copy+r->first) r->hit=1;
    return 1;
}

/* Both r3s contain only scalars (no relocated addresses). Match the
 * complete depth/type/operand stream, ignoring the mutable skip cache.
 * Neither has actions, continuations or macros. */
static int oso_fire_shape(AI_tdstNodeInterpret *tree,int child)
{
    uint32_t hash=2166136261u;
    unsigned end=child ? 52 : 43;
    for (unsigned i=0;i<=end;i++) {
        if (!!tree[i].ucDepth!=(i<end)) return 0;
        hash=(hash^tree[i].ucDepth)*16777619u;
        hash=(hash^tree[i].eType)*16777619u;
        hash=(hash^(uint32_t)tree[i].uParam.lValue)*16777619u;
    }
    return hash==(child ? 0x42b5708cu : 0x8fc46970u);
}

/* One native hit at most per effect turn. Probe in seat order, including
 * the ordinary main actor first. A closer miss must not shield a survivor.
 * I3 uses d3 throughout; I9 uses MainActor throughout. Bind the collision,
 * distance, vector source and all recipients together on a private tree. */
int oso_foutch_rule(HIE_tdstSuperObject *shot,AI_tdstIntelligence *ai,
                    AI_tdstNodeInterpret *tree,AI_tdstGetSetParam *value,int fresh)
{
    AI_tdstNodeInterpret copy[53];
    AI_tdstMind *m;
    OsoFireTurn r={0};
    int index,child,ran=0;
    if (!oso_guardian_fight_bound() || g_ucNRule!=3 || (index=oso_fire_index(shot))<0 ||
        oso_seat() || !oso_director_map_equal(g_stEngineStructure.szLevelName,"Helic_30")) return 0;
    m=oso_mine_movie_mind(shot,9,0,3,12,66);
    child=!m;
    if (child) m=oso_mine_movie_mind(shot,9,0,9,12,66);
    if (!m || !oso_ly_value(m,5,64,eDsgVarType_0To255,child ? 7 : 1)) return 0;
    if (!fresh || !tree || oso_foutch_running ||
        !oso_guardian_playing() || !shot->hGlobalMatrix ||
        (oso_std(shot)->ucMiscFlags&(GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active ||
        m->p_stIntelligence!=ai || oso_clark_nodes(m,3,3)!=tree ||
        !oso_fire_shape(tree,child)) return -1;
    r.index=index;
    r.shot=shot;
    r.ai=ai;
    r.root=gp_stDynamicWorld;
    r.token=oso_guardian_fight.token;
    r.frame=GAM_g_ulEngineTrameNumber;
    r.copy=copy;
    r.first=child ? 34 : 19;
    if (child) {
        OsoFireChild proof=oso_fire_children[index];
        if (proof.fight!=r.token || !proof.serial) return -1;
        r.generator=proof.generator;
        r.serial=proof.serial;
    } else {
        if (!oso_ly_link(m,3,20,g_stEngineStructure.g_hMainActor)) return -1;
        r.generator=oso_guardian_fight.body;
        r.serial=oso_jano_contact_serial(index,shot,r.generator);
    }
    if (!r.serial || r.serial!=oso_jano_contact_serial(index,shot,r.generator)) return -1;
    oso_foutch_running=shot;
    oso_fire_turn=&r;
    for (r.seat=1;r.seat<=4 && !r.hit && !r.invalid;r.seat++) {
        if (!(r.hero=oso_fire_hero(r.seat))) continue;
        r.recipient=HIE_fn_hGetSuperObjectObject(r.hero);
        r.collider=r.recipient->h_CollSet;
        r.owner=oso_owner_id(r.seat-1);
        r.lease=oso_actor_generation(r.seat);
        for (unsigned i=0;i<(child ? 53u : 44u);i++) {
            copy[i]=tree[i];
            copy[i].uwNodeToSkip=0;
            if (oso_tm_arg(tree+i,child ? 0 : 11,child ? 12 : 3)) {
                copy[i].eType=E_ti_PersoRef;
                copy[i].uParam.p_stEngObjValue=r.recipient;
            }
        }
        fn_p_stIntelligenceEvalTreeEngine(shot,copy,value);
        ran=1;
    }
    oso_fire_turn=NULL;
    oso_foutch_running=NULL;
    return ran && !r.invalid ? 1 : -1;
}
#endif

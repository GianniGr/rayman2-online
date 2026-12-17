/* Extension of oso_direct_teleport.h, included immediately after OsoDirectPin.
 * campaign.forest_direct_profiles verifies the installed PC script nodes.
 * The native interpreter still runs both Ifs, assignments, bit operations,
 * ChangeMap and the destination World I1. Never synthesize an arrival. */
#ifndef OSO_FOREST_DIRECT_H
#define OSO_FOREST_DIRECT_H

static const OsoDirectProfile oso_forest_profiles[]={
    {"Learn_31","JCP_STH_teleport_I1","cask_10",87,26,36,2,11,70,3},
    {"Cask_10","ZOR_Teleport_Learn30","learn_31",83,22,31,4,70,11,2}
};

/* R3 already matches oso_direct_bast, including the previous==11 block.
 * R2, unlike staged Learn_30 #73, takes the previous==70 block. */
static const OsoDirectNode oso_forest_return[]={
    {0,2,0},{1,3,4},{11,4,3},{12,4,70},{0,2,8},
    {2,3,11},{2,4,12},{23,5,-3},{11,5,4},{12,4,7},
    {2,3,11},{2,4,12},{23,5,-3},{11,5,5},{3,4,249},{2,5,12},
    {23,6,-3},{11,6,42},{12,5,842},{12,5,848},
    {4,3,351},{2,4,12},{23,5,-3},{11,5,42},{12,4,1023},{12,4,1}
};

static int oso_direct_dispatch(OsoDirectPin *s);

static int oso_forest_active(const OsoDirectPin *s)
{
    return s->profile==oso_forest_profiles || s->profile==oso_forest_profiles+1;
}

/* One snapshot per direct pin. Both inclusive cage intervals fit in one
 * registered cell. Track entire words, including neighbors of both keys. */
static struct {
    AI_tdstMind *mind;
    char *buffer;
    unsigned cages,key983,key1023,total,count,done;
} oso_forest;

static AI_tdstDsgMem *oso_forest_mem(OsoDirectPin *s)
{
    tdstEngineObject *world=s->fixed[2];
    AI_tdstMind *mind;
    AI_tdstDsgMem *mem;
    AI_tdstDsgVar *model;
    AI_tdstDsgVarInfo *v;
    if (!world || !world->h_Brain || !(mind=world->h_Brain->p_stMind) ||
        !(mem=mind->p_stDsgMem) || !mem->p_cDsgMemBuffer || !mem->p_p_stDsgVar ||
        !(model=*mem->p_p_stDsgVar) || model->ucNbDsgVar!=68 || model->ulSize!=770 ||
        !(v=model->p_stDsgVarInfo) ||
        v[4].ulOffsetInDsgMem!=24 || v[4].eDsgVarTypeId!=5 || v[4].eSaveType ||
        v[5].ulOffsetInDsgMem!=28 || v[5].eDsgVarTypeId!=5 || v[5].eSaveType ||
        v[42].ulOffsetInDsgMem!=144 || v[42].eDsgVarTypeId!=21 || v[42].eSaveType!=128)
        return NULL;
    return mem;
}

/* Called at the selected I2 rule before W4/W5. Do not resume in the middle
 * of the branch or grant it on a stale connection after the HP save. */
static int oso_forest_step(OsoDirectPin *s,void *node)
{
    int outbound=s->profile==oso_forest_profiles;
    unsigned first=outbound ? 887 : 842,i;
    AI_tdstDsgMem *mem;
    AI_tdstNodeInterpret *start=s->table[1].p_stRules[s->profile->rule-1].p_stNodeInterpret;
    if (oso_forest.mind) return node!=start;
    if (node!=start || !oso_direct_dispatch(s) || !(mem=oso_forest_mem(s)) ||
        !oso_world_cell_value((first-1)/32,&oso_forest.cages) ||
        !oso_world_cell_value(982/32,&oso_forest.key983) ||
        !oso_world_cell_value(1022/32,&oso_forest.key1023)) return 0;
    oso_forest.mind=s->fixed[2]->h_Brain->p_stMind;
    oso_forest.buffer=mem->p_cDsgMemBuffer;
    oso_forest.total=outbound ? 5 : 7;
    for (i=0;i<oso_forest.total;++i)
        oso_forest.count+=(oso_forest.cages>>((first-1+i)%32))&1u;
    return 1;
}

/* Check the interpreter's actual W4/W5 assignments, not just their nodes.
 * W4 and W5 are unsaved PC integers; W42 is the registered bit array. */
static int oso_forest_observed(OsoDirectPin *s)
{
    AI_tdstDsgMem *mem=oso_forest_mem(s);
    unsigned total,count,word;
    if (!mem || !oso_forest.mind || s->fixed[2]->h_Brain->p_stMind!=oso_forest.mind ||
        mem->p_cDsgMemBuffer!=oso_forest.buffer) return 0;
    memcpy(&total,oso_forest.buffer+24,4);
    memcpy(&count,oso_forest.buffer+28,4);
    return total==oso_forest.total && count==oso_forest.count &&
        oso_world_cell_value(s->profile==oso_forest_profiles ? 27 : 26,&word) &&
        word==oso_forest.cages &&
        oso_world_cell_value(982/32,&word) && word==oso_forest.key983 &&
        oso_world_cell_value(1022/32,&word) && word==oso_forest.key1023;
}

/* Procedur.c passes zero-based indices and the next node after evaluation.
 * Learn_31 clears 1023 then sets 983; Cask_10 sets only 1023. Require a
 * successful callback even for idempotent writes on repeat traversals. */
static int oso_forest_unlock(OsoDirectPin *s,void *next,void *target,
                            unsigned array,unsigned long index,int state)
{
    int outbound=s->profile==oso_forest_profiles;
    if (oso_direct_dispatch(s) && !s->writing && target==oso_forest.mind &&
        array==42 && oso_forest_observed(s)) {
        if (!oso_forest.done && index==1022 && state==!outbound &&
            next==(outbound ? s->request-6 : s->request)) {
            if (outbound) oso_forest.key1023&=~(1u<<(1022%32));
            else oso_forest.key1023|=1u<<(1022%32);
            s->writing=1;
            return 1;
        }
        if (outbound && oso_forest.done==1 && index==982 && state==1 && next==s->request) {
            oso_forest.key983|=1u<<(982%32);
            s->writing=1;
            return 1;
        }
    }
    s->stage=0;
    return -1;
}

static void oso_forest_written(OsoDirectPin *s,int success)
{
    if (s->writing && success && oso_direct_dispatch(s) && oso_forest_observed(s))
        ++oso_forest.done;
    else s->stage=0;
    s->writing=0;
}

static int oso_forest_complete(OsoDirectPin *s)
{
    return !s->writing && oso_forest.done==(s->profile==oso_forest_profiles ? 2u : 1u) &&
        oso_forest_observed(s);
}
#endif

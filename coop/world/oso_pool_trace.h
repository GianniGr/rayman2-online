/* QA only. One trace per native process. The host's identity is the
 * launch, visit and allocation serial together. A local slot is diagnostic
 * metadata, never a cross-machine object address. */
#ifndef OSO_POOL_TRACE_H
#define OSO_POOL_TRACE_H
#include <limits.h>
#define OSO_POOL_LIMIT 1024
typedef struct {
    unsigned long serial;
    unsigned carrier;
    MTH3D_tdstVector last;
    int sampled;
} OsoPoolRecord;
static OsoPoolRecord oso_pool[OSO_POOL_LIMIT];
static unsigned long oso_pool_serial, oso_pool_revision = 1, oso_pool_end;
static FILE *oso_pool_log;

/* Called inside the existing Always lifecycle, independently of QA tracing. */
#ifdef RAYMAN2_REGRESS
/* Only the fixed immutable profile can be cached. Recheck the engine map
 * even when a new engine reuses the same dynamic root address. */
static const P666Site *p666_map(void)
{
    static const P666Site *last;
    const char *name=g_stEngineStructure.szLevelName;
    if (!name || !*name) return NULL;
    if (last && !_stricmp(last->level,name)) return last;
    for (int i=0;i<P666_COUNT;i+=p666_sites[i].count)
        if (!_stricmp(p666_sites[i].level,name)) return last=p666_sites+i;
    return NULL;
}

static const P666Site *p666_get(int i)
{
    const P666Site *map=p666_map();
    return map && i>=0 && i<map->count ? map+i : NULL;
}

static int p666_index(long personal)
{
    const P666Site *map=p666_map();
    if (map) for (int i=0;i<map->count;i++)
        if (map[i].uid-1==personal) return i;
    return -1;
}

typedef struct {
    HIE_tdstSuperObject *root,*parent,*child;
    AI_tdstDsgMem *parent_mem,*child_mem;
    unsigned long rank,hidden;
    int restored,captured;
    const P666Site *site;
} P666Slot;
static P666Slot p666_slots[P666_CAP];
static const P666Site *p1102_map;
static unsigned p1102_pending;
static HIE_tdstSuperObject *p1102_root;

static int p666_at(HIE_tdstSuperObject *so,int i,int child)
{
    const P666Site *site=p666_get(i);
    const MTH3D_tdstVector *v=POS_fn_p_stGetTranslationVector(so->hGlobalMatrix);
    return site && v && v->xX==site->x && v->xY==site->y && v->xZ==site->z+(float)child;
}

static int p666_phase(HIE_tdstSuperObject *so,int child)
{
    tdstEngineObject *obj=HIE_fn_hGetSuperObjectObject(so);
    AI_tdstMind *mind;
    AI_tdstIntelligence *ai;
    AI_tdstScriptAI *table;
    AI_tdstComport *actions;
    if (!obj || !obj->h_Brain || !(mind=obj->h_Brain->p_stMind) ||
        !(ai=mind->p_stIntelligence) || !ai->p_p_stScriptAI ||
        !(table=*ai->p_p_stScriptAI) || table->ulNbComport!=6 ||
        !(actions=(AI_tdstComport *)table->p_stComport)) return 0;
    for (int j=0;j<6;j++)
        if (actions[j].ucNbRules!=(child && (j==0 || j==2) ? 2 : 1)) return 0;
    if (child && ai->p_stCurrentComport==actions+5 && ai->p_stPrevComport!=actions+4)
        return 0;
    return oso_learn_rule(so);
}

static int p666_site(HIE_tdstSuperObject *so,int dormant)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    const P666Site *site;
    int i;
    if (!st || st->h_SuperObject!=so || !gp_stDynamicWorld ||
        so->hFatherDyn!=(dormant ? gp_stInactiveDynamicWorld : gp_stDynamicWorld) ||
        !so->hGlobalMatrix || HIE_fn_SO_bIsSuperimposed(so) ||
        (st->ucMiscFlags&(7|GAM_C_Always))!=(dormant ? 2 : 6) ||
        st->ucHitPoints || st->ucHitPointsMax || st->ucPlatFormType ||
        (i=p666_index(st->otObjectPersonalType))<0 || !(site=p666_get(i)) ||
        st->otObjectFamilyType!=site->family || st->otObjectModelType!=site->model ||
        (int)st->eInitFlagWhenDeadOrTaken!=site->reset || !p666_at(so,i,0)) return -1;
    return i;
}

static int p666_child(HIE_tdstSuperObject *so,unsigned long rank,const P666Site *site)
{
    MS_tdxHandleToStandardGame st=oso_std(so);
    return st && st->h_SuperObject==so && so->hFatherDyn==gp_stDynamicWorld &&
        so->hGlobalMatrix && so->hLocalMatrix && st->otObjectFamilyType==9 &&
        site && st->otObjectModelType==site->child && !st->eInitFlagWhenDeadOrTaken &&
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))==
            (GAM_C_Active|GAM_C_Always) &&
        st->otObjectPersonalType==(long)(C_AlwaysObjectType+rank) &&
        !st->ucPlatFormType && !HIE_fn_SO_bIsSuperimposed(so);
}

static void p666_forget(unsigned long rank)
{
    for (int i=0;i<P666_CAP;i++) {
        P666Slot *s=p666_slots+i;
        if (s->child && s->rank==rank) {
            if (s->hidden || s->captured || s->restored==2) { s->child=NULL; s->child_mem=NULL; }
            else *s=(P666Slot){0};
        }
    }
}

static void p666_created(unsigned long rank)
{
    HIE_tdstSuperObject *parent,*child;
    AI_tdstDsgMem *p,*c;
    int i,restore;
    p666_forget(rank);
    if (!oso_cage_lum_pool(rank) || !(parent=g_stAlways.d_hAlwaysGenerator[rank]) ||
        (i=p666_site(parent,0))<0) return;
    restore=p1102_root==gp_stDynamicWorld && p1102_map==p666_map() && (p1102_pending&(1u<<i));
    /* A second simultaneous child makes this association ambiguous. */
    if (p666_slots[i].child) { p666_slots[i]=(P666Slot){0}; return; }
    p666_slots[i]=(P666Slot){0};
    if (!p666_child(child=g_stAlways.d_stAlwaysSuperObject+rank,rank,p666_get(i)) ||
        p666_phase(parent,0)!=1 || !p666_at(child,i,1) ||
        !(p=oso_cage_lum_mem(parent)) || !(c=oso_cage_lum_mem(child)) ||
        p==c || p->p_cDsgMemBuffer==c->p_cDsgMemBuffer) return;
    p666_slots[i]=(P666Slot){gp_stDynamicWorld,parent,child,p,c,rank,0,restore,0,p666_get(i)};
}

/* Find the fixed actor afresh, including an ambiguity check. Never follow
 * retained pointers from a former allocation. Parent I3 can precede child
 * I6 by hundreds of native frames during checkpoint restoration. */
static int p666_valid(int i,P666Slot *s)
{
    HIE_tdstSuperObject *found=NULL,*c;
    AI_tdstDsgMem *pm,*cm;
    int phase,count=0,live=0,dormant=0;
    if (!gp_stDynamicWorld || gp_stDynamicWorld!=s->root ||
        !s->site || s->site!=p666_get(i)) return 0;
    for (int pass=0;pass<2;pass++) {
        HIE_tdstSuperObject *root=pass ? gp_stInactiveDynamicWorld : gp_stDynamicWorld;
        if (!root) return 0;
        for (HIE_tdstSuperObject *so=root->hFirstElementDyn;so;so=so->hNextBrotherDyn) {
            MS_tdxHandleToStandardGame st=oso_std(so);
            if (++count>4096) return 0;
            if (so==s->child && (pass || ++live!=1)) return 0;
            if (st && st->otObjectPersonalType==s->site->uid-1) {
                /* Validate both lists; visible samples require an active parent below. */
                if (found) return 0;
                dormant=pass;
                found=so;
            }
        }
    }
    if (!found || found!=s->parent || p666_site(found,dormant)!=i ||
        !(pm=oso_cage_lum_mem(found)) || pm!=s->parent_mem ||
        (*pm->p_p_stDsgVar)->ucNbDsgVar!=9 || (*pm->p_p_stDsgVar)->ulSize!=33 ||
        !oso_cage_lum_field(pm,5,16,eDsgVarType_Perso,0,4) ||
        ((phase=p666_phase(found,0))!=2 && phase!=3)) return 0;
    if (!s->child) return s->hidden!=0 || s->captured || s->restored;
    if (!live || !oso_cage_lum_pool(s->rank) || g_stAlways.d_hAlwaysGenerator[s->rank]!=found ||
        (c=g_stAlways.d_stAlwaysSuperObject+s->rank)!=s->child ||
        memcmp(pm->p_cDsgMemBuffer+16,&c,sizeof c) || !p666_child(c,s->rank,s->site) ||
        !(cm=oso_cage_lum_mem(c)) || cm!=s->child_mem ||
        (*cm->p_p_stDsgVar)->ucNbDsgVar!=11 || (*cm->p_p_stDsgVar)->ulSize!=51 ||
        !oso_cage_lum_field(cm,0,50,eDsgVarType_0To255,0,1) ||
        cm->p_cDsgMemBuffer[50]!=3) return 0;
    return 1;
}

#ifndef OSO_CONTACT_GUEST
/* Call only after p666_valid has checked this allocation. */
static int p1102_bound(P666Slot *s)
{
    int phase;
    if (s->root!=p1102_root || p1102_map!=p666_map()) return 0;
    if (!s->child) return s->restored==2;
    phase=p666_phase(s->child,1);
    if (phase!=1 && phase!=5 && phase!=6) return 0;
    /* Always creation precedes the script's d5 and child subtype
     * writes. Transfer a selected bit only after p666_valid and the
     * phase check agree. A rejected allocation is not the first binding. */
    p1102_pending&=~(1u<<(unsigned)(s-p666_slots));
    s->restored=2;
    return 1;
}

/* Only an accepted checkpoint supplies these bits. A pending bit can
 * survive capture before first birth, but cannot draw or publish. */
void oso_marker_restore_hidden(unsigned mask)
{
    const P666Site *map=p666_map();
    if (oso_seat() || !map || mask>=(1u<<map->count) || !gp_stDynamicWorld) return;
    p1102_root=gp_stDynamicWorld;
    p1102_map=map;
    p1102_pending=mask;
    for (int i=0;i<P666_CAP;i++) {
        P666Slot *s=p666_slots+i;
        if (s->restored) {
            s->restored=0;
            s->hidden=0;
            if (!s->child) *s=(P666Slot){0};
        }
        if (!s->root || !(mask&(1u<<i))) continue;
        if (s->root==p1102_root && s->child && s->site==p666_get(i)) {
            s->hidden=0;
            s->restored=1;
        }
    }
}

unsigned oso_marker_hidden_mask(void)
{
    unsigned mask;
    if (oso_seat() || !gp_stDynamicWorld ||
        !p666_map()) return 0;
    mask=p1102_root==gp_stDynamicWorld && p1102_map==p666_map() ? p1102_pending : 0;
    for (int i=0;i<P666_CAP;i++) {
        P666Slot *s=p666_slots+i;
        if (!s->root || !p666_valid(i,s)) continue;
        if (s->restored && p1102_bound(s)) mask|=1u<<i;
        else if (!s->child) {
            if (s->hidden || s->captured) mask|=1u<<i;
        } else if (p666_phase(s->child,1)==6 && (s->child->ulFlags&HIE_C_Flag_ulHidden)) {
            /* Capture has no WORLD tick. Retain the native observation across retirement. */
            if (g_stEngineStructure.eEngineMode==E_EM_ModePlaying) s->captured=1;
            mask|=1u<<i;
        }
    }
    return mask;
}

int oso_marker_host_hide(void *actor)
{
    for (int i=0;i<P666_CAP;i++) {
        P666Slot *s=p666_slots+i;
        if (actor && actor==s->child && s->restored && !oso_seat() &&
            g_stEngineStructure.eEngineMode==E_EM_ModePlaying && p666_valid(i,s) &&
            p1102_bound(s)) return 1;
    }
    return 0;
}

static int p666_axis(float delta)
{
    if (!(delta>-32.f && delta<32.f)) return 0;
    return 32768+(int)(delta*1024.f);
}

static void p666_publish(char *body,unsigned long tick,int complete,int *count)
{
    if (!tick || oso_seat() || g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !p666_map()) return;
    for (int i=0;i<P666_CAP;i++) {
        P666Slot *s=p666_slots+i;
        char text[32],*at=NULL;
        int n=0;
        if (!s->root || !p666_valid(i,s)) continue;
        if (s->restored) {
            if (!p1102_bound(s)) continue;
            if (!s->hidden && complete) s->hidden=tick;
        } else if (s->child) {
            int phase=p666_phase(s->child,1);
            if (phase==6 && (s->child->ulFlags&HIE_C_Flag_ulHidden)) {
                if (!s->hidden) s->hidden=tick;
            } else if (phase==5 && s->parent->hFatherDyn==gp_stDynamicWorld &&
                       !(s->child->ulFlags&HIE_C_Flag_ulHidden) && !s->hidden && !s->captured) {
                const MTH3D_tdstVector *v=POS_fn_p_stGetTranslationVector(s->child->hGlobalMatrix);
                int x=p666_axis(v->xX-s->site->x);
                int y=p666_axis(v->xY-s->site->y);
                int z=p666_axis(v->xZ-(s->site->z+1.f));
                if (!x || !y || !z || (x==32768 && y==32768 && z==32768)) continue;
                n=snprintf(text,sizeof text,",M1:V:%d:%d:%d",x,y,z);
            } else continue;
        }
        if (!s->child && s->captured && !s->hidden && complete) s->hidden=tick;
        if (s->hidden && s->hidden<=tick)
            n=snprintf(text,sizeof text,",M1:H:%lu",s->hidden);
        if (!complete || n<=0 || n>=(int)sizeof text ||
            strlen(body)+n>OSO_WORLD_BYTES-64) continue;
        for (int j=0;j<2;j++) {
            const char *base=s->site->row[j];
            if ((at=strstr(body,base))!=NULL) { at+=strlen(base); break; }
        }
        if (!at && s->hidden && count && *count<OSO_ENTITY_CAP &&
            !strstr(body,s->site->prefix) &&
            oso_world_actor(s->parent,(HIE_tdstSuperObject *)oso_actor2())) {
            /* The fixed actor itself is still in a current world list. Its
             * actual flags and exact identity were checked this frame. */
            int flags=oso_std(s->parent)->ucMiscFlags;
            const char *row=s->site->row[(flags&32 ? 1 : 0)+(flags&4 ? 0 : 2)];
            if ((flags!=10 && flags!=42 && flags!=14 && flags!=46) ||
                strlen(body)+strlen(row)+n>OSO_WORLD_BYTES-64) continue;
            strcat(body,row);
            at=body+strlen(body);
            ++*count;
        }
        if (!at || (*at && *at!=' ')) continue;
        memmove(at+n,at,strlen(at)+1);
        memcpy(at,text,n);
    }
}
#else
extern int p666_current(unsigned long,const char *);
/* Called at character submission, after native WORLD commit. No cached
 * guest decision survives another pass, visit, lease or allocation. */
int p666_display(HIE_tdstSuperObject *so,POS_tdstCompletePosition *local)
{
    int i;
    const char *line,*base,*item,*at,*level=NULL;
    unsigned long tick;
    P666Sample sample;
    MTH3D_tdstVector v;
    const P666Site *site;
    if (!so || !local) return 0;
    for (i=0;i<P666_CAP && so!=p666_slots[i].child;i++) {}
    if (i==P666_CAP || !(site=p666_get(i)) || p666_slots[i].site!=site ||
        !p666_current(tick=oso_snapshot_tick(),site->level) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying ||
        !(line=oso_world_line()) || !strstr(line,",M1:") ||
        !p666_valid(i,p666_slots+i) || !p666_at(so,i,1) ||
        (p666_phase(so,1)!=1 && p666_phase(so,1)!=5)) return 0;
    for (int j=0;j<4;j++) {
        base=site->row[j];
        if (!(item=strstr(line,base))) continue;
        at=item+strlen(base);
        if (!p666_parse(&at,item,tick,site->uid,(j&1 ? 46 : 14)-(j>=2 ? 4 : 0),&level,&sample) || strcmp(level,site->level)) return 0;
        if (sample.hidden) return sample.hidden>=oso_scene_visit() ? -1 : 0;
        if (p666_slots[i].parent->hFatherDyn!=gp_stDynamicWorld) return 0;
        *local=*(POS_tdstCompletePosition *)so->hLocalMatrix;
        v=*POS_fn_p_stGetTranslationVector(local);
        v.xX+=((long)sample.axis[0]-32768)/1024.f;
        v.xY+=((long)sample.axis[1]-32768)/1024.f;
        v.xZ+=((long)sample.axis[2]-32768)/1024.f;
        POS_fn_vSetTranslationVector(local,&v);
        return 1;
    }
    return 0;
}
#endif
#endif
static void oso_pool_trace_retired(unsigned long rank)
{
    if (rank >= oso_pool_end || !oso_pool[rank].serial) return;
    if (oso_pool_log)
        fprintf(oso_pool_log,"RETIRE %lu %lu\n",oso_pool_revision,oso_pool[rank].serial);
    memset(&oso_pool[rank],0,sizeof oso_pool[rank]);
    while (oso_pool_end && !oso_pool[oso_pool_end-1].serial) --oso_pool_end;
}

static void oso_view_retire_support(void *parent);

/* Only the allocator's pre-invalidation callback proves retirement. */
void oso_pool_retired(unsigned long rank)
{
    if (g_stAlways.d_stAlwaysSuperObject && rank<g_stAlways.ulMaxNumberOfAlways)
        oso_view_retire_support(&g_stAlways.d_stAlwaysSuperObject[rank]);
#ifdef RAYMAN2_REGRESS
    p666_forget(rank);
#endif
    oso_cage_lum_retired(rank);
    oso_pool_trace_retired(rank);
}

static void oso_pool_teardown(void)
{
    oso_view_retire_support(NULL);
#ifdef RAYMAN2_REGRESS
    memset(p666_slots,0,sizeof p666_slots);
    p1102_pending=0; p1102_root=NULL; p1102_map=NULL;
#endif
    oso_cage_lum_teardown();
    if (oso_pool_log) {
        fprintf(oso_pool_log,"END %lu\n",oso_pool_revision);
        fclose(oso_pool_log);
        oso_pool_log = NULL;
    }
    memset(oso_pool,0,sizeof oso_pool);
    oso_pool_end = 0;
    if (oso_pool_revision != ULONG_MAX) ++oso_pool_revision;
    else oso_pool_serial = ULONG_MAX; /* Never alias an earlier visit. */
}

void oso_pool_created(unsigned long rank)
{
    HIE_tdstSuperObject *so;
    MS_tdxHandleToStandardGame s;
    char family[16], model[16];
    const char *path = getenv("OSO_POOL_LOG");
#ifdef RAYMAN2_REGRESS
    p666_created(rank);
#endif
    oso_cage_lum_created(rank);
    if (!path || !*path || rank >= g_stAlways.ulMaxNumberOfAlways ||
        !g_stAlways.d_stAlwaysSuperObject || !g_stAlways.d_hAlwaysGenerator) return;
    if (!oso_pool_log && !(oso_pool_log=fopen(path,"ab"))) return;
    if (rank >= OSO_POOL_LIMIT || oso_pool_serial == ULONG_MAX) {
        fprintf(oso_pool_log,"INCOMPLETE %lu\n",oso_pool_revision);
        return;
    }
    oso_pool_trace_retired(rank);
    so = &g_stAlways.d_stAlwaysSuperObject[rank];
    s = oso_std(so);
    if (!s || s->otObjectPersonalType != (long)(C_AlwaysObjectType+rank) ||
        !g_stAlways.d_hAlwaysGenerator[rank] || s->otObjectFamilyType < 0 ||
        s->otObjectModelType < 0) {
        fprintf(oso_pool_log,"INCOMPLETE %lu\n",oso_pool_revision);
        return;
    }
    oso_type_label(family,s->otObjectFamilyType,0);
    oso_type_label(model,s->otObjectModelType,1);
    oso_pool[rank].serial = ++oso_pool_serial;
    if (oso_pool_end <= rank) oso_pool_end = rank+1;
    fprintf(oso_pool_log,"SPAWN %lu %lu %lu %s %s\n",
            oso_pool_revision,oso_pool_serial,rank,family,model);
}

/* Read the actual parent after execution, not a script's requested link.
 * Emit a heartbeat for every sample so a lost frame invalidates a baseline. */
static void oso_pool_sample(unsigned long tick)
{
    unsigned long rank;
    if (!oso_pool_log) return;
    for (rank=0;rank<oso_pool_end;++rank) {
        OsoPoolRecord *r = &oso_pool[rank];
        HIE_tdstSuperObject *so;
        MS_tdxHandleToStandardGame s;
        MTH3D_tdstVector *pos;
        unsigned carrier;
        if (!r->serial) continue;
        if (rank >= g_stAlways.ulMaxNumberOfAlways || !g_stAlways.d_stAlwaysSuperObject ||
            !g_stAlways.d_hAlwaysGenerator || !g_stAlways.d_hAlwaysGenerator[rank]) {
            oso_pool_trace_retired(rank);
            continue;
        }
        so = &g_stAlways.d_stAlwaysSuperObject[rank];
        s = oso_std(so);
        if (!s || s->otObjectPersonalType != (long)(C_AlwaysObjectType+rank) ||
            !so->hGlobalMatrix || !(pos=POS_fn_p_stGetTranslationVector(
                HIE_fn_hGetSuperObjectGlobalMatrix(so))) || !oso_coord(pos->xX) ||
            !oso_coord(pos->xY) || !oso_coord(pos->xZ)) {
            fprintf(oso_pool_log,"INCOMPLETE %lu\n",oso_pool_revision);
            continue;
        }
        carrier = oso_interaction_seat(so->hFatherDyn);
        if (r->sampled && r->carrier == carrier && r->last.xX == pos->xX &&
            r->last.xY == pos->xY && r->last.xZ == pos->xZ) continue;
        r->last = *pos;
        r->carrier = carrier;
        r->sampled = 1;
        fprintf(oso_pool_log,"PLACE %lu %lu %u %.9g %.9g %.9g\n",
                oso_pool_revision,r->serial,carrier,(double)pos->xX,
                (double)pos->xY,(double)pos->xZ);
    }
    fprintf(oso_pool_log,"FRAME %lu %lu\n",oso_pool_revision,tick);
    fflush(oso_pool_log);
}
#endif

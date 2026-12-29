/* Host only. Included by Always.c (OSO_FIRE_POOL) and the publisher in oso.h.
 * The table observes native allocations. No pointer or pool rank goes on wire. */
#ifndef OSO_FIRE_HOST_H
#define OSO_FIRE_HOST_H
#if defined(OSO_CONTACT_GUEST) || defined(OSO_FIRE_GUEST)
#error "Apply the FIRE1 producer to the host inventory only"
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { OSO_FIRE_MAX=16, OSO_FIRE_SUN=1, OSO_FIRE_KEG=2 };
typedef struct {
    uint64_t serial;
    unsigned source,kind;
    long x,y,z;
} OsoFireRecord;

unsigned oso_fire_collect(OsoFireRecord *records,int wipe);

static int oso_fire_host(void)
{
    const char *dir=getenv("OSO_DIR");
    return !oso_seat() && dir && *dir && getenv("OSO_PLAYERS");
}

extern unsigned long oso_fire_visit;
#ifdef OSO_FIRE_POOL
unsigned long oso_fire_visit;
typedef struct {
    const char *map;
    unsigned id;
    long family,model,sun;
    const char *name;
} OsoFireSite;

/* Numeric identities are local to the map. A row is permission to inspect
 * this generator, never evidence of a launch. Compare untruncated names. */
static const OsoFireSite oso_fire_sites[]={
    {"Bast_20",59,18,38,11,"FRH_sbire_gnak"},
    {"Bast_20",53,18,38,11,"FRH_sbire_gnak"},
    {"Bast_20",27,18,25,11,"OLD_SBIRE_shoot_sol"},
    {"Bast_20",81,18,25,11,"OLD_SBIRE_shoot_sol"},
    {"Water_10",24,16,22,12,"FRH_sbire_gnak"},
    {"GLob_10",31,21,30,18,"ARG_SimpleSbire"},
    {"GLob_10",32,21,30,18,"ARG_SimpleSbire"},
    {"Morb_10",51,21,29,12,"OLD_SBIRE_shoot_sol"},
    {"Morb_10",69,21,29,12,"OLD_SBIRE_shoot_sol"},
    {"Morb_10",160,21,29,12,"OLD_SBIRE_shoot_sol"},
    {"Chase_22",22,13,18,11,"ARG_SimpleSbire"},
    {"GLob_20",28,21,27,17,"ARG_SimpleSbire"},
    {"GLob_20",47,21,38,17,"FRH_sbire_gnak"},
    {"Learn_31",33,20,26,15,"FRH_sbire_gnak"},
    {"Learn_40",38,20,28,16,"ARG_SimpleSbire"},
    {"Learn_40",43,20,28,16,"ARG_SimpleSbire"},
    {"Learn_40",60,20,36,16,"FRH_sbire_gnak"},
    {"Learn_40",61,20,36,16,"FRH_sbire_gnak"},
    {"Learn_40",63,20,36,16,"FRH_sbire_gnak"},
    {"Morb_00",31,20,24,12,"ARG_SimpleSbire"},
    {"Morb_00",32,20,24,12,"ARG_SimpleSbire"},
    {"Morb_00",74,20,24,12,"ARG_SimpleSbire"},
    {"Morb_00",75,20,24,12,"ARG_SimpleSbire"},
    {"Plum_00",37,22,28,12,"FRH_sbire_gnak"},
    {"Plum_00",38,22,28,12,"FRH_sbire_gnak"},
    {"Plum_00",77,22,28,12,"FRH_sbire_gnak"},
    {"Ski_60",51,30,38,14,"ARG_SimpleSbire"},
    {"Water_10",34,16,31,12,"ARG_SimpleSbire"},
    {"Bast_10",43,13,31,11,"OLD_SBIRE_shoot_sol"},
    {"Cask_30",38,23,29,15,"OLD_SBIRE_shoot_sol"},
    {"Chase_10",86,27,37,16,"OLD_SBIRE_shoot_sol"},
    {"Earth_10",44,22,29,13,"OLD_SBIRE_shoot_sol"},
    {"Learn_31",55,20,35,15,"OLD_SBIRE_shoot_sol"},
    {"Learn_40",62,20,37,16,"OLD_SBIRE_shoot_sol"},
    {"Learn_60",17,13,16,10,"OLD_SBIRE_shoot_sol"},
    {"Nave_15",102,28,38,17,"ARG_SimpleSbire"},
    {"Rodeo_10",25,19,24,14,"OLD_SBIRE_shoot_sol"},
    {"Rodeo_10",28,19,24,14,"OLD_SBIRE_shoot_sol"},
    {"Rodeo_40",42,21,28,14,"OLD_SBIRE_shoot_sol"},
    {"Whale_00",37,18,26,12,"FRH_sbire_gnak"}
};

typedef struct {
    const OsoFireSite *site;
    HIE_tdstSuperObject *child,*generator,*world;
    uint64_t serial;
    unsigned long frame;
    long family,model;
    unsigned kind;
} OsoFireLaunch;

#define OSO_FIRE_SLOTS (sizeof oso_shots/sizeof *oso_shots)
static OsoFireLaunch oso_fire_launch[OSO_FIRE_SLOTS];
static unsigned long oso_fire_end;

static void oso_fire_reset(void)
{
    ++oso_fire_visit;
    memset(oso_fire_launch,0,sizeof oso_fire_launch);
    oso_fire_end=0;
}

static void oso_fire_forget(unsigned long i)
{
    if (i>=oso_fire_end) return;
    oso_fire_launch[i]=(OsoFireLaunch){0};
    while (oso_fire_end && !oso_fire_launch[oso_fire_end-1].serial) --oso_fire_end;
}

static int oso_fire_name(long index,int model,const char *name)
{
    tdhHandleToObjectTypeElement t=model ?
        LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hModelType) :
        LST2_M_DynamicGetFirstElement(&g_stObjectTypes.hFamilyType);
    if (index<0 || index>=C_AlwaysObjectType) return 0;
    while (t && index>0) {
        t=LST2_M_DynamicGetNextElement(t);
        --index;
    }
    return t && t->szName && !strcmp(t->szName,name);
}

static MS_tdxHandleToStandardGame oso_fire_actor(HIE_tdstSuperObject *so)
{
    tdstEngineObject *obj;
    if (!so || so->ulTypeOfLinkedObject!=HIE_C_ulActor ||
        !(obj=HIE_fn_hGetSuperObjectObject(so)) || !obj->h_StandardGame ||
        obj->h_StandardGame->h_SuperObject!=so) return NULL;
    return obj->h_StandardGame;
}

static const OsoFireSite *oso_fire_site(HIE_tdstSuperObject *generator)
{
    MS_tdxHandleToStandardGame s;
    unsigned i;
    if (generator==g_stEngineStructure.g_hMainActor ||
        generator==g_stEngineStructure.g_hNextMainActor ||
        !(s=oso_fire_actor(generator)) || s->otObjectPersonalType<0 ||
        s->otObjectPersonalType>=C_AlwaysObjectType ||
        (s->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=GAM_C_Active)
        return NULL;
    for (i=1;i<=4;++i) if (generator==oso_player_actor((int)i)) return NULL;
    for (i=0;i<sizeof oso_fire_sites/sizeof *oso_fire_sites;++i) {
        const OsoFireSite *a=oso_fire_sites+i;
        if (a->id==(unsigned)s->otObjectPersonalType+1 && a->family==s->otObjectFamilyType &&
            a->model==s->otObjectModelType && !strcmp(a->map,g_stEngineStructure.szLevelName) &&
            oso_fire_name(a->family,0,"pirate_sbire") && oso_fire_name(a->model,1,a->name))
            return a;
    }
    return NULL;
}

/* Use the allocator's actual model, not an AI cursor, target, projectile
 * bit or a simultaneous change of behavior. The template ID is zero based. */
static unsigned oso_fire_kind(const OsoFireSite *site,MS_tdxHandleToStandardGame m)
{
    long f=m->otObjectFamilyType,b=m->otObjectModelType,p=m->otObjectPersonalType;
    if (!(m->ucMiscFlags&GAM_C_Always) || p<0 || p>=C_AlwaysObjectType) return 0;
    if (!strcmp(site->map,"Bast_20")) {
        if (site->id==53 && f==11 && b==14 && p==14 &&
            oso_fire_name(f,0,"tonneau_boum") && oso_fire_name(b,1,"OLD_alw_tonneau_model"))
            return OSO_FIRE_KEG;
    }
    if (b!=site->sun || p!=site->sun) return 0;
    if (f==6 && oso_fire_name(f,0,"faisceau") && oso_fire_name(b,1,"SUN_basic"))
        return OSO_FIRE_SUN;
    return 0;
}

/* Always.c immediately after oso_record_generator, before nested init.
 * The combat allocator already excluded clone allocation and all player
 * ancestry. Require the exact pool pointer, generator and current serial.
 * The relay accepts positive uint32 serials. Never wrap a combat serial. */
static void oso_fire_allocated(unsigned long i,HIE_tdstSuperObject *child,
                               HIE_tdstSuperObject *generator,tdstEngineObject *model)
{
    MS_tdxHandleToStandardGame m,c;
    const OsoFireSite *site;
    uint64_t serial;
    unsigned kind;
    oso_fire_forget(i);
    if (i>=OSO_FIRE_SLOTS || oso_source || !gp_stDynamicWorld || !model ||
        !(m=model->h_StandardGame) || (m->otObjectFamilyType!=6 && m->otObjectFamilyType!=11) ||
        !oso_fire_host() || !(serial=oso_bast_barrel_serial(i,child,generator)) ||
        serial>UINT32_MAX || serial!=oso_shot_serial || !(c=oso_fire_actor(child)) ||
        c->otObjectPersonalType!=(long)(C_AlwaysObjectType+i) || !(c->ucMiscFlags&GAM_C_Always) ||
        c->otObjectFamilyType!=m->otObjectFamilyType || c->otObjectModelType!=m->otObjectModelType ||
        !(site=oso_fire_site(generator)) || !(kind=oso_fire_kind(site,m))) return;
    oso_fire_launch[i]=(OsoFireLaunch){site,child,generator,gp_stDynamicWorld,serial,
        oso_shots[i].allocated,c->otObjectFamilyType,c->otObjectModelType,kind};
    if (i>=oso_fire_end) oso_fire_end=i+1;
}

static int oso_fire_coord(double v,long *milli)
{
    if (!(v>=-10000.0 && v<=10000.0)) return 0;
    *milli=(long)(v*1000.0+(v<0 ? -0.5 : 0.5));
    return 1;
}

/* Only compare the generator's address from here on. It may have retired.
 * The live slot and immutable source ID belong to this allocation alone. */
unsigned oso_fire_collect(OsoFireRecord *records,int wipe)
{
    unsigned long i;
    unsigned n=0,j;
    if (wipe || !oso_fire_host()) {
        if (oso_fire_end) oso_fire_reset();
        return 0;
    }
    for (i=0;i<oso_fire_end;++i) {
        const OsoFireLaunch *r=oso_fire_launch+i;
        MS_tdxHandleToStandardGame c;
        MTH3D_tdstVector *pos;
        OsoFireRecord item;
        if (!r->serial) continue;
        if (r->world!=gp_stDynamicWorld || strcmp(r->site->map,g_stEngineStructure.szLevelName) ||
            oso_charge_serial(i,r->child,r->generator,r->frame)!=r->serial ||
            !(c=oso_fire_actor(r->child)) || c->otObjectPersonalType!=(long)(C_AlwaysObjectType+i) ||
            c->otObjectFamilyType!=r->family || c->otObjectModelType!=r->model ||
            (c->ucMiscFlags&(GAM_C_Always|GAM_C_Active|GAM_C_DesactivateAtAll))!=
                (GAM_C_Always|GAM_C_Active)) {
            oso_fire_forget(i);
            continue;
        }
        if (!r->child->hGlobalMatrix || !(pos=POS_fn_p_stGetTranslationVector(
                HIE_fn_hGetSuperObjectGlobalMatrix(r->child))) ||
            !oso_fire_coord(pos->xX,&item.x) || !oso_fire_coord(pos->xY,&item.y) ||
            !oso_fire_coord(pos->xZ,&item.z)) continue;
        if (n==OSO_FIRE_MAX) return 0; /* Never publish an arbitrary prefix. */
        for (j=0;j<n;++j) if (records[j].serial==r->serial) return 0;
        item.serial=r->serial;
        item.source=r->site->id;
        item.kind=r->kind;
        records[n++]=item;
    }
    return n;
}
#endif

#ifndef OSO_LESSON_SITES
#define OSO_LESSON_SITES
typedef struct {
    const char *level;
    unsigned id,family,model;
    const char *name;
    unsigned pages,radius,flight,key,texts[9];
} OsoLessonSite;
static const OsoLessonSite oso_lesson_sites[]={
    {"Bast_20",115,39,58,"DS1_Aide_Murfy_Straff",5,13,0,1178,{476,480,482,483,484}},
    {"Learn_60",49,20,26,"OLP_Murfy",2,13,1,1179,{536,537}},
    {"Plum_00",114,31,41,"YAL_SDZ_MurfyAOJ_I1",9,18,0,1183,{551,552,553,554,555,556,557,558,559}},
    {"Rodeo_10",43,27,37,"OLP_murfy_aide_missile",3,11,0,1182,{560,561,562}},
    {"Water_10",91,30,41,"DS1_SDZ_MurfyAOJ_bleu",8,12,0,1180,{563,564,565,566,567,568,569,570}},
    {"Water_10",92,30,41,"DS1_SDZ_MurfyAOJ_red",8,12,0,1180,{563,564,565,566,567,568,569,570}},
    {"Water_20",56,21,27,"MIC_MurfyAOJ",4,2,0,1184,{573,574,575,576}},
    {"Whale_05",48,26,35,"XAP_SDZ_Murfy",4,5,2,1181,{577,578,579,580}},
};
static inline const OsoLessonSite *oso_lesson_site(const char *level,unsigned id)
{
    unsigned i;
    if (!level) return NULL;
    for (i=0;i<sizeof oso_lesson_sites/sizeof *oso_lesson_sites;i++) {
        const OsoLessonSite *p=oso_lesson_sites+i;
        if (id==p->id && !_stricmp(level,p->level)) return p;
    }
    return NULL;
}
#endif
#ifdef OSO_IMPLEMENTATION
#ifndef OSO_WATER_ACK_H
#define OSO_WATER_ACK_H
#include <stdint.h>
typedef struct {
    uint64_t visit,lease;
    unsigned long epoch,owner,connection,episode;
    unsigned guide;
} OsoWaterKey;
typedef enum { OSO_WATER_BOUND=1, OSO_WATER_HANDBACK=2 } OsoWaterEvent;
int oso_water_lesson_pending(OsoWaterKey *out);
int oso_water_ack(const OsoWaterKey *key,OsoWaterEvent event);
#endif
/* Only a key actually advertised with its lesson can receive feedback. */
static OsoWaterKey oso_water_sent;

static void oso_water_publish(FILE *out,unsigned long tick,unsigned long episode,unsigned guide)
{
    OsoWaterKey k;
    if ((guide!=91 && guide!=92) || !oso_water_lesson_pending(&k) ||
        !k.visit || !k.owner || !k.lease || !k.connection || !k.epoch ||
        k.episode!=episode || k.guide!=guide) return;
    if (fprintf(out,"WCH1 %lu %llu %lu %llu %lu %lu %u %lu\n",tick,
                (unsigned long long)k.visit,k.owner,(unsigned long long)k.lease,
                k.connection,k.episode,k.guide,k.epoch)>0) oso_water_sent=k;
}

static void oso_water_ingest(FILE *out)
{
    const OsoWaterKey *k=&oso_water_sent;
    OsoWaterKey live;
    char data[160],expected[160];
    FILE *f;
    size_t n;
    int ok,len;
    if (!k->visit || !oso_water_lesson_pending(&live) ||
        live.visit!=k->visit || live.epoch!=k->epoch || live.owner!=k->owner ||
        live.lease!=k->lease || live.connection!=k->connection ||
        live.episode!=k->episode || live.guide!=k->guide) return;
    f=oso_open("/water-ack.txt","rb");
    if (!f) return;
    n=fread(data,1,sizeof data,f);
    ok=feof(f) && !ferror(f);
    if (fclose(f) || !ok) return;
    len=snprintf(expected,sizeof expected,"WACK1 %llu %lu %llu %lu %lu %u %lu ",
                 (unsigned long long)k->visit,k->owner,(unsigned long long)k->lease,
                 k->connection,k->episode,k->guide,k->epoch);
    if (len<=0 || len>=(int)sizeof expected-2 || n!=(size_t)len+2 ||
        memcmp(data,expected,len) || data[len+1]!='\n' ||
        (data[len]!='1' && data[len]!='2')) return;
    /* P998 phase two is cumulative. P999 still requires host terminal. */
    if (oso_water_ack(k,OSO_WATER_BOUND) && data[len]=='2' &&
        oso_water_ack(k,OSO_WATER_HANDBACK)) {
        fprintf(out,"WOK1 %llu %lu %llu %lu %lu %u %lu 2\n",
                (unsigned long long)k->visit,k->owner,(unsigned long long)k->lease,
                k->connection,k->episode,k->guide,k->epoch);
        oso_water_sent=(OsoWaterKey){0};
    }
}

static void oso_fire_sample(FILE *out,unsigned long tick)
{
    OsoFireRecord items[OSO_FIRE_MAX];
    unsigned i,n;
    if (!out || !tick || tick>UINT32_MAX || !oso_fire_host()) return;
    /* The lesson observer owns host-side identity, episode and native input.
     * Publish cumulative approvals, including on frames after handback. */
    {
        extern int oso_lesson_state(unsigned long *,unsigned *,unsigned *,unsigned *);
        unsigned long episode;
        unsigned guide,pages,released;
        const OsoLessonSite *site;
        static const OsoLessonSite *prior;
        static unsigned long first,last,visit;
        static unsigned approved,ended;
        if (visit!=oso_fire_visit || tick<last || (prior && strcmp(prior->level,g_stEngineStructure.szLevelName)))
            prior=NULL;
        visit=oso_fire_visit;
        last=tick;
        if (!oso_life_wiped() && oso_lesson_state(&episode,&guide,&pages,&released) &&
            episode && episode<=tick &&
            (site=oso_lesson_site(g_stEngineStructure.szLevelName,guide)) &&
            !strcmp(site->level,g_stEngineStructure.szLevelName) && pages<=site->pages &&
            (!released || (released==1 && pages==site->pages)) &&
            (!prior || episode>first || (episode==first && prior==site &&
                pages>=approved && released>=ended))) {
            prior=site;
            first=episode;
            approved=pages;
            ended=released;
            if (fprintf(out,"LESSON1 %lu %lu %u %u %u\n",tick,episode,guide,pages,released) > 0)
                oso_water_publish(out,tick,episode,guide);
        }
    }
    oso_water_ingest(out);
    n=oso_fire_collect(items,oso_life_wiped());
    fprintf(out,"FIRE1 %lu %u",tick,n);
    for (i=0;i<n;++i) {
        const OsoFireRecord *r=items+i;
        fprintf(out," %llu:%u:%u:%ld:%ld:%ld",(unsigned long long)r->serial,
                r->source,r->kind,r->x,r->y,r->z);
    }
    fputc('\n',out);
}
#endif
#endif

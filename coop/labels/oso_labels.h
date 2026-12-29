#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "oso_actors.h"
#include "oso_net.h"
#include "oso_scene.h"
#include "FON/FON_globals.h"
#include "GLI/Vpt3D.h"
#include "GLI/Proj.h"
#include "GLI/Object.h"
#include "GLI/VisuS_st.h"
#include "GAM/Family.h"
#include "PO/POProto.h"
#include "GLI/GLI_BigGlobals.h"

#ifndef OSO_HUD_LAYOUT_H
#define OSO_HUD_LAYOUT_H
/* Pixel rectangles have exclusive right and bottom edges. Reserve the
 * native gauges first, then announcements, then the three remote players. */
enum { OSO_HUD_RESERVED=2 };
typedef struct { int x,y,w,h; } OsoHudRect;
typedef struct {
    OsoHudRect used[12];
    int count, width, height;
} OsoHudLayout;

static void oso_hud_reset(OsoHudLayout *layout, int w, int h)
{
    layout->count = OSO_HUD_RESERVED;
    layout->width = w;
    layout->height = h;
    layout->used[0] = (OsoHudRect){0,0,w/3,h/5};
    /* The Lum and cage counters occupy the opposite corner. The cage
       extends below the second row of digits during the opening. */
    layout->used[1] = (OsoHudRect){3*w/4,0,w-3*w/4,27*h/100};
}

static int oso_hud_overlap(OsoHudRect a, OsoHudRect b)
{
    return a.x < b.x+b.w+2 && b.x < a.x+a.w+2 &&
           a.y < b.y+b.h+2 && b.y < a.y+a.h+2;
}

/* Find the closest free vertical position. If the desired position overlaps
 * a reserved item, the nearest alternative must touch a reserved edge. */
static int oso_hud_reserve(OsoHudLayout *layout, OsoHudRect *r)
{
    int i, j, best=-1, distance=layout->height+1;
    if (r->w<=0 || r->h<=0 || r->w>layout->width || r->h>layout->height ||
        layout->count>=12) return 0;
    if (r->x<0) r->x=0;
    if (r->x>layout->width-r->w) r->x=layout->width-r->w;
    if (r->y<0) r->y=0;
    if (r->y>layout->height-r->h) r->y=layout->height-r->h;
    for (i=-1;i<2*layout->count;i++) {
        OsoHudRect candidate=*r;
        int delta;
        if (i>=0) {
            OsoHudRect other=layout->used[i/2];
            candidate.y=(i%2) ? other.y+other.h+2 : other.y-r->h-2;
        }
        if (candidate.y<0 || candidate.y>layout->height-r->h) continue;
        delta=candidate.y-r->y;
        if (delta<0) delta=-delta;
        if (delta>=distance) continue;
        for (j=0;j<layout->count;j++)
            if (oso_hud_overlap(candidate,layout->used[j])) break;
        if (j==layout->count) {
            best=candidate.y;
            distance=delta;
            if (!delta) break;
        }
    }
    if (best<0) return 0;
    r->y=best;
    layout->used[layout->count++]=*r;
    return 1;
}
#endif

/* Viewer-only draw decisions. Keep native actors and their links intact:
 * the first ordinary frame resumes the existing death and ride policies. */
#ifdef OSO_CONTACT_GUEST
/* The final native camera pass can outlast both the host's SCENE token
 * and the local hero's scripted reflex. Follow only a witnessed shot. */
static int oso_local_shot(void)
{
    static struct {
        uintptr_t world,hero,camera;
        unsigned long visit,epoch;
        uint64_t lease;
        int seat;
    } shot;
    int seat=oso_seat();
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO,*cam;
    tdxHandleToViewportManagement viewport=(tdxHandleToViewportManagement)
        g_stEngineStructure.a_hViewportArray;
    MS_tdxHandleToStandardGame st;
    if (seat>=1 && seat<=4 && gp_stDynamicWorld && hero && hero==oso_player_actor(seat) &&
        hero==g_stEngineStructure.g_hMainActor && oso_actor_generation(seat) &&
        oso_scene_visit() && oso_snapshot_epoch() && !oso_reconnecting() &&
        !oso_team_wipe() && !(oso_dead()&(1u<<(seat-1))) &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying && !g_stEngineStructure.xDemoMode &&
        oso_level() && !_stricmp(oso_level(),g_stEngineStructure.szLevelName) &&
        viewport && viewport->bValid && (cam=viewport->hCamera) &&
        (st=oso_std(cam)) && st->otObjectPersonalType==1 && st->otObjectFamilyType==1 &&
        st->otObjectModelType==1 && !(st->ucMiscFlags&GAM_C_Always) &&
        oso_receipt_rule(cam,0,0)==9 && (st=oso_std(hero)) &&
        !st->otObjectPersonalType && !st->otObjectFamilyType && !st->otObjectModelType) {
        if (oso_receipt_rule(hero,1,0)==14) {
            shot.world=(uintptr_t)gp_stDynamicWorld;
            shot.hero=(uintptr_t)hero;
            shot.camera=(uintptr_t)cam;
            shot.visit=oso_scene_visit();
            shot.epoch=oso_snapshot_epoch();
            shot.lease=oso_actor_generation(seat);
            shot.seat=seat;
        }
        if (shot.world==(uintptr_t)gp_stDynamicWorld && shot.hero==(uintptr_t)hero &&
            shot.camera==(uintptr_t)cam && shot.visit==oso_scene_visit() &&
            shot.epoch==oso_snapshot_epoch() && shot.seat==seat &&
            shot.lease==oso_actor_generation(seat)) return 1;
    }
    shot.seat=0;
    return 0;
}
#endif

static int oso_local_presentation(void)
{
    int seat=oso_seat();
    if (seat<1 || seat>4) return 0;
#ifdef OSO_CONTACT_GUEST
    if (oso_local_shot()) return 1;
    /* In the courtyard only the owner participates in the guide flight.
     * A stale retained actor must never be dereferenced at render time. */
    if (seat==1 && oso_b115.running && oso_b115.actor && oso_b115.ray &&
        oso_b115.world==gp_stDynamicWorld && oso_b115.ray==oso_player_actor(1) &&
        oso_b115.last.visit==oso_scene_visit() && oso_b115.last.epoch==oso_snapshot_epoch() &&
        oso_b115.last.lease==oso_actor_generation(1) &&
        !(oso_dead()&1) && !oso_team_wipe() && !oso_reconnecting() &&
        !_stricmp(g_stEngineStructure.szLevelName,"Bast_20")) return 1;
#endif
    return oso_scene_active();
}

int oso_hide_teammate(void *actor)
{
    int seat=oso_seat(),i;
    if (!actor || seat<1 || seat>4 || actor==oso_player_actor(seat)) return 0;
#ifdef OSO_BAST_BODY
    if (actor==oso_bast_body.omit) return 1;
#endif
    for (i=1;i<=4;++i)
        if (i!=seat && actor==oso_player_actor(i)) return oso_local_presentation();
    return 0;
}

extern int oso_native_line(GLD_tdstViewportAttributes *,const char *,int,int,int,
                           float,float,int *,int *);
static OsoHudLayout oso_text_layout;
static unsigned long oso_text_frame;
static FILE *oso_text_log;

static void oso_text_begin(int w,int h)
{
    if (!oso_text_frame) {
        const char *path=getenv("OSO_HUD_LOG");
        if (path && *path && getenv("R2_REGRESS_OUT")) oso_text_log=fopen(path,"ab");
    }
    ++oso_text_frame;
    if (oso_text_log && (oso_text_layout.width!=w || oso_text_layout.height!=h))
        fprintf(oso_text_log,"VIEWPORT %lu %d %d\n",oso_text_frame,w,h);
    oso_hud_reset(&oso_text_layout,w,h);
    if (oso_scene_active()) oso_text_layout.count=0;
}

static int oso_line(const char *text,int length,float x,float y,float cell,int slot)
{
    GLD_tdstViewportAttributes *hud=&g_stEngineStructure.stFixViewportAttr;
    OsoHudRect box;
    int w,h,size,drawn,limit=0,health=-1,bar=0,meter=0;
    int screen=(int)hud->dwWidth;
    if (!hud->p_vSpecificToXD || !hud->dwHeight || !screen || !text ||
        length<=0 || length>=64 || slot<0 || slot>4) return 0;
    if (slot) {
        health=oso_health(slot,&limit);
        if (health>=0 && limit>0 && health<=limit) {
            bar=(int)(cell*.2f+.5f);
            meter=(int)(cell*3+.5f);
            if (bar<6) bar=6;
            if (bar>26) bar=26;
            if (meter<24) meter=24;
            if (meter>384) meter=384;
        }
    }
    size=(int)(cell*365.f/hud->dwHeight+.5f);
    if (size>24) size=24;
    if (size<7) size=7;
    for (;size>=5;--size) {
        if (!oso_native_line(hud,text,length,size,0,0,0,&w,&h)) return 0;
        if (w<=screen*9/10) break;
    }
    if (size<5) return 0;
    box.w=w+4;
    if (bar && box.w<meter+4) box.w=meter+4;
    box.h=h+bar+(bar ? 6 : 4);
    box.x=(int)x-box.w/2;
    box.y=(int)y-box.h/2;
    if (!oso_hud_reserve(&oso_text_layout,&box)) return 0;
    drawn=oso_native_line(hud,text,length,size,slot ? 1 : 3,
                          box.x+(box.w-w)*.5f,(float)box.y+2,&w,&h);
    if (!drawn) return 0;
#ifdef _WIN32
    if (bar) {
        typedef int (__cdecl *Bar)(const char *,float,float,float,int,int,int);
        HMODULE gl=GetModuleHandleA("GliGL3vf.dll");
        Bar submit=gl ? (Bar)GetProcAddress(gl,"oso_hud_entry") : NULL;
        if (submit) submit(NULL,(box.x+box.w*.5f)/hud->dwWidth,
                           (float)(box.y+h+4+bar/2)/hud->dwHeight,
                           cell/hud->dwHeight,slot,health,limit);
    }
#endif
    if (oso_text_log) {
        fprintf(oso_text_log,"HUD %lu %d %d %d %d %d %d %d %.*s\n",oso_text_frame,
                slot,health,limit,box.x,box.y,box.w,box.h,length,text);
        fflush(oso_text_log);
    }
    return drawn;
}

/* Preserve the selected local language, approved page and line breaks.
 * Measure all lines before drawing to avoid a partially rendered page. */
static int oso_native_guide(char lines[3][32],float bottom)
{
    GLD_tdstViewportAttributes *hud=&g_stEngineStructure.stFixViewportAttr;
    int rows=*lines[2] ? 3 : 2,size,i,width[3],height=0;
    float top,step;
    /* Learn_10: a bare final ':' has no TFMT glyph (slot 26).
     * /E1: was already consumed. Edit only this draw's parsed rows. */
    char *last=lines[rows-1];
    size_t n=strlen(last);
    if (n && last[n-1]==':') last[n-1]=0;
    for (size=15;size>=7;--size) {
        for (i=0;i<rows;++i) {
            if (!oso_native_line(hud,lines[i],(int)strlen(lines[i]),size,0,0,0,&width[i],&height))
                return 0;
            if (width[i]>(int)hud->dwWidth*9/10) break;
        }
        if (i==rows) break;
    }
    if (size<7) return 0;
    step=height*1.35f;
    top=hud->dwHeight*bottom-height-step*(rows-1);
    for (i=0;i<rows;++i)
        if (!oso_native_line(hud,lines[i],(int)strlen(lines[i]),size,3,
                             (hud->dwWidth-width[i])*.5f,top+i*step,&width[i],&height)) return 0;
    return 1;
}

#if defined(OSO_B115_GUEST) && defined(_WIN32)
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
/* LESSON1 counts completed pages. M2 formats d1[d34-1] on I11->4,
 * after d34 increments. I4 first calls TextAffiche on a later step.
 * Zero also covers approach; full approval kills both texts before ExecuteAction. */
extern int oso_lesson_caption_live(unsigned long,unsigned);
static unsigned oso_court_caption(void)
{
    static OsoB115Sample first;
    static const unsigned header[]={14,10};
    const OsoLessonSite *site;
    unsigned long episode;
    unsigned guide,pages,released;
    int rows;
    const OsoB115Sample *a=&oso_b115.last;
    unsigned language=GAM_g_ucCurrentLanguage,handle;
    AI_tdstMind *m;
    const char *field,*source;
    FON_tdstLanguage *table;
    char copy[128],lines[3][32];
    OsoHudLayout layout;
    OsoHudRect band;
    if (oso_seat()!=1 || oso_b115.pending || oso_b115.running || oso_b115.finished ||
        !(site=oso_lesson_site(g_stEngineStructure.szLevelName,a->guide)) ||
        site!=oso_lesson_site(oso_level(),a->guide) ||
        !a->pages || a->pages>=site->pages || a->released || !a->visit || a->episode<a->visit ||
        a->episode>a->tick || a->tick!=oso_snapshot_tick() || a->visit!=oso_scene_visit() ||
        !a->epoch || a->epoch!=oso_snapshot_epoch() || !a->scope || a->scope!=oso_lesson_scope(NULL) ||
        !a->lease || a->lease!=oso_lesson_local_lease(a->epoch) ||
        g_stEngineStructure.eEngineMode!=E_EM_ModePlaying || g_stEngineStructure.xDemoMode ||
        g_stEngineStructure.g_hNextMainActor || GAM_g_bEngineFrozen || GAM_g_bInGameMenu ||
        oso_team_wipe() || oso_encounter_held() || !oso_lesson_caption_live(a->episode,a->pages) ||
        !oso_lesson_snapshot(&episode,&guide,&pages,&released) || released ||
        episode!=a->episode || guide!=a->guide || pages!=a->pages) return 0;
    /* A repeated render of the first observation cannot prove a redraw.
     * The old sample only delays display; it never supplies its content. */
    if (first.guide!=a->guide || first.scope!=a->scope || first.visit!=a->visit || first.epoch!=a->epoch ||
        first.lease!=a->lease || first.episode!=a->episode || first.pages!=a->pages ||
        first.tick>=a->tick) {
        first=*a;
        return 0;
    }
    /* Yield even to a partial typewriter, a different prompt or an
     * unbound script. TFMT allocation starts before the first glyph. */
    for (unsigned i=0;i<MAX_TEXTAFFICHE;++i)
        if (!g_bFreeTextAfficheBlocs[i] || gp_SuperObjPersoGenerated[i]) return 0;
    m=oso_key_mind(oso_ly_find(site->id,site->family,site->model,site->name));
    if (!m || oso_barrel_rule(m->p_stIntelligence)!=2 || oso_barrel_rule(m->p_stReflex)!=4 ||
        !oso_b115_schema(m,1) || !(field=oso_poloc_field(m,1,eDsgVarType_TextArray,
            sizeof header+site->pages*sizeof *site->texts)) ||
        field!=m->p_stDsgMem->p_cDsgMemBuffer || memcmp(field,header,sizeof header) ||
        memcmp(field+sizeof header,site->texts,site->pages*sizeof *site->texts) ||
        language>=OSO_CAPTION_LANGUAGES || language>=FON_g_stGeneral.uwNumberOfLanguages ||
        !FON_g_stGeneral.d_sLanguageArray) return 0;
    handle=site->texts[a->pages];
    table=FON_g_stGeneral.d_sLanguageArray+language;
    if (!table->d_pTextsArray || handle>=table->uwNumberOfTexts ||
        handle>=table->uwMaxNumberOfTexts || !(source=table->d_pTextsArray[handle])) return 0;
    /* Translations of 480 and 576 use /l:. Normalize only the bounded copy. */
    for (unsigned i=0;;++i) {
        if (i>=sizeof copy) return 0;
        if (!(copy[i]=source[i])) break;
        if (i && copy[i-1]=='/' && copy[i]=='l' && source[i+1]==':') copy[i]='L';
    }
    rows=oso_guide_lines(copy,lines);
    if ((rows!=2 && !(handle==575 && rows==3)) || language!=GAM_g_ucCurrentLanguage) return 0;
    layout=oso_text_layout;
    band=(OsoHudRect){0,layout.height*2/3,layout.width,layout.height-layout.height*2/3};
    if (!oso_hud_reserve(&layout,&band) || band.y!=layout.height*2/3 ||
        !oso_native_guide(lines,.78f)) return 0;
    oso_text_layout=layout;
    if (getenv("R2_REGRESS_OUT") && getenv("OSO_LESSON_CAPTION_LOG")) {
        FILE *out=fopen(getenv("OSO_LESSON_CAPTION_LOG"),"a");
        if (out) {
            fprintf(out,"LESSONCAP %lu %lu %lu %lu %u %u %u\n",oso_text_frame,a->epoch,
                    a->tick,a->episode,a->pages,language,handle);
            fclose(out);
        }
    }
    return handle;
}
#endif

static void oso_draw_name(int slot)
{
    GLD_tdstViewportAttributes *scene = &g_stEngineStructure.stViewportAttr;
    GLD_tdstViewportAttributes *hud = &g_stEngineStructure.stFixViewportAttr;
    GLI_tdstCamera *cam;
    MTH3D_tdstVector head;
    float camera[4] = {0}, screen[4] = {0};
    const char *name, *trace;
    int length, drawn;
    float x,y,cell,step;
    double px,py,pz;
    if (!oso_labels()) return;
#ifdef OSO_SKI_VIEW_H
    if (oso_ski_local_hold()) return;
#endif
    if (slot==oso_seat() || oso_razor_view_rider(slot) || !(oso_roster() & (1u << (slot-1))) ||
        (oso_dead() & (1u << (slot-1))) || !oso_player_position(slot,&px,&py,&pz)) return;
    name = oso_name(slot);
    if (!name || !*name || !scene->p_vSpecificToXD || !hud->p_vSpecificToXD) return;
    cam = ((GLI_tdstSpecificAttributesFor3D *)scene->p_vSpecificToXD)->p_stCam;
    if (!cam || !scene->dwWidth || !scene->dwHeight || !hud->dwHeight) return;
    head.xX = (float)px; head.xY = (float)py; head.xZ = (float)pz + 2.25f;
    POS_fn_vMulMatrixVertex((MTH3D_tdstVector *)camera, &cam->stMatrix, &head);
    if (!(camera[2] > cam->xNear)) return;
    GLI_xSerialProjection(cam, 1, camera, screen);
    x = screen[0] * hud->dwWidth / scene->dwWidth;
    y = screen[1] * hud->dwHeight / scene->dwHeight;
    if (!(x > 0 && y > 0 && x < hud->dwWidth && y < hud->dwHeight)) return;
    for (length = 0; length < 15 && name[length]; ++length) {}
    cell = hud->dwHeight * 0.035f;
    step = cell * 0.72f;
    y -= cell * 2.45f;
    if (y < cell * 0.5f) y = cell * 0.5f;
    if (x < step * length * 0.5f) x = step * length * 0.5f;
    if (x > hud->dwWidth - step * length * 0.5f) x = hud->dwWidth - step * length * 0.5f;
    drawn = oso_line(name,length,x,y,cell,slot);
    trace = getenv("OSO_LABEL_TRACE");
    if (trace && *trace) {
        FILE *out = fopen(trace,"a");
        if (out) {
            fprintf(out,"LABEL %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d\n",
                    slot,px,py,pz,screen[0],screen[1],x,y,drawn);
            fclose(out);
        }
    }
}

static void oso_draw_timer(int local)
{
    GLD_tdstViewportAttributes *hud = &g_stEngineStructure.stFixViewportAttr;
    char text[24];
    int dead = oso_dead(), seconds, drawn;
    float x, y, cell;
    const char *trace;
    int player = local;
    dead &= (int)oso_roster();
    if (!dead) return;
    if (!(dead & (1 << (local-1)))) {
        for (player=1;player<=4;++player) if (dead & (1 << (player-1))) break;
    }
    seconds = oso_timer();
    if (oso_encounter_held()) {
        strcpy(text,"WAITING FOR TEAMMATE");
        seconds = 0;
    } else if (oso_team_wipe()) {
        strcpy(text,"TEAM WIPE");
        seconds = 0;
    } else if (seconds >= 1 && seconds <= 10) {
        sprintf(text, "P%d RESPAWN %d", player, seconds);
    } else if (seconds == 0) {
        sprintf(text, "P%d SPECTATING", player);
    } else return;
    /* The host owns the clock. Do not extrapolate or respawn from client time. */
    x = hud->dwWidth * 0.5f;
    y = hud->dwHeight * 0.13f;
    cell = hud->dwHeight * (oso_team_wipe() ? 0.052f : 0.044f);
    drawn = oso_line(text,(int)strlen(text),x,y,cell,0);
    trace = getenv("OSO_TIMER_TRACE");
    if (trace && *trace) {
        FILE *out = fopen(trace,"a");
        if (out) {
            fprintf(out,"TIMER %d %d %d %.3f %.3f %d %s\n",local,dead,seconds,x,y,drawn,text);
            fclose(out);
        }
    }
}

/* Resolve the current page locally on every draw. Do not retain a pointer
 * across a map reload, transmit text or put strings in regression logs. */
static void oso_draw_guide(int local)
{
#ifdef _WIN32
    unsigned long token=oso_scene_id();
    unsigned handle=oso_guide_handle(token), language=GAM_g_ucCurrentLanguage;
    char lines[3][32];
    int drawn=0;
    if (!handle || !oso_scene_active() || oso_team_wipe() || oso_link_stalled() ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        _stricmp(oso_level(),"Learn_10")) return;
    if (language<OSO_CAPTION_LANGUAGES &&
        language<FON_g_stGeneral.uwNumberOfLanguages && FON_g_stGeneral.d_sLanguageArray) {
        FON_tdstLanguage *table=FON_g_stGeneral.d_sLanguageArray+language;
        if (table->d_pTextsArray && handle<table->uwNumberOfTexts &&
            handle<table->uwMaxNumberOfTexts &&
            oso_guide_lines(table->d_pTextsArray[handle],lines)) {
            if (token==oso_scene_id() && language==GAM_g_ucCurrentLanguage) {
                int native=oso_caption_native(token);
                /* The local typewriter may advance before the advertised page.
                 * Never acknowledge a page that this viewer did not submit. */
                if (native<0) return;
                drawn=native || oso_native_guide(lines,.915f);
            }
        }
    }
    if (getenv("R2_REGRESS_OUT") && getenv("OSO_CAPTION_LOG")) {
        FILE *trace=fopen(getenv("OSO_CAPTION_LOG"),"a");
        if (trace) {
            fprintf(trace,"CAPTION %lu %d %lu %u %u %d\n",oso_snapshot_tick(),local,
                    token,language,handle,drawn);
            fclose(trace);
        }
    }
#endif
}

/* Start the two-second hint on successful submission after a scene, press or vote.
 * Neither a roster update nor a brief loss of feedback restarts the hint. */
extern unsigned long oso_scene_visit(void);
extern unsigned long oso_vote_session(void);
static unsigned long oso_hint_session,oso_hint_visit,oso_hint_token;
static unsigned long long oso_hint_start;
extern unsigned long oso_vote_activity(void);
static unsigned long oso_hint_activity;
static int oso_hint_locked;

static const char *oso_hint_button(void)
{
#ifdef OSO_WGL_GAMEPAD
    extern const char *oso_vote_button(void);
    return oso_vote_button();
#else
    return "ENTER";
#endif
}

static void oso_draw_vote(int local)
{
    GLD_tdstViewportAttributes *hud=&g_stEngineStructure.stFixViewportAttr;
    unsigned members,accepted,i,yes=0,total=0;
    unsigned long visit=oso_scene_visit(),token=oso_scene_id();
    unsigned long session=oso_vote_session(),activity=oso_vote_activity();
    int locked;
    int fresh=session!=oso_hint_session || visit!=oso_hint_visit || token!=oso_hint_token;
    unsigned long long now;
    char hint[24];
    char title[48],line[48];
    unsigned page=!_stricmp(g_stEngineStructure.szLevelName,"Learn_10") ?
                  oso_page_number(oso_scene_id()) : 0;
    if (!_stricmp(g_stEngineStructure.szLevelName,"Vulca_20")) {
        extern unsigned oso_jano_status(unsigned *);
        unsigned driver=0,row=oso_jano_status(&driver);
        if (row && !oso_encounter_held()) {
            if (driver) snprintf(title,sizeof title,"P%u   UP DOWN   SPACE TO CONFIRM",driver);
            else strcpy(title,"WAITING FOR PLAYER");
            strcpy(line,row==12 ? "I WANT THE TREASURE" : "NO TREASURE FOR ME");
            oso_line(title,(int)strlen(title),hud->dwWidth*.5f,hud->dwHeight*.09f,hud->dwHeight*.032f,0);
            oso_line(line,(int)strlen(line),hud->dwWidth*.5f,hud->dwHeight*.14f,hud->dwHeight*.038f,0);
            return;
        }
    }
    if (!oso_scene_votes(&members,&accepted) || oso_party_paused() || oso_encounter_held()) return;
#ifdef _WIN32
    now=GetTickCount64();
#else
    now=(unsigned long long)oso_snapshot_tick()*1000/60;
#endif
    if (activity!=oso_hint_activity) fresh=1;
    for (i=1;i<=8;i<<=1) {
        if (members&i) ++total;
        if (accepted&i) ++yes;
    }
    if (page) snprintf(title,sizeof title,"PAGE %u",page);
    {
        const char *action=page ? title : oso_scene_vote_title();
        locked=!action;
        if (action && !*action) return;
        if (oso_hint_locked && action && strcmp(action,"SCENE")) fresh=1;
        if (!fresh && now-oso_hint_start>=2000) return;
        if (!action) strcpy(line,"CANNOT SKIP");
        else {
            if (accepted&(1u<<(local-1))) strcpy(hint,"VOTED");
            else snprintf(hint,sizeof hint,"%s TO VOTE",oso_hint_button());
            /* Keep the existing compact vote wording. */
            snprintf(line,sizeof line,strlen(action)+strlen(hint)>21 ?
                     "%s %s %u OF %u" : "%s  %s  %u OF %u",action,hint,yes,total);
        }
    }
    if (!oso_line(line,(int)strlen(line),hud->dwWidth*.5f,hud->dwHeight*.09f,hud->dwHeight*.032f,0))
        return;
    if (fresh) {
        oso_hint_session=session;
        oso_hint_visit=visit;
        oso_hint_token=token;
        oso_hint_start=now;
        oso_hint_activity=activity;
    }
    oso_hint_locked=locked;
    if (!locked && (accepted & ~(1u<<(local-1)))) {
        char voters[24]="";
        for (i=0;i<4;i++) if (accepted & (1u<<i)) {
            size_t pos=strlen(voters);
            snprintf(voters+pos,sizeof voters-pos,"%sP%u",pos ? " " : "",i+1);
        }
        strcat(voters," VOTED");
        oso_line(voters,(int)strlen(voters),hud->dwWidth*.5f,hud->dwHeight*.14f,hud->dwHeight*.028f,0);
    }
    if (getenv("R2_REGRESS_OUT") && getenv("OSO_VOTE_LOG")) {
        FILE *trace=fopen(getenv("OSO_VOTE_LOG"),"a");
        if (trace) {
            fprintf(trace,"PROMPT %lu %d %lu %u %u %u\n",oso_snapshot_tick(),local,
                    oso_scene_id(),members,accepted,page);
            fclose(trace);
        }
    }
}

static void oso_draw_label(void)
{
    int slot = oso_seat();
    int stalled = oso_link_stalled();
    const char *level = g_stEngineStructure.szLevelName;
    int i, row=0;
    GLD_tdstViewportAttributes *hud = &g_stEngineStructure.stFixViewportAttr;
#if defined(OSO_CONTACT_GUEST) && defined(RAYMAN2_ADVANCED_SETTINGS)
    if (!slot && !_stricmp(level,"Menu") && hud->p_vSpecificToXD &&
        hud->dwWidth && hud->dwHeight && oso_version_return_notice()) {
        const char *why="YOU AND THE HOST HAVE DIFFERENT MOD VERSIONS";
        const char *fix="UPDATE BOTH GAMES TO THE SAME VERSION";
        oso_text_begin((int)hud->dwWidth,(int)hud->dwHeight);
        /* Offline Menu: the gameplay gauges are absent. Reserving them
         * pushes the first line into the stock New Game option. */
        oso_text_layout.count=0;
        oso_line(why,(int)strlen(why),hud->dwWidth*.5f,hud->dwHeight*.045f,hud->dwHeight*.035f,0);
        oso_line(fix,(int)strlen(fix),hud->dwWidth*.5f,hud->dwHeight*.098f,hud->dwHeight*.030f,0);
        return;
    }
#endif
    if (GAM_g_bInGameMenu || fn_bIsEngineInPause() ||
        !level[0] || !_stricmp(level,"Menu") ||
        !hud->p_vSpecificToXD || !hud->dwHeight || !hud->dwWidth) return;
    int require_snapshot=!oso_reconnecting() && !stalled;
#ifdef OSO_CONTACT_GUEST
    int finale=oso_completed() && slot>=1 && slot<=4;
    if (finale) require_snapshot=0;
#endif
    if (require_snapshot && (slot<1 || slot>4 || !oso_snapshot_tick() ||
        _stricmp(level,oso_level()) || !(oso_roster() & (1u<<(slot-1))))) return;
#ifdef _WIN32
    {
        typedef void (__cdecl *BeginHud)(void);
        HMODULE gl = GetModuleHandleA("GliGL3vf.dll");
        BeginHud begin = gl ? (BeginHud)GetProcAddress(gl,"oso_hud_begin") : NULL;
        if (begin) begin();
    }
#endif
    oso_text_begin((int)hud->dwWidth,(int)hud->dwHeight);
#ifdef OSO_CONTACT_GUEST
    if (finale) {
        oso_line("CAMPAIGN COMPLETE",17,hud->dwWidth*0.5f,hud->dwHeight*0.2f,hud->dwHeight*0.046f,0);
        return;
    }
#endif
    if (oso_reconnecting()) {
        const char *notice=oso_recovery_notice();
        oso_line(notice,(int)strlen(notice),hud->dwWidth*.5f,hud->dwHeight*.13f,hud->dwHeight*.034f,0);
        return;
    }
    if (stalled) {
        oso_line("WAITING FOR HOST",16,hud->dwWidth*.5f,hud->dwHeight*.15f,hud->dwHeight*.033f,0);
        if (!oso_snapshot_tick() || _stricmp(level,oso_level()) ||
            !(oso_roster() & (1u<<(slot-1)))) return;
    }
    /* Observe the camera during the shared interval too. */
    (void)oso_local_presentation();
    if (oso_scene_active()) {
        oso_draw_vote(slot);
        oso_draw_guide(slot);
        return;
    }
#if defined(OSO_B115_GUEST) && defined(_WIN32)
    if (slot==1 && !stalled) (void)oso_court_caption();
#endif
    oso_draw_timer(slot);
    if (oso_completed())
        oso_line("CAMPAIGN COMPLETE",17,hud->dwWidth*0.5f,hud->dwHeight*0.2f,hud->dwHeight*0.046f,0);
    else if (!stalled && oso_just_saved())
        oso_line("CHECKPOINT SAVED",16,hud->dwWidth*.5f,hud->dwHeight*.09f,hud->dwHeight*.032f,0);
    else if (!stalled && oso_controls_delayed())
        oso_line("INPUT DELAY - WAIT",18,hud->dwWidth*.5f,hud->dwHeight*.09f,hud->dwHeight*.032f,0);
    {
        char air[24];
        int length=oso_air_hud(air);
        if (length>0)
            oso_line(air,length,hud->dwWidth*.18f,hud->dwHeight*.25f,hud->dwHeight*.035f,0);
    }
    /* Join notices use the HUD independently of nameplate preferences. */
    for (i=1;i<=4;++i) {
        const char *line=oso_join_notice(i);
        if (line) {
            float cell=hud->dwHeight*0.032f;
            int len=(int)strlen(line);
            float x=hud->dwWidth*0.96f - cell*0.36f*len;
            oso_line(line,len,x,hud->dwHeight*(0.23f+0.048f*row),cell,0);
            ++row;
        }
    }
    for (i=1;i<=4;++i) {
        if (i!=slot && !oso_local_presentation()) oso_draw_name(i);
    }
}

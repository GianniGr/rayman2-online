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

extern POS_tdstCompletePosition *g_p_stCurrentInCamCoordsMatrix;

/* TextFrmt.c uses table zero of the HUD text family, indexed by uppercase
   ASCII minus space. Resolve its current level allocation on every draw. */
static tdstObjectsTablesList *oso_label_table(void)
{
    tdstFamily *f;
    for (f = g_stEngineStructure.hFamilyList.hFirstElementDyn; f; f = f->hNextBrotherDyn) {
        if (f->otObjectFamilyType == 7) {
            tdstObjectsTablesList *t = fn_hGetObjectsTableOfFamilyByIndex(f, 0);
            if (t && t->d_stObjectsTable && t->wNumberOfElement > 63) return t;
        }
    }
    return NULL;
}

static GEO_tdstGeometricObject *oso_glyph(tdstObjectsTablesList *table, unsigned char c)
{
    tdstObjectsTableElement *e;
    GEO_tdstVisualSet *s;
    GEO_tdstGeometricObject *g;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
        return NULL;
    e = &table->d_stObjectsTable[c - ' '];
    if (e->wTypeOfTarget != C_wTdO_PhysicalObject || !e->h_Target) return NULL;
    s = PO_fn_hGetVisualSet(e->h_Target);
    if (!s || !s->xNbLodDefinitions || !s->d_p_stLodDefinitions) return NULL;
    g = s->d_p_stLodDefinitions[0];
    return g && g->xNbPoints == 4 && g->xNbElements == 1 ? g : NULL;
}

/* Shared bitmap-glyph submission for a screen-space line. The caller supplies
   HUD pixel coordinates. Text can never invoke engine formatting commands. */
static int oso_line(const char *text, int length, float x, float y, float cell, int slot)
{
    GLD_tdstViewportAttributes *hud = &g_stEngineStructure.stFixViewportAttr;
    GLI_tdstCamera *fix;
    MTH3D_tdstVector center;
    MTH3D_tdstVector right = {-1,0,0}, forward = {0,0,1}, up = {0,1,0};
    POS_tdstCompletePosition mat, inv, model, *old_model, *old_cam, *old_current;
    tdstObjectsTablesList *font;
    int i, drawn = 0;
    float step = cell * 0.72f, depth, fx, fy, alpha;
    if (!hud->p_vSpecificToXD || !hud->dwHeight || !hud->dwWidth) return 0;
#ifdef _WIN32
    {
        typedef int (__cdecl *DrawLabel)(const char *, float, float, float, int, int, int);
        HMODULE gl = GetModuleHandleA("GliGL3vf.dll");
        DrawLabel draw = gl ? (DrawLabel)GetProcAddress(gl,"oso_hud_entry") : NULL;
        if (draw) {
            int limit = 0, health = slot ? oso_health(slot,&limit) : -1;
            return draw(text, x / hud->dwWidth, y / hud->dwHeight, cell / hud->dwHeight,
                        slot, health, limit) ? length : 0;
        }
    }
#endif
    fix = ((GLI_tdstSpecificAttributesFor3D *)hud->p_vSpecificToXD)->p_stCam;
    font = oso_label_table();
    if (!fix || !font) return 0;
    depth = fix->xNear + 0.3f;
    fx = fix->stScale.xX * fix->xScreen / depth;
    fy = fix->stScale.xY * fix->xScreen / depth;
    if (!(fx < 0 && fy < 0)) return 0;
    old_model = GLI_g_p_stCurrentMatrix;
    old_cam = g_p_stCurrentInCamCoordsMatrix;
    old_current = GLI_BIG_GLOBALS->gs_st_CurrentMatrix;
    alpha = GLI_vGetGlobalAlpha();
    GLI_vSetGlobalAlpha(1.0f);
    POS_fn_vInvertMatrix(&inv, &fix->stMatrix);
    POS_fn_vSetIdentityMatrix(&mat);
    POS_fn_vSetRotationMatrix(&mat,&right,&forward,&up);
    POS_fn_vSetZoomMatrix(&mat, -cell / (0.401928f * fy));
    for (i = 0; i < length; ++i) {
        GEO_tdstGeometricObject *g = oso_glyph(font, (unsigned char)text[i]);
        if (!g) continue;
        center.xX = (x + (i-(length-1)*0.5f)*step - fix->stTrans.xX) / fx;
        center.xY = (y - fix->stTrans.xY) / fy;
        center.xZ = depth;
        POS_fn_vSetTranslationVector(&mat, &center);
        POS_fn_vMulMatrixMatrix(&model, &inv, &mat);
        GLI_g_p_stCurrentMatrix = &model;
        g_p_stCurrentInCamCoordsMatrix = &mat;
        GLI_xSetRLIForNextObjectToDraw(NULL, NULL);
        GLI_xSendObjectToViewportWithLights(hud, g, GLI_C_lAllIsEnable & ~GLI_C_lIsTestingBackface);
        ++drawn;
    }
    GLI_g_p_stCurrentMatrix = old_model;
    g_p_stCurrentInCamCoordsMatrix = old_cam;
    GLI_BIG_GLOBALS->gs_st_CurrentMatrix = old_current;
    GLI_vSetGlobalAlpha(alpha);
    return drawn;
}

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
    typedef int (__cdecl *DrawGuide)(const char *,const char *);
    typedef int (__cdecl *DrawGuide3)(const char *,const char *,const char *);
    unsigned long token=oso_scene_id();
    unsigned handle=oso_guide_handle(token), language=GAM_g_ucCurrentLanguage;
    char lines[3][32];
    int drawn=0;
    if (!handle || !oso_scene_active() || oso_team_wipe() || oso_link_stalled() ||
        _stricmp(g_stEngineStructure.szLevelName,"Learn_10") ||
        _stricmp(oso_level(),"Learn_10")) return;
    if (language<FON_g_stGeneral.uwNumberOfLanguages && FON_g_stGeneral.d_sLanguageArray) {
        FON_tdstLanguage *table=FON_g_stGeneral.d_sLanguageArray+language;
        if (table->d_pTextsArray && handle<table->uwNumberOfTexts &&
            handle<table->uwMaxNumberOfTexts &&
            oso_guide_lines(table->d_pTextsArray[handle],lines)) {
            HMODULE gl=GetModuleHandleA("GliGL3vf.dll");
            if (gl && token==oso_scene_id()) {
                if (*lines[2]) {
                    DrawGuide3 draw=(DrawGuide3)GetProcAddress(gl,"oso_hud_guide3");
                    if (draw) drawn=draw(lines[0],lines[1],lines[2]);
                } else {
                    DrawGuide draw=(DrawGuide)GetProcAddress(gl,"oso_hud_guide");
                    if (draw) drawn=draw(lines[0],lines[1]);
                }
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

/* One wall-clock window per vote. Only start after successful submission.
 * Neither a roster update nor a brief loss of feedback restarts the hint. */
extern unsigned long oso_scene_visit(void);
extern unsigned long oso_vote_session(void);
static unsigned long oso_hint_session,oso_hint_visit,oso_hint_token;
static unsigned long long oso_hint_start;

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
    unsigned long session=oso_vote_session();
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
    if (!fresh && now-oso_hint_start>=2000) return;
    for (i=1;i<=8;i<<=1) {
        if (members&i) ++total;
        if (accepted&i) ++yes;
    }
    if (page) snprintf(title,sizeof title,"PAGE %u",page);
    {
        const char *action=page ? title : oso_scene_vote_title();
        if (!action) strcpy(line,"CANNOT SKIP");
        else if (!*action) return;
        else {
            if (accepted&(1u<<(local-1))) strcpy(hint,"VOTED");
            else snprintf(hint,sizeof hint,"%s TO VOTE",oso_hint_button());
            /* The WGL HUD cache accepts up to 31 characters. */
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
    if (GAM_g_bInGameMenu || fn_bIsEngineInPause() ||
        !level[0] || !_stricmp(level,"Menu") ||
        !hud->p_vSpecificToXD || !hud->dwHeight || !hud->dwWidth) return;
    if (!oso_reconnecting() && !stalled && (slot<1 || slot>4 || !oso_snapshot_tick() ||
        _stricmp(level,oso_level()) || !(oso_roster() & (1u<<(slot-1))))) return;
#ifdef _WIN32
    {
        typedef void (__cdecl *BeginHud)(void);
        HMODULE gl = GetModuleHandleA("GliGL3vf.dll");
        BeginHud begin = gl ? (BeginHud)GetProcAddress(gl,"oso_hud_begin") : NULL;
        if (begin) begin();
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
    if (oso_scene_active()) {
        oso_draw_vote(slot);
        oso_draw_guide(slot);
        return;
    }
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
        if (i!=slot) oso_draw_name(i);
    }
}

"""Final native splices for the Learn_10 guide. Run after the ordinary installers."""
from hashlib import sha256
from pathlib import Path

PINS = {'AI/Procedur.c': '0cf48ffb44caea9b564f32be284ac113876003ad361df27205644e6ae2583e9f', 'GAM/GameEng.c': 'f1f26a9404c6246f3c5ef2471aa0f5bdbe3dc4ce3fc4d8861600e6f4ec031815', 'HIE/HieDraw.c': '06620ac58294499c37d139a187aa3e1e3d9f64a6e87bb772cedfdb715348adf8', 'SCT/Sectdraw.c': 'e03289817437d62b95bd1ac3e7515b57251151a6c8087365b7479f45a599366f'}
EDITS = (
    ('AI/Procedur.c', br'''    HIE_fn_SO_vSetFlags((HIE_tdstSuperObject *)hSPO, ulFlags);''', br'''    HIE_fn_SO_vSetFlags((HIE_tdstSuperObject *)hSPO, ulFlags);
#ifdef OSO_GUIDE_FIRST_SUBMIT
    if (ulMask==HIE_C_Flag_ulHidden) {
        /* A generic SPO write cannot belong to this takeover. */
        extern void p427_spo(void *,void *,void *,unsigned long,long);
        p427_spo(NULL,hSPO,NULL,0,0);
    }
#endif'''),
    ('AI/Procedur.c', br'''    ulMask  = 1 << lFlag;''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
    unsigned long p427_before=ulFlags;
#endif
    ulMask  = 1 << lFlag;'''),
    ('AI/Procedur.c', br'''    HIE_fn_SO_vSetFlags(hNewSuperObjPerso, ulFlags);''', br'''    HIE_fn_SO_vSetFlags(hNewSuperObjPerso, ulFlags);
#ifdef OSO_GUIDE_FIRST_SUBMIT
    if (ulMask==HIE_C_Flag_ulHidden) {
        extern void p427_spo(void *,void *,void *,unsigned long,long);
        p427_spo(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,p427_before,lSet);
    }
#endif'''),
    ('GAM/GameEng.c', br'''#include "../oso_guide_watch.h"''', br'''#include "../oso_guide_watch.h"
#ifdef OSO_GUIDE_FIRST_SUBMIT
/* GameEng.c, after oso_guide_watch.h. Guest-only evidence of a resolved
 * #80 hide. No saved address is dereferenced on a later step. */
enum { P453_NONE, P453_HIDDEN, P453_SHOWN, P453_RENEWED };
typedef struct {
    /* P453 state follows the same lifetime as the owned hide. */
    uintptr_t world,hero,controller,walker;
    uint64_t lease;
    unsigned long epoch,visit,tick,frame;
    int opening;
} P427Hide;
static P427Hide p427_hide;
static void *p427_sector,*p427_ray,*p427_walk;

static int p427_live(HIE_tdstSuperObject *hero)
{
    int maximum;
    MS_tdxHandleToStandardGame st;
    unsigned long t=oso_snapshot_tick();
    return oso_seat()==2 && oso_snapshot_epoch() && oso_scene_visit() &&
        t>=oso_scene_visit() && oso_scene_current(t) && !oso_scene_active() &&
        oso_world_line() && !oso_party_paused() && !oso_reconnecting() &&
        !oso_link_stalled() && !oso_encounter_held() && !oso_team_wipe() &&
        !(oso_dead()&2) && oso_health(2,&maximum)>0 &&
        !GAM_g_bInGameMenu && !GAM_g_bEngineFrozen &&
        g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
        oso_level() && !_stricmp(oso_level(),"Learn_10") &&
        !_stricmp(g_stEngineStructure.szLevelName,"Learn_10") &&
        !g_stEngineStructure.g_hNextMainActor && hero && hero==GAM_g_hMainCharacterSO &&
        hero==oso_player_actor(2) && oso_actor_generation(2) &&
        hero->hFatherDyn==gp_stDynamicWorld && hero->hGlobalMatrix &&
        (st=oso_std(hero)) && st->h_SuperObject==hero && !st->otObjectPersonalType &&
        !st->otObjectFamilyType && !st->otObjectModelType &&
        (st->ucMiscFlags&(GAM_C_Active|GAM_C_Always|GAM_C_DesactivateAtAll))==GAM_C_Active &&
        (st->ulCustomBits&GAM_C_CustBitNoAI) && HIE_fn_SO_bIsHidden(hero);
}

/* after is the interpreter cursor after both literal arguments. The
 * opening transition must own the bit. A repeated set cannot acquire it. */
void p427_spo(void *caller,void *target,void *after,unsigned long before,long set)
{
    HIE_tdstSuperObject *hero=target,*walker;
    OsoGwActor c={0},w={0};
    AI_tdstNodeInterpret *a,*b;
    P427Hide old=p427_hide;
    unsigned long frame=g_stEngineStructure.stEngineTimer.ulTrameNumber;
    int show=target!=GAM_g_hMainCharacterSO;
    if (show) {
        if (!old.opening || (uintptr_t)target!=old.walker) return;
        p427_hide.opening=P453_NONE;
        if (!caller || old.opening!=P453_HIDDEN) return;
        hero=GAM_g_hMainCharacterSO;
    } else p427_hide=(P427Hide){0};
    if (set!=(show ? 0 : 1) || !p427_live(hero) ||
        caller!=oso_ly_find(80,3,41,"JCP_YAM_GenPoloc_I1") ||
        !oso_gw_actor(&c,caller,3,41,6,6,48) || c.ai!=g_p_stIntelligence ||
        g_ucIsInMacro || ucIsInSchedule ||
        !(walker=oso_ly_find(82,0,42,"JCP_ARG_Rayseau_I1")) ||
        !oso_gw_actor(&w,walker,0,42,14,17,86) ||
        c.table[3].ucNbRules!=1 || !c.table[3].p_stRules ||
        !(a=c.table[3].p_stRules[0].p_stNodeInterpret) || !oso_gw_tree(a,54) ||
        c.table[5].ucNbRules!=2 || !c.table[5].p_stRules ||
        !(b=c.table[5].p_stRules[1].p_stNodeInterpret) || !oso_gw_tree(b,69) ||
        !oso_gw_operand(a+5,3,E_ti_Constant,840) ||
        !oso_gw_flag(a+32,2,HIE_fn_hGetSuperObjectObject(hero),eProc_ActChangeSpoFlag,1,1) ||
        !oso_gw_flag(a+42,2,w.obj,eProc_ActChangeSpoFlag,1,0) ||
        !oso_gw_change(a+52,2,c.table+5) ||
        !oso_gw_flag(b,1,HIE_fn_hGetSuperObjectObject(hero),eProc_ActChangeSpoFlag,1,1) ||
        !oso_gw_link(b+8,w.obj) || !oso_gw_link(b+17,w.obj) ||
        b[18].eType!=E_ti_ComportRef || b[18].uParam.pComport!=w.table+8 ||
        !oso_gw_flag(b+38,2,HIE_fn_hGetSuperObjectObject(hero),eProc_ActChangeSpoFlag,1,0))
        return;
    if (show) {
        if (old.frame==frame && old.tick==oso_snapshot_tick() &&
            old.controller==(uintptr_t)caller && old.hero==(uintptr_t)hero && walker==target &&
            oso_gw_state(&c)==4 && g_ucNRule==1 && after==a+47 &&
            (before&HIE_C_Flag_ulHidden) && !HIE_fn_SO_bIsHidden(walker))
            p427_hide.opening=P453_SHOWN;
        return;
    }
    if (oso_gw_state(&c)==4 && g_ucNRule==1 && after==a+37 && !(before&HIE_C_Flag_ulHidden)) {
        p427_hide=(P427Hide){(uintptr_t)gp_stDynamicWorld,(uintptr_t)hero,(uintptr_t)caller,
            (uintptr_t)walker,oso_actor_generation(2),oso_snapshot_epoch(),oso_scene_visit(),
            oso_snapshot_tick(),frame,P453_HIDDEN};
    } else if (oso_gw_state(&c)==6 && g_ucNRule==2 && after==b+5 &&
               (before&HIE_C_Flag_ulHidden) && old.lease==oso_actor_generation(2) &&
               old.epoch==oso_snapshot_epoch() && old.visit==oso_scene_visit() &&
               old.tick<=oso_snapshot_tick() && (old.frame==frame || old.frame+1ul==frame) &&
               old.world==(uintptr_t)gp_stDynamicWorld && old.hero==(uintptr_t)hero &&
               old.controller==(uintptr_t)caller && old.walker==(uintptr_t)walker) {
        p427_hide=old;
        p427_hide.opening=old.opening==P453_SHOWN && old.frame==frame &&
            old.tick==oso_snapshot_tick() ? P453_RENEWED : P453_NONE;
        p427_hide.tick=oso_snapshot_tick();
        p427_hide.frame=frame;
    }
}

/* Only the local takeover step may precede the host's first displayed
 * #82 sample. This is presentation evidence; never publish it to P405. */
static int p453_opening(unsigned long t,HIE_tdstSuperObject *walker)
{
    static OsoEntity rows[OSO_ENTITY_CAP];
    const OsoEntity *g=NULL,*w=NULL;
    unsigned long stamp;
    long hp[2],n,partial,i;
    float p1[3];
    double x,y,z;
    if (p427_hide.opening!=P453_RENEWED || oso_walk79.tick || oso_walk79.handed ||
        oso_scene_id() || oso_receipt_rule(walker,0,14)!=4 ||
        (oso_dead()&1) || !oso_position(1,p1) ||
        !oso_decode_world(oso_world_line(),rows,hp,&stamp,&n,&partial) ||
        stamp!=t || partial) return 0;
    for (i=0;i<n;++i) {
        if (rows[i].pose_site) return 0;
        if (rows[i].id==79) g=rows+i;
        if (rows[i].id==82) w=rows+i;
    }
    if (!g || strcmp(g->family,"murfy") || strcmp(g->model,"SDZ_MurfyAOJ") ||
        g->flags!=78 || g->hp!=3 || g->maximum!=3 || g->interaction || g->cast_pose ||
        !w || strcmp(w->family,"rayman") || strcmp(w->model,"ARG_Rayseau") ||
        w->flags!=14 || w->hp || w->maximum || w->interaction || w->cast_pose) return 0;
    /* #80 places host #82 on fixed #1. Allow WORLD decimal rounding. */
    x=w->pos.xX-p1[0]; y=w->pos.xY-p1[1]; z=w->pos.xZ-p1[2];
    return x*x+y*y+z*z<=0.002*0.002;
}


static void p427_end(void)
{
    p427_sector=p427_ray=p427_walk=NULL;
}

static void p427_begin(HIE_tdstSuperObject *camera)
{
    HIE_tdstSuperObject *hero=GAM_g_hMainCharacterSO,*ctrl,*walker,*guide;
    AI_tdstMind *mind;
    MS_tdxHandleToStandardGame st;
    MS_tdxHandleToCineinfo binding;
    const MTH3D_tdstVector *pos;
    float xyz[3];
    void *sector;
    unsigned long t=p427_hide.tick;
    p427_end();
    /* Basic.c increments the native clock between logic and presentation. */
    if (!t || p427_hide.frame+1ul!=g_stEngineStructure.stEngineTimer.ulTrameNumber ||
        t!=oso_snapshot_tick() || !p427_live(hero) ||
        p427_hide.epoch!=oso_snapshot_epoch() || p427_hide.visit!=oso_scene_visit() ||
        p427_hide.world!=(uintptr_t)gp_stDynamicWorld || p427_hide.hero!=(uintptr_t)hero ||
        p427_hide.lease!=oso_actor_generation(2) || oso_view_slot!=2 || oso_view_actors[1]!=hero ||
        oso_cage_view.stamp.tick!=t || oso_cage_view.stamp.epoch!=p427_hide.epoch ||
        oso_cage_view.stamp.seat!=2 || _stricmp(oso_cage_view.level,"Learn_10") ||
        !(oso_cage_view.owned[0]&128u) || oso_walk79.handed ||
        (oso_walk79.tick && (oso_walk79.tick!=t || oso_walk79.seat!=2 ||
         oso_walk79.epoch!=p427_hide.epoch || oso_walk79.visit!=p427_hide.visit)) ||
        !(st=oso_std(camera)) || st->otObjectPersonalType!=1 || st->otObjectFamilyType!=1 ||
        st->otObjectModelType!=1 || oso_receipt_rule(camera,0,0)!=1 ||
        !(binding=M_GetMSHandle(camera,Cineinfo)) || !binding->hCurrent ||
        binding->hCurrent->hSuperObjectTargeted!=hero || !oso_position(2,xyz)) return;
    pos=POS_fn_vGetTranslationVectorReadOnly(hero->hGlobalMatrix);
    if (pos->xX!=xyz[0] || pos->xY!=xyz[1] || pos->xZ!=xyz[2]) return;
    ctrl=oso_ly_find(80,3,41,"JCP_YAM_GenPoloc_I1");
    walker=oso_ly_find(82,0,42,"JCP_ARG_Rayseau_I1");
    guide=oso_ly_find(79,23,32,"JCP_SDZ_MurfyAOJ_I1");
    if (!ctrl || p427_hide.controller!=(uintptr_t)ctrl || oso_receipt_rule(ctrl,0,6)!=6 ||
        !walker || p427_hide.walker!=(uintptr_t)walker || walker->hFatherDyn!=gp_stDynamicWorld ||
        !(st=oso_std(walker)) || !(st->ucMiscFlags&GAM_C_Active) ||
        (st->ulCustomBits&GAM_C_CustBitNoAI) || HIE_fn_SO_bIsHidden(walker) ||
        !oso_receipt_rule(walker,0,14) ||
        !(mind=oso_ly_mind(guide,11,42,675,1,2)) ||
        !oso_ly_value(mind,3,96,eDsgVarType_Integer,0) ||
        !M_GetMSHandle(hero,SectInfo) || !M_GetMSHandle(walker,SectInfo) ||
        !(sector=fn_h_SectInfoGetCurrentSector(M_GetMSHandle(hero,SectInfo))) ||
        sector!=fn_h_SectInfoGetCurrentSector(M_GetMSHandle(walker,SectInfo))) return;
    for (int i=1;i<=4;++i) if (walker==oso_player_actor(i)) return;
    if (!oso_walk79.tick && !p453_opening(t,walker)) return;
    p427_sector=sector;
    p427_ray=hero;
    p427_walk=walker;
}

int p427_pair(void *sector,void **hero,void **walker)
{
    extern ACP_tdxBool bViewingInMirror;
    if (!p427_sector || sector!=p427_sector || bViewingInMirror) return 0;
    *hero=p427_ray;
    *walker=p427_walk;
    return 1;
}

#endif'''),
    ('GAM/GameEng.c', br'''        oso_scene_receipt_begin(hCamera,&stCameraPos);''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
        p427_begin(hCamera);
#endif
        oso_scene_receipt_begin(hCamera,&stCameraPos);'''),
    ('GAM/GameEng.c', br'''        oso_scene_receipt_end();''', br'''        oso_scene_receipt_end();
#ifdef OSO_GUIDE_FIRST_SUBMIT
        p427_end();
#endif'''),
    ('SCT/Sectdraw.c', br'''extern int oso_razor_view_hide(void *);''', br'''extern int oso_razor_view_hide(void *);
#ifdef OSO_GUIDE_FIRST_SUBMIT
extern int p427_pair(void *,void **,void **);
void *p427_reveal,*p427_suppress;
int p427_submitted;
#endif'''),
    ('SCT/Sectdraw.c', br'''	oso_razor_view_send(_p_stVpt,_hSprObjSector,_lDrawMask);''', br'''	oso_razor_view_send(_p_stVpt,_hSprObjSector,_lDrawMask);
#ifdef OSO_GUIDE_FIRST_SUBMIT
    void *p427_h=NULL,*p427_w=NULL;
    int p427_swap=0,p427_done=0;
    if (p427_pair(_hSprObjSector,&p427_h,&p427_w)) {
        unsigned heroes=0,walkers=0;
        LST2_M_DynamicForEachElementOf(&(hSectorObject->stListOfCharacters), hCharacter, xI)
        {
            if (hCharacter->hPointerOfCharacter==p427_h) ++heroes;
            if (hCharacter->hPointerOfCharacter==p427_w) {
                ++walkers;
                p427_swap=!heroes;
            }
        }
        if (heroes!=1 || walkers!=1) { p427_h=p427_w=NULL; p427_swap=0; }
    }
#endif'''),
    ('SCT/Sectdraw.c', br'''		hCharacterSO = hCharacter->hPointerOfCharacter;''', br'''		hCharacterSO = hCharacter->hPointerOfCharacter;
#ifdef OSO_GUIDE_FIRST_SUBMIT
        if (p427_swap) {
            if (hCharacterSO==p427_w) hCharacterSO=p427_h;
            else if (hCharacterSO==p427_h) hCharacterSO=p427_w;
        }
#endif'''),
    ('SCT/Sectdraw.c', br'''			HIE_fn_vSendCharacterToViewport(''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
            if (p427_h) {
                p427_reveal=hCharacterSO==p427_h ? p427_h : NULL;
                p427_suppress=p427_done && hCharacterSO==p427_w ? p427_w : NULL;
                p427_submitted=0;
            }
#endif
			HIE_fn_vSendCharacterToViewport('''),
    ('SCT/Sectdraw.c', br'''				_lCullingResult
				);''', br'''				_lCullingResult
				);
#ifdef OSO_GUIDE_FIRST_SUBMIT
            if (p427_h) {
                if (p427_submitted) p427_done=1;
                p427_reveal=p427_suppress=NULL;
                p427_submitted=0;
            }
#endif'''),
    ('SCT/Sectdraw.c', br'''			if ( ulCustomBits & GAM_C_CustBitActorHasShadow )''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
			if ( (ulCustomBits & GAM_C_CustBitActorHasShadow) && !(p427_done && hCharacterSO==p427_w) )
#else
			if ( ulCustomBits & GAM_C_CustBitActorHasShadow )
#endif'''),
    ('HIE/HieDraw.c', br'''void HIE_fn_vSendCharacterModulesToViewPort(void *hVpt,''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
extern void *p427_reveal,*p427_suppress;
extern int p427_submitted;
#endif
void HIE_fn_vSendCharacterModulesToViewPort(void *hVpt,'''),
    ('HIE/HieDraw.c', br'''        fn_vSendOneModuleToViewPort(hVpt, hSprObj, DrawMask);''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
    {
        fn_vSendOneModuleToViewPort(hVpt, hSprObj, DrawMask);
        if (p427_reveal && HIE_fn_ulGetSuperObjectType(hSprObj)==HIE_C_ulPO)
            p427_submitted=1;
    }
#else
        fn_vSendOneModuleToViewPort(hVpt, hSprObj, DrawMask);
#endif'''),
    ('HIE/HieDraw.c', br'''    if( HIE_fn_SO_bIsHidden(_hSprObj) )''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
    int p427_local=_hSprObj==p427_reveal && HIE_fn_SO_bIsHidden(_hSprObj);
    if( !p427_local && HIE_fn_SO_bIsHidden(_hSprObj) )
#else
    if( HIE_fn_SO_bIsHidden(_hSprObj) )
#endif'''),
    ('HIE/HieDraw.c', br'''    if ( HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ) && (_lCullingResult != GEO_C_lCullingOut) )''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
    if ( HIE_M_MustBeDisplayed(_DrawMask) && (p427_local || !HIE_fn_SO_bIsHidden( _hSprObj )) && (_lCullingResult != GEO_C_lCullingOut) )
#else
    if ( HIE_M_MustBeDisplayed(_DrawMask) && !HIE_fn_SO_bIsHidden( _hSprObj ) && (_lCullingResult != GEO_C_lCullingOut) )
#endif'''),
    ('HIE/HieDraw.c', br'''        ulCustomBit &= ~GAM_C_CustBitOutOfVisibility;
        bDisplayed = TRUE;

        fn_vStandardGameSetUselessCulling(M_GetMSHandle(_hSprObj,StandardGame),TRUE);''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
        if (p427_local) ulCustomBit |= GAM_C_CustBitOutOfVisibility;
        else ulCustomBit &= ~GAM_C_CustBitOutOfVisibility;
        bDisplayed = TRUE;

        fn_vStandardGameSetUselessCulling(M_GetMSHandle(_hSprObj,StandardGame),!p427_local);
#else
        ulCustomBit &= ~GAM_C_CustBitOutOfVisibility;
        bDisplayed = TRUE;

        fn_vStandardGameSetUselessCulling(M_GetMSHandle(_hSprObj,StandardGame),TRUE);
#endif'''),
    ('HIE/HieDraw.c', br'''    if( bDisplayed && (HIE_M_lGetNumberOfChildren(_hSprObj) > 0) )''', br'''#ifdef OSO_GUIDE_FIRST_SUBMIT
    if( bDisplayed && _hSprObj!=p427_suppress && (HIE_M_lGetNumberOfChildren(_hSprObj) > 0) )
#else
    if( bDisplayed && (HIE_M_lGetNumberOfChildren(_hSprObj) > 0) )
#endif'''),
    ('GAM/GameEng.c', br'''#include "../oso_scene_receipt.h"''', br'''#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
#include "../oso_guide_display.inc"
#endif
#include "../oso_scene_receipt.h"'''),
    ('GAM/GameEng.c', br'''        oso_scene_receipt_begin(hCamera,&stCameraPos);''', br'''#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
        oso_guide_display_begin();
#endif
        oso_scene_receipt_begin(hCamera,&stCameraPos);'''),
    ('GAM/GameEng.c', br'''        oso_scene_receipt_end();''', br'''#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
        oso_guide_display_end();
#endif
        oso_scene_receipt_end();'''),
    ('SCT/Sectdraw.c', br'''extern int oso_razor_view_hide(void *);''', br'''#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
extern HIE_tdstSuperObject *oso_guide_display_actor(HIE_tdstSuperObject *,HIE_tdstSuperObject *);
#endif
extern int oso_razor_view_hide(void *);'''),
    ('SCT/Sectdraw.c', br'''		lDrawmaskOfCharacter = HIE_fn_lGetSuperObjectDrawMask(hCharacterSO);''', br'''#ifdef OSO_GUIDE_DISPLAY_TRANSPORT
		hCharacterSO=oso_guide_display_actor(hCharacterSO,_hSprObjSector);
#endif
		lDrawmaskOfCharacter = HIE_fn_lGetSuperObjectDrawMask(hCharacterSO);'''),
)
FIRST_SUBMIT = True
DISPLAY = "oso_guide_display.inc"
HEADER = "oso_guide_display.h"


def project(read, display, guest, reverse=False):
    """Validate all inputs and prepare native replacements before any write."""
    if sha256(display).hexdigest() != "1f60aac5adfc1db7e18a98aa4aaccb74c5ed01695238b66562a33e5176d755e6":
        raise ValueError("Unexpected guide presentation source")
    original = {name: read(name) for name in PINS}
    result = dict(original)
    for name, old, new in (reversed(EDITS) if reverse else EDITS):
        if reverse:
            old, new = new, old
        if result[name].count(old) != 1 or (not reverse and new in result[name]):
            raise ValueError("Ambiguous or existing guide hook: " + name)
        result[name] = result[name].replace(old, new)
    for name, pin in PINS.items():
        if sha256(result[name] if reverse else original[name]).hexdigest() != pin:
            raise ValueError("Unexpected generated input: " + name)

    # Never enable just one half of the adapter. P461 owns the header, both
    # implementations, the lease provider and validation of the accepted WORLD.
    defines = []
    net = read("oso_net.c")
    entities = read("oso_entities.h")
    actors = read("oso_actors.h")
    markers = (net.count(b"void oso_guide_display_put("), net.count(b"int oso_guide_display_get("),
               entities.count(b"int oso_guide_world_valid("), actors.count(b"uint64_t oso_guide_local_lease("))
    header = read(HEADER)
    if header is not None or any(markers):
        if (markers != (1, 1, 1, 1) or not header or sha256(header).hexdigest() != "b452f1ba482b1d10857a6d59f79f14a949b9381945e73ddfacd33f89fe8d1fb6"):
            raise ValueError("Incomplete guide transport")
        defines.append("OSO_GUIDE_DISPLAY_TRANSPORT")
    if FIRST_SUBMIT and guest:
        defines.append("OSO_GUIDE_FIRST_SUBMIT")
    if entities.count(b"oso_guide_display_publish(out,tick,candidates,n);") != 1 or \
            read("oso_scene_receipt.h").count(b"so==&oso_guide_draw.root") != 1:
        raise ValueError("Missing guide publication or receipt")
    if not reverse:
        result[DISPLAY] = display
    return result, defines


def install(src, cmake, guest):
    source = Path(__file__).with_name(DISPLAY).read_bytes()

    def read(name):
        path = src / name
        if name == HEADER and not path.exists():
            return None
        return path.read_bytes()

    updates, defines = project(read, source, guest)
    before = cmake.read_bytes()
    if (src / DISPLAY).exists() or b"OSO_GUIDE_" in before:
        raise ValueError("Already installed guide hooks")
    for name, data in updates.items():
        (src / name).write_bytes(data)
    if defines:
        line = "\ntarget_compile_definitions(Rayman2 PRIVATE " + " ".join(defines) + ")\n"
        cmake.write_bytes(before + line.encode("ascii"))
    from world.contact_install import install as install_contact
    install_contact(src, cmake, guest)

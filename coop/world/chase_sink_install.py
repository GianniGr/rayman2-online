from hashlib import sha256
IA="src/GAM/ia_dnm.c"
CH="src/oso_chase.h"
PR="src/AI/Procedur.c"
CHECK=r'''
/* Unseen empty Chase_10 barrel: use the same grant and remote AI policy
 * on both sides of think. The command itself is witnessed in Procedur.c. */
void *oso_sink_check(void *actor,void *standard,void **mind,void **dyn,int post)
{
    HIE_tdstSuperObject *so=actor;
    MS_tdxHandleToStandardGame st=oso_std(so);
    tdstEngineObject *obj;
    DNM_tdstDynamics *d;
    AI_tdstMind *m;
    unsigned seat;
    int phase;
    if (!st || st!=standard || st->ulCustomBits!=0x002c1a42ul ||
        st->ulSaveCustomBits!=0x002c9242ul || !(st->ucMiscFlags&GAM_C_Active) ||
        oso_chase_id(st)!=33 || !oso_whale_host() || oso_scripted_entry() ||
        HIE_fn_SO_bIsHidden(so) || fn_h_StandardGameGetSuperObject(st)!=so ||
        fn_ucStandardGameGetPlatFormType(st)!=1 || fn_bStandardGameIsTooFar(st) ||
        fn_ulStandardGameGetLastTrame(st)!=GAM_g_ulEngineTrameNumber ||
        !(m=oso_chase_mind(so,33)) || !oso_chase_due(so)) return NULL;
    phase=oso_barrel_rule(m->p_stIntelligence);
    if ((phase!=5 && (post || phase!=3)) || oso_key_bool(m,32,15)!=1 ||
        !oso_ly_value(m,0,0,eDsgVarType_Integer,4) ||
        !oso_ly_value(m,14,92,eDsgVarType_Integer,20) ||
        !oso_chase_granted(so)) return NULL;
    for (seat=1;seat<=4;seat++)
        if (oso_live_support(seat)==so) return NULL;
    obj=HIE_fn_hGetSuperObjectObject(so);
    if (!obj || !obj->h_Dynam || !(d=obj->h_Dynam->p_stDynamics)) return NULL;
    if (post) {
        MTH3D_tdstVector *v=DNM_M_pDynamicsGetImposeSpeed(d);
        if (*mind!=m || *dyn!=d ||
            (DNM_M_pstGetBaseBlock(d)->ulFlags&0xe4000ul)!=0xe0000ul ||
            MTH3D_M_xGetXofVector(v)!=0.f || MTH3D_M_xGetYofVector(v)!=0.f ||
            MTH3D_M_xGetZofVector(v)!=-0.3f) return NULL;
    } else {
        *mind=m;
        *dyn=d;
    }
    return oso_chase_root(m,5,1,1);
}
'''
FRAME=r'''
#ifdef RAYMAN2_REGRESS
extern void *oso_sink_check(void *,void *,void **,void **,int);
typedef struct {
    void *actor,*mind,*dyn,*root;
    int seen;
} OsoSink;
/* Synchronous interpreter. Nested reactions shadow the outer witness. */
static OsoSink *oso_sink_current;
void oso_sink_note(void *caller,void *target,void *dyn,void *node)
{
    OsoSink *s=oso_sink_current;
    if (!s || !s->root || target!=s->actor) return;
    s->seen=(!s->seen && caller==target && s->dyn==dyn && s->root==node) ? 1 : -1;
}
#endif
'''
BEGIN='''            OsoSink oso_sink={0},*oso_outer=oso_sink_current;
            if (!oso_visible && hStdGame->otObjectPersonalType==32 && ulCurrentBits==0x002c1a42ul) {
                oso_sink.actor=p_stSuperObj;
                oso_sink.root=oso_sink_check(p_stSuperObj,hStdGame,&oso_sink.mind,&oso_sink.dyn,0);
            }
            oso_sink_current=&oso_sink;
'''
END='''                if (!oso_visible && oso_sink.seen==1 && hStdGame==oso_reset_std &&
                    ulCurrentBits==0x002c1a42ul &&
                    oso_sink_check(p_stSuperObj,hStdGame,&oso_sink.mind,&oso_sink.dyn,1)==oso_sink.root)
                    oso_visible=1;
'''
def transform(t,reverse=False):
    out=t.copy()
    def insert(k,anchor,block,before=False):
        a=anchor.encode()
        b=block.encode()
        full=b+a if before else a+b
        x,y=(full,a) if reverse else (a,full)
        if out[k].count(x)!=1: raise ValueError((k,anchor))
        out[k]=out[k].replace(x,y)
    insert(CH,"fn_ucStandardGameGetTooFarLimit(st)))) return 1;\n    }\n    return 0;\n}\n",CHECK)
    insert(IA,"void __cdecl fn_vMakeCharacterReact(",FRAME,True)
    insert(IA,"                oso_chase_before_reset(p_stSuperObj) : NULL;\n",BEGIN)
    insert(IA,"            fn_vMakeCharacterThink(p_stSuperObj);\n","#ifdef RAYMAN2_REGRESS\n            oso_sink_current=oso_outer;\n#endif\n")
    insert(IA,"                oso_visible=oso_chase_ridden_motion(p_stSuperObj);\n",END)
    insert(PR,"    enum tdeProcedureId_  eProcedureId = M_eProcedureIdInterpret(p_stTree-1);\n\n    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcedureId),p_SuperObjPerso,&hNewSuperObjPerso);\n\n    M_EvalNextParameter(&stValue);\n    p_stVector = &M_GetSetParam_stVertexValue(&stValue);",
           "#ifdef RAYMAN2_REGRESS\n    typedef char OsoSinkOpcode[(eProc_ImposeSpeed==0xb0)?1:-1];\n    AI_tdstNodeInterpret *oso_command=p_stTree-1;\n#endif\n",True)
    insert(PR,"        break;\n\n    case eProc_AddSpeed :",
           """#ifdef RAYMAN2_REGRESS
        {
            extern void oso_sink_note(void *,void *,void *,void *);
            oso_sink_note(p_SuperObjPerso,hNewSuperObjPerso,pstDynamic,oso_command);
        }
#endif
""",True)
    return out

BEFORE={'src/GAM/ia_dnm.c': '3a0c06842c4e065225dc94b3b2e0ef2d061e8267604f15465d1aa7403bdf6456', 'src/AI/Procedur.c': '8cc2e08eb531458882c9423aa1a9e6b6a22316d428cb2098c65e82dea0792d20', 'src/oso_chase.h': '323becf5af48b152b1fa98fb048e5d55a3ae3d099b2c5f41feb20e03dfc9c6d1'}
AFTER={'src/GAM/ia_dnm.c': 'ae609aae3a4875980b3767ae8cd93cc370a65a8a19c6bec03d36793f32083547', 'src/AI/Procedur.c': 'bf1b871f3e2f7f9c3e28dd0f0cbdbf3b6728bc9b068e69b6d0c52a1d7ab57512', 'src/oso_chase.h': 'ff765ee2fb38188f02b1d00ccec8df369710a65165636de1b06c17a4179a1642'}

def install(native):
    def pins(tree):
        return {k:sha256(data).hexdigest() for k,data in tree.items()}
    original={key:(native/key).read_bytes() for key in BEFORE}
    if pins(original)!=BEFORE:
        raise ValueError("Unexpected Chase host inputs")
    result=transform(original)
    if pins(result)!=AFTER or transform(result,True)!=original:
        raise ValueError("Unexpected Chase host result")
    for key,data in result.items():
        (native/key).write_bytes(data)

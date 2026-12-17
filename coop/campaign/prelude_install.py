"""Install the Learn_40 native World and switch interpreter hooks."""
from pathlib import Path


def once(text, anchor, replacement):
    if text.count(anchor) != 1:
        raise ValueError(f"Missing/ambiguous P95 hook: {anchor[:72]!r}")
    return text.replace(anchor, replacement)


def splices(src):
    src = Path(src)
    overlay = {}

    def sub(file, anchor, new):
        path = src / file
        if path not in overlay:
            overlay[path] = path.read_bytes().replace(b"\r\n", b"\n")
            if b"oso_prelude_" in overlay[path]:
                raise ValueError("P95 already installed")
        overlay[path] = once(overlay[path], anchor, new)

    header = src / "oso_prelude.h"
    if header.exists():
        raise ValueError("Learn_40 prelude already installed")
    overlay[header] = Path(__file__).with_name(header.name).read_bytes()
    ai = "AI/Intell.c"
    anchor = b"extern void *oso_direct_controller;"
    sub(ai, anchor, anchor + b"""
extern void *oso_prelude_world;
extern int oso_prelude_rule(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,int);
extern int oso_prelude_step(void *,AI_tdstNodeInterpret *);
extern void *oso_prelude_ref(void *,void *,void *);
extern void oso_prelude_condition(void *,void *,unsigned,long);""")
    anchor = b"            if (oso_routed<0) {"
    sub(ai, anchor, b"""            if (!oso_routed && !oso_prelude_rule(p_SuperObjPerso,p_stTree,
                    ucIndTabAction>=ucTableNbEntries)) return C_ACTION_ENGINE_STOP;
""" + anchor)
    anchor = b"    if (p_SuperObjPerso==oso_direct_controller && !oso_direct_step(p_SuperObjPerso,p_stTree)) {"
    sub(ai, anchor, b"""    if (p_SuperObjPerso==oso_prelude_world && !oso_prelude_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_ACTION_ENGINE_STOP);
        return p_stTree;
    }
""" + anchor)
    anchor = b"            oso_direct_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));"
    sub(ai, anchor, anchor + b"""
    if (p_SuperObjPerso==oso_prelude_world)
        M_GetSetParam_p_stEngineObjValue(p_stValue) =
            oso_prelude_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));""")
    anchor = b"  p_stTree = p_fn_p_stConditionFunctionPtr(p_SuperObjPerso,p_stTree,&lValue);"
    sub(ai, anchor, anchor + b"""
    if (p_SuperObjPerso==oso_prelude_world)
        oso_prelude_condition(p_SuperObjPerso,p_stTree,eCondId,lValue);""")
    anchor = b"        extern int oso_morb_distance(void *,void *,void *,void *,float *);"
    sub("AI/Function.c", anchor, anchor + b"""
        extern void *oso_prelude_button;
        extern void *oso_prelude_switch(void *,void *,void *,void *);
        if (p_SuperObjPerso==oso_prelude_button)
            p_SuperObjTarget=oso_prelude_switch(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);""")
    proc = "AI/Procedur.c"
    start = b"      unsigned long oso_bits_before=ulCurrentBits;"
    end = b"      fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
    text = (src / proc).read_bytes().replace(b"\r\n", b"\n")
    anchor = text[text.index(start):text.index(end, text.index(start))+len(end)]
    sub(proc, anchor, anchor + b"""
      if (ulMask==GAM_C_CustBitNoAI) {
          extern void oso_prelude_bit(void *,void *,void *,unsigned long,unsigned long);
          oso_prelude_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                          fn_ulStandardGameGetCustomBits(hStdGame));
      }""")
    anchor = b"        void *h_Dynam = M_GetMSHandle(hNewSuperObjPerso,Dynam);"
    sub(proc, anchor, anchor + b"""
        { extern void oso_prelude_action(void *,void *,void *,void *);
          oso_prelude_action(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,h_WantedState); }""")
    anchor = b"    lTimer = fn_lGetActionParamlValue(0, p_SuperObjPerso);"
    sub("AI/ActMain.c", anchor, anchor + b"""
    { extern void oso_prelude_wait(void *,void *,long);
      oso_prelude_wait(p_SuperObjPerso,p_stTree,lTimer); }""")
    return overlay

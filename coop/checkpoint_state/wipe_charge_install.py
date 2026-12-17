"""Install last, after existing AI adapters. The caller owns P81/P82 and anchor hooks."""
from pathlib import Path
import shutil


FILES = ("AI/Intell.c", "AI/Procedur.c", "AI/DsgMem.c", "GAM/GameEng.c")


def splice(name, raw):
    """Bytes in/out; no transcoding of the original engine sources."""
    data = raw.replace(b"\r\n", b"\n")
    if b"oso_wipe_charge" in data:
        raise ValueError(f"{name}: already instrumented")

    def replace(old, new):
        nonlocal data
        if data.count(old.encode()) != 1:
            raise ValueError(f"{name}: expected one {old!r}")
        data = data.replace(old.encode(), new.encode())

    def guarded(code):
        return "#ifdef RAYMAN2_REGRESS\n" + code + "\n#endif\n"

    if name == FILES[0]:
        data = guarded("""extern void oso_wipe_charge_macro(void *,void *,void *);
extern void oso_wipe_charge_return(void *,void *,void *,void *,int);
extern void oso_wipe_charge_rule(void *,void *,int);""").encode() + data
        anchor = "    if (!p_stTreeMacro) {"
        replace(anchor, guarded("""    AI_tdstNodeInterpret *oso_wipe_charge_next=NULL;
    oso_wipe_charge_macro(p_SuperObjPerso,p_stTree,p_stTreeMacro);""") + anchor)
        anchor = "        fn_p_stIntelligenceEvalTreeEngine(p_SuperObjPerso, p_stTreeMacro, p_stValue);"
        replace(anchor, guarded("        oso_wipe_charge_next=") + anchor)
        anchor = "    g_ucIsInMacro--;"
        replace(anchor, guarded("""    oso_wipe_charge_return(p_SuperObjPerso,p_stTree,p_stTreeMacro,oso_wipe_charge_next,
                      ucActionReturn==C_TREE_FINISHED);""") + anchor)
        anchor = "        ucReturn = (unsigned char)M_GetSetParam_ActionReturnValue(&stValue);\n"
        replace(anchor, anchor + guarded(
            "        oso_wipe_charge_rule(p_SuperObjPerso,p_stTree,ucReturn==C_TREE_FINISHED);"))
    elif name == FILES[1]:
        data = guarded("""extern void oso_wipe_charge_before(void *,void *,void *,void *,unsigned,unsigned long,int);
extern void oso_wipe_charge_after(int,unsigned,int);""").encode() + data
        anchor = "  M_vEvalNextVarId(p_stMind, ucArrayId);"
        replace(anchor, guarded("    AI_tdstNodeInterpret *oso_wipe_charge_site=p_stTree-1;") + anchor)
        anchor = "            oso_temple_fight_before(p_SuperObjPerso,p_stTree,p_stMind,ucArrayId,ulIndex,bState);"
        replace(anchor, guarded("""            oso_wipe_charge_before(p_SuperObjPerso,oso_wipe_charge_site,p_stTree,
                              p_stMind,ucArrayId,ulIndex,bState);""") + anchor)
        for gate in ("mounted", "direct", "finish", "ball"):
            replace(f"            if ({gate}<0) return p_stTree;",
                    f"            if ({gate}<0) {{\n" + guarded("                oso_wipe_charge_after(0,0,0);") +
                    "                return p_stTree;\n            }")
        anchor = "\t\t\t\tunsigned ulValue = M_GetSetParam_lValue(&stParam);\n"
        replace(anchor, anchor + guarded("                unsigned oso_wipe_charge_get=ulValue;"))
        anchor = "                oso_temple_fight_written(p_SuperObjPerso,p_stTree,ucArrayId==C_VALID_SET);"
        replace(anchor, guarded("                oso_wipe_charge_after(1,oso_wipe_charge_get,ucArrayId==C_VALID_SET);") + anchor)
        anchor = "                if (ball) oso_ball_written(ucArrayId==C_VALID_SET);\n\t\t\t}\n"
        replace(anchor, anchor + guarded("            else oso_wipe_charge_after(0,0,0);"))
    elif name == FILES[2]:
        data = guarded("""extern int oso_wipe_charge_dsg(void *,unsigned,unsigned,void *);
extern void oso_wipe_charge_array(void *,unsigned,void *);
extern void oso_wipe_charge_store(void *);
extern void oso_wipe_charge_written(int);""").encode() + data
        anchor = "\t\t\tret=p_fn_ucSetDsgVar((void *) M_ARRAY_ELEMENT(p_stArray,ucIndex),0,p_stGetSetParam);"
        replace(anchor, guarded(
            "            oso_wipe_charge_array(p_stArray,ucIndex,M_ARRAY_ELEMENT(p_stArray,ucIndex));") + anchor)
        anchor = "\t*((C_TypeOfInteger *)(pMyVarAddr)) = (C_TypeOfInteger) M_GetSetParam_Dsg_Integer(p_stGetSetParam);\n"
        replace(anchor, anchor + guarded("    oso_wipe_charge_store(pMyVarAddr);"))
        anchor = "\treturn(p_fn_ucSetDsgVar(pMyVarAddr,ucIndex,p_stGetSetParam));"
        replace(anchor, guarded("""    if (oso_wipe_charge_dsg(p_stPerso,ucId,ucIndex,pMyVarAddr)) {
        unsigned char result=p_fn_ucSetDsgVar(pMyVarAddr,ucIndex,p_stGetSetParam);
        oso_wipe_charge_written(result==C_VALID_SET);
        return result;
    }""") + anchor)
    elif name == FILES[3]:
        anchor = '#include "../oso_director.h"\n'
        replace(anchor, anchor + guarded('#include "../oso_wipe_charge.h"'))
    else:
        raise ValueError(name)
    return data.replace(b"\n", b"\r\n") if b"\r\n" in raw else data


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    out = {src / name: splice(name, (src / name).read_bytes()) for name in FILES}
    shutil.copyfile(Path(__file__).with_name("oso_wipe_charge.h"), src / "oso_wipe_charge.h")
    for path, data in out.items():
        path.write_bytes(data)

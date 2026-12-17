"""Install after the r21 whale, air, Clark and cask adapters."""
from pathlib import Path


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = Path(__file__).with_name("oso_carmen.h")
    edits = {}

    def before(unit, anchor, text):
        path = src / unit
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_carmen" in edits[path]:
                raise ValueError(f"Existing Carmen hook in {unit}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        marker = anchor.encode()
        if data.count(marker) != 1:
            raise ValueError(f"Missing or ambiguous {unit} anchor: {anchor}")
        edits[path] = data.replace(marker, text.encode().replace(b"\n", nl) + nl + marker)

    if (src / header.name).exists():
        raise ValueError("Existing Carmen header")
    before("GAM/GameEng.c", '#include "../oso_ball_exit.h"', '#include "../oso_carmen.h"')
    before("GAM/GameEng.c", "            if (!oso_whale_react(hCharacter))",
           """            if (oso_seat() && g_stEngineStructure.eEngineMode==E_EM_ModePlaying &&
                oso_carmen_id(oso_std(hCharacter))) { /* WORLD + CELLS own the guest pose. */ }
            else""")
    before("AI/Function.c", "        if (p_SuperObjPerso==oso_prelude_button)",
           """#ifdef RAYMAN2_REGRESS
        extern void *oso_carmen_range(void *,void *,void *,void *);
        if (p_SuperObjTarget==g_stEngineStructure.g_hMainActor) {
            p_SuperObjTarget=oso_carmen_range(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);
            if (!p_SuperObjTarget) {
                M_Full_GetSetParam_Float(p_stValue,MTH_C_InfinitPlus);
                return p_stTree;
            }
        }
#endif""")
    before("AI/Intell.c", "            extern int oso_cs_skip(",
           """            extern void oso_carmen_contact(HIE_tdstSuperObject *,AI_tdstNodeInterpret *);
            if (cNRule==2 && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries)
                oso_carmen_contact(p_SuperObjPerso,p_stTree);""")
    before("AI/Intell.c", "        extern void *oso_air_icon;",
           """        extern void *oso_carmen_running;
        extern int oso_carmen_step(AI_tdstNodeInterpret *);
        if (oso_carmen_running==p_SuperObjPerso && oso_carmen_running && !oso_carmen_step(p_stTree)) {
            M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
            return NULL;
        }""")
    edits[src / header.name] = header.read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)

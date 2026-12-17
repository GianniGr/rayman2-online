"""Install after the r21 Clark, rolling and collapse adapters."""
from pathlib import Path


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    header = src / "oso_chase.h"
    if header.exists():
        raise ValueError("Chase already installed")
    edits = {header: Path(__file__).with_name(header.name).read_bytes()}

    def splice(unit, anchor, text, before=False):
        path = src / unit
        data = edits[path] if path in edits else path.read_bytes()
        if data.count(anchor) != 1 or (path not in edits and b"oso_chase" in data):
            raise ValueError(f"{unit}: missing, ambiguous or duplicate Chase splice")
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        block = text.replace(b"\n", nl)
        edits[path] = data.replace(anchor, block+nl+anchor if before else anchor+nl+block)

    splice("GAM/GameEng.c", b'#include "../oso_clark_switch.h"', b'#include "../oso_chase.h"')
    splice("GAM/ia_dnm.c", b"extern int oso_whale_due(void *);", b"extern int oso_chase_due(void *);")
    splice("GAM/ia_dnm.c", b"        oso_whale_due(p_stSuperObj) ||", b"        oso_chase_due(p_stSuperObj) ||")
    splice("AI/Intell.c", b"extern struct OsoCollapseRun *oso_collapse_running;", b"""extern void *oso_chase_running;
extern AI_tdstNodeInterpret *oso_chase_node(HIE_tdstSuperObject *,AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
extern int oso_chase_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,AI_tdstNodeInterpret *,
                          AI_tdstGetSetParam *,int);""")
    splice("AI/Intell.c", b"    if (oso_collapse_running) {", b"""    if (p_SuperObjPerso==oso_chase_running && oso_chase_running) {
        AI_tdstNodeInterpret *next=oso_chase_node(p_SuperObjPerso,p_stTree,p_stValue);
        if (next) return next;
    }""", True)
    splice("AI/Intell.c", b"            if (oso_routed<0) {", b"""#ifdef RAYMAN2_REGRESS
            if (!oso_routed)
                oso_routed=oso_chase_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                          ucIndTabAction<ucTableNbEntries);
#endif""", True)
    for path, data in edits.items():
        path.write_bytes(data)

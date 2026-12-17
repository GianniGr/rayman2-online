"""Install after campaign.install_staged and campaign.morb_fade_install.

python -B campaign/colossus_install.py CHECKOUT
patch(src) prepares the engine changes in memory; only install() writes.
"""
from pathlib import Path
import sys


def patch(src):
    edits = {}

    def insert(name, anchor, code, *, before=False):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_colossus" in edits[path] or b"oso_morb_fade" not in edits[path]:
                raise ValueError(f"Expected Morb fade hooks and no colossus hooks in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous colossus hook in {name}: {anchor!r}")
        extra = code.replace(b"\n", nl)
        edits[path] = data.replace(anchor, extra+nl+anchor if before else anchor+nl+extra)

    insert("GAM/GameEng.c", b'#include "../oso_morb_fade.h"', b'#include "../oso_colossus.h"')
    insert("GAM/GameEng.c", b'        oso_morb_fade_tick();', b'        oso_colossus_tick();')
    insert("GAM/Engine.c", b'        { extern void oso_morb_fade_reset(void); oso_morb_fade_reset(); }',
           b'        { extern void oso_colossus_reset(void); oso_colossus_reset(); }')
    insert("AI/Intell.c", b'extern int oso_morb_fade_running;', b'''extern int oso_colossus_running;
extern int oso_colossus_step(void *,AI_tdstNodeInterpret *);
extern int oso_colossus_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                             AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);''')
    insert("AI/Intell.c", b'ComputeActionReturn:', b'''    if (oso_colossus_running && !oso_colossus_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }''')
    insert("AI/Intell.c", b'            if (oso_routed<0) {', b'''            if (!oso_routed)
                oso_routed=oso_colossus_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                             ucIndTabAction>=ucTableNbEntries);''', before=True)
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_colossus.h"
    if header.exists() or not all((src / name).is_file() for name in
                                  ("oso_staged_teleport.h", "oso_morb_fade.h")):
        raise ValueError("Expected generated PC checkout after Morb fade installation")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])

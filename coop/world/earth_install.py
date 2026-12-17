"""Install on the disposable r20 engine after the other rule routers."""
from pathlib import Path


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    edits = {}

    def insert(name, anchor, code, before=False):
        path = src / name
        data = edits.setdefault(path, path.read_bytes())
        if data.count(anchor) != 1:
            raise ValueError(f"Missing/ambiguous Earth hook in {name}: {anchor!r}")
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        code = code.replace(b"\n", nl)
        edits[path] = data.replace(anchor, code+nl+anchor if before else anchor+nl+code)

    for name in ("oso_earth.h", "oso_earth_sites.h", "oso_earth_animation.h"):
        if (src/name).exists():
            raise ValueError("Earth already installed")
        edits[src/name] = Path(__file__).with_name(name).read_bytes()
    insert("GAM/GameEng.c", b'#include "../oso_colossus.h"',
           b'#include "AI/ActConst.h"\n#include "../oso_earth.h"\n#include "../oso_earth_animation.h"')
    # Extend only the unseen term of bNoDisplay. Preserve the native null
    # animation, NoAnimPlayer, distance, frame-skip and end-state tests.
    insert("GAM/GameEng.c", b"extern int oso_morb_deck_near(void *);",
           b"struct tdstAnim3d_;\nstatic int oso_earth_wall_animation(void *,const struct tdstAnim3d_ *);")
    insert("GAM/GameEng.c", b"                    && !oso_morb_deck_near(hCharacter))",
           b"                    && !oso_earth_wall_animation(hCharacter,p_stCurrentAnim)", before=True)
    insert("GAM/GameEng.c", b"        oso_life_sync_roster();", b"        oso_earth_tick();")
    insert("GAM/Engine.c", b"        { extern void oso_colossus_reset(void); oso_colossus_reset(); }",
           b"        { extern void oso_earth_reset(void); oso_earth_reset(); }")
    insert("AI/Intell.c", b"extern int oso_colossus_running;", b"""extern HIE_tdstSuperObject *oso_earth_running;
extern AI_tdstNodeInterpret *oso_earth_eval(AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
extern int oso_earth_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                          AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);""")
    insert("AI/Intell.c", b"    return a_stTypeTable[M_GetTypeInterpret(p_stTree)].p_fn_p_stEvalTypePtr(",
           b"""    if (oso_earth_running && p_SuperObjPerso==oso_earth_running) {
        AI_tdstNodeInterpret *next=oso_earth_eval(p_stTree,p_stValue);
        if (next) return next;
    }""", before=True)
    insert("AI/Intell.c", b"            if (oso_routed<0) {", b"""            if (!oso_routed)
                oso_routed=oso_earth_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                          ucIndTabAction>=ucTableNbEntries);""", before=True)
    for path, data in edits.items():
        path.write_bytes(data)

"""Install after the existing combat, Plum and interpreter hooks."""
from pathlib import Path


def splices(src):
    edits = {}

    def edit(name, before, after):
        path = src / name
        data = edits[path] if path in edits else path.read_bytes()
        if path not in edits and b"oso_bast10" in data:
            raise ValueError(f"{name}: existing Bast_10 hooks")
        # Some generated units contain both line endings. Match whole landmarks.
        old = before.encode()
        if data.count(old) != 1:
            raise ValueError(f"{name}: missing or ambiguous {before!r}")
        edits[path] = data.replace(old, after.encode())

    def append(name, before, extra):
        edit(name, before, before + "\n" + extra)

    game, ai = "GAM/GameEng.c", "AI/Intell.c"
    append(game, '#include "../oso_plum_mirror.h"', '#include "../oso_bast10.h"')
    edit(game, "oso_plum_key_react(hCharacter);", "oso_bast10_react(hCharacter);")
    edit(game, "if (oso_plum_mirror_owns_animation(hCharacter))",
         "if (oso_plum_mirror_owns_animation(hCharacter) || oso_bast10_owns(hCharacter))")
    append(game, "        oso_plum_key_tick();", """#ifdef RAYMAN2_REGRESS
        oso_bast10_tick();
#endif""")
    append(ai, '#include "AI/AI_types.h"', """#ifdef RAYMAN2_REGRESS
extern void *oso_bast10_running;
extern void *oso_bast10_ref(void *,AI_tdstNodeInterpret *,void *);
extern int oso_bast10_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                           AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);
#endif""")
    append(ai, "    M_GetSetParam_p_stEngineObjValue(p_stValue) = "
           "oso_barrel_target(p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(p_stValue));",
           """#ifdef RAYMAN2_REGRESS
    if (p_SuperObjPerso==oso_bast10_running)
        M_GetSetParam_p_stEngineObjValue(p_stValue) =
            oso_bast10_ref(p_SuperObjPerso,p_stTree,M_GetSetParam_p_stEngineObjValue(p_stValue));
#endif""")
    edit(ai, "            if (oso_routed<0) {", """#ifdef RAYMAN2_REGRESS
            if (!oso_routed && !cNRule && !g_ucIsInMacro)
                oso_routed=oso_bast10_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                          ucIndTabAction>=ucTableNbEntries);
#endif
            if (oso_routed<0) {""")
    header = src / "oso_bast10.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    return edits


def install(root):
    for path, data in splices(Path(root) / "Rayman2.exe/src").items():
        path.write_bytes(data)

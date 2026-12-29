"""Install after guide, camera, traversal and FRH. Headers are already copied."""
from hashlib import sha256

PINS = {'oso_entities.h': 'f1b835cd152e724f25f8c6496545dfc0d6c4358386cbdcd2855c9b13a981c178', 'oso_chase.h': '323becf5af48b152b1fa98fb048e5d55a3ae3d099b2c5f41feb20e03dfc9c6d1'}
HOOKS = {'GAM/GameEng.c': [('#include "../oso_entities.h"', False, '#ifdef RAYMAN2_REGRESS\n#define OSO_BAST_FALL_VIEW 1\n#define OSO_BAST_FALL_RANGE 1\n#endif'), ('#include "../oso_entities.h"', True, '#if defined(RAYMAN2_REGRESS) && defined(OSO_BAST_FALL_VIEW)\nstatic int oso_fall_skip(HIE_tdstSuperObject *);\n#endif'), ('                oso_cask_react(hCharacter);', False, '#if defined(RAYMAN2_REGRESS) && defined(OSO_BAST_FALL_VIEW)\n            if (!oso_fall_skip(hCharacter))\n#endif'), ('        fn_vTreatDynamicHierarchyOfPlatForms(gp_stDynamicWorld);', False, '#if defined(RAYMAN2_REGRESS) && defined(OSO_BAST_FALL_VIEW)\n        oso_fall_begin();\n#endif'), ('        oso_guide_watch_end();', False, '#if defined(RAYMAN2_REGRESS) && defined(OSO_BAST_FALL_VIEW)\n        memset(oso_fall_owned,0,sizeof oso_fall_owned);\n#endif')], 'AI/Function.c': [('extern void *oso_clark_movie_target(void *,void *,void *,void *);', False, '#ifdef RAYMAN2_REGRESS\n#define OSO_BAST_FALL_RANGE 1\n#endif'), ('    p_SuperObjTarget=oso_clark_movie_target(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);', True, '#if defined(RAYMAN2_REGRESS) && defined(OSO_BAST_FALL_RANGE)\n    if (p_SuperObjTarget==g_stEngineStructure.g_hMainActor && hNewSuperObjPerso==p_SuperObjPerso) {\n        extern void *oso_fall_read(void *,void *,void *,void *,int);\n        p_SuperObjTarget=oso_fall_read(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,0);\n    }\n#endif'), ('            xReal = fn_xExtendedDistanceBetweenPerso(hNewSuperObjPerso, p_SuperObjTarget, ucFlags);', False, '#if defined(RAYMAN2_REGRESS) && defined(OSO_BAST_FALL_RANGE)\n            if (eFuncId==eFunc_DistanceXToPerso && p_SuperObjTarget==p_SuperObjPerso &&\n                hNewSuperObjPerso==g_stEngineStructure.g_hMainActor) {\n                extern void *oso_fall_read(void *,void *,void *,void *,int);\n                hNewSuperObjPerso=oso_fall_read(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree,1);\n            }\n#endif')]}


def project(units, headers, reverse=False):
    for key, pin in PINS.items():
        if sha256(headers[key]).hexdigest() != pin:
            raise ValueError("Unexpected shaft header: " + key)
    out = dict(units)
    for key, hooks in HOOKS.items():
        raw = units[key]
        for line, after, addition in (reversed(hooks) if reverse else hooks):
            old, insert = (line + "\n").encode(), (addition + "\n").encode()
            new = old + insert if after else insert + old
            if raw.count(old) != 1 or raw.count(new) != int(reverse):
                raise ValueError(f"{key}: missing or duplicate shaft hook at {line}")
            raw = raw.replace(new, old) if reverse else raw.replace(old, new)
        if b"OSO_BAST_FALL_" in (raw if reverse else units[key]):
            raise ValueError("Unexpected shaft hooks: " + key)
        out[key] = raw
    return out


def install(src):
    units = {n: (src / n).read_bytes() for n in HOOKS}
    headers = {n: (src / n).read_bytes() for n in PINS}
    for name, raw in project(units, headers).items():
        (src / name).write_bytes(raw)

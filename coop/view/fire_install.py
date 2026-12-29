"""FIRE1 hooks for both roles, after guide and pose installation."""
from pathlib import Path

EDITS = {'GAM/Always.c': [(b'#include "../oso_razor_charge.h"', b'#include "../oso_razor_charge.h"\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n#include "GAM/ObjType.h"\n#define OSO_FIRE_POOL\n#include "../oso_fire_host.h"\n#undef OSO_FIRE_POOL\n#endif'), (b'    oso_world_teardown();', b'    oso_world_teardown();\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n    oso_fire_reset();\n#endif'), (b'            oso_record_generator(i, h_stSuperObject, _hGenerator);', b'            oso_record_generator(i, h_stSuperObject, _hGenerator);\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n            oso_fire_allocated(i,h_stSuperObject,_hGenerator,h_AlwaysModelChild->p_stAlwaysObject);\n#endif'), (b'    oso_pool_retired(ulRank);', b'    oso_pool_retired(ulRank);\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n    oso_fire_forget(ulRank);\n#endif')], 'oso.h': [(b'extern void oso_entities(FILE *out, unsigned long tick);', b'extern void oso_entities(FILE *out, unsigned long tick);\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n#include "oso_fire_host.h"\n#endif'), (b'        fprintf(out,"EGATE %lu %d\\n",tick,oso_encounter_waiting());', b'        fprintf(out,"EGATE %lu %d\\n",tick,oso_encounter_waiting());\n#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n        oso_fire_sample(out,tick);\n#endif')], 'GAM/GameEng.c': [(b'#include "../oso_scene_receipt.h"', b'#include "../oso_scene_receipt.h"\n#ifdef RAYMAN2_REGRESS\n#include "../oso_fire_view.h"\n#endif')], 'SCT/Sectdraw.c': [(b'extern void oso_razor_view_send(void *,void *,long);', b'extern void oso_razor_view_send(void *,void *,long);\n#ifdef RAYMAN2_REGRESS\nextern void oso_fire_view_begin(void);\nextern void oso_fire_view_send(void *,void *,long);\nextern void oso_fire_view_end(void);\n#endif'), (b'\toso_razor_view_send(_p_stVpt,_hSprObjSector,_lDrawMask);', b'\toso_razor_view_send(_p_stVpt,_hSprObjSector,_lDrawMask);\n#ifdef RAYMAN2_REGRESS\n\toso_fire_view_send(_p_stVpt,_hSprObjSector,_lDrawMask);\n#endif'), (b'\tSCT_fn_vSendSectorToViewportDynamic(_p_stAbsolutePositionOfCamera,_p_stVpt,_hSprObjSector,_lDrawMask,a_lCullingResultArray[0]);', b'#ifdef RAYMAN2_REGRESS\n\toso_fire_view_begin();\n#endif\n\tSCT_fn_vSendSectorToViewportDynamic(_p_stAbsolutePositionOfCamera,_p_stVpt,_hSprObjSector,_lDrawMask,a_lCullingResultArray[0]);'), (b'\tGLI_vClearListOfLightInViewport (_p_stVpt);', b'#ifdef RAYMAN2_REGRESS\n\toso_fire_view_end();\n#endif\n\tGLI_vClearListOfLightInViewport (_p_stVpt);')]}
HEADERS = ("combat/oso_fire_host.h", "view/oso_fire_view.h")


def project(units, reverse=False):
    out = dict(units)
    for name, edits in EDITS.items():
        raw = units[name]
        if not reverse and b"oso_fire_" in raw:
            raise ValueError("Existing FIRE1 hooks: " + name)
        for a, b in edits:
            if raw.count(a) != 1:
                raise ValueError("Missing or repeated FIRE1 anchor: " + name)
            end = raw.index(a) + len(a)
            if raw[end:end+2] == b"\r\n":
                b = b.replace(b"\n", b"\r\n")
            if reverse:
                a, b = b, a
            if raw.count(a) != 1:
                raise ValueError("Partial FIRE1 hooks: " + name)
            raw = raw.replace(a, b)
        if reverse and b"oso_fire_" in raw:
            raise ValueError("Unexpected FIRE1 hooks: " + name)
        out[name] = raw
    return out


def install(src):
    kit = Path(__file__).resolve().parents[1]
    units = {name: (src / name).read_bytes() for name in EDITS}
    changes = project(units)
    headers = {src / Path(n).name: (kit / n).read_bytes() for n in HEADERS}
    if any(path.exists() for path in headers):
        raise ValueError("Existing FIRE1 headers")
    for path, raw in headers.items():
        with path.open("xb") as stream:
            stream.write(raw)
    for name, raw in changes.items():
        (src / name).write_bytes(raw)

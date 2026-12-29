"""Install the engine snapshot hooks in a disposable Windows game checkout."""
import argparse
from pathlib import Path


def hook_interactions(source):
    """Patch the native hierarchy and HP procedures, preserving script evaluation."""
    nl = b"\r\n" if b"\r\n" in source else b"\n"
    declarations = nl.join((
        b"extern int oso_interaction_link(void *, void *, void *);",
        b"extern void oso_module_copy(void *, void *);",
        b"extern void *oso_lum_recipient(void *, void *);",
        b"extern int oso_max_heal_allowed(void *);",
    ))
    if b"oso_interaction_link(" in source:
        if (source.count(declarations) != 1 or source.count(b"oso_interaction_link(") != 6
                or source.count(b"oso_module_copy(") != 2
                or source.count(b"oso_lum_recipient(") != 4
                or source.count(b"oso_max_heal_allowed(") != 2):
            raise SystemExit("Partial world interaction hooks in Procedur.c")
        return source
    attach = b"if (!oso_interaction_link(p_SuperObjPerso,hNewSuperObjPerso,hPlatform)) return p_stTree;"
    detach = attach.replace(b",hPlatform)", b",NULL)")
    heal = (b"p_stObject = (struct tdstEngineObject_ *)"
            b"oso_lum_recipient(p_SuperObjPerso,p_stObject);")
    before = (
        (b"MEC_fn_vForcePlatformLink(pstDynamic, hNewSuperObjPerso, hPlatform);", attach),
        (b"HIE_fn_vChangeFather(hNewSuperObjPerso, HIE_M_hGetSuperObjectFather(hNewSuperObjPerso), "
         b"fn_bStandardGameIsAPlatform(hNewSuperObjPerso));", detach),
        (b"fn_vSetHitPoints(p_stObject,ucValue);", heal),
        (b"fn_vAddHitPoints(p_stObject,ucValue);", heal),
    )
    after = (
        # The engine has resolved the owner and channel and actually copied the transform.
        (b"POS_fn_vCopyMatrix(hGLobalMovedMatrix, HIE_fn_hGetSuperObjectGlobalMatrix(hChannelSuperObject));",
         b"oso_module_copy(hNewSuperObjPerso,p_SuperObjPerso);"),
        (b"case eProc_FreePlatformLink:", detach),
        (b"case eProc_HierFreeFather:", detach),
        (b"hPlatform = (HIE_tdstSuperObject *) M_GetSetParam_p_stSupObjValue( &stValue );", attach),
    )
    maximum = b"fn_vSetHitPointsToMaxValue(M_GetSetParam_p_stEngineObjValue(&stParam));"
    for anchor, _ in before + after + ((maximum, None),):
        if source.count(anchor) != 1:
            raise SystemExit("Unexpected interaction layout in Procedur.c: " + anchor.decode())
    for anchor, guard in before:
        source = source.replace(anchor, guard + nl + b"        " + anchor)
    for anchor, guard in after:
        source = source.replace(anchor, anchor + nl + b"        " + guard)
    source = source.replace(maximum, nl.join((
        b"{ struct tdstEngineObject_ *recipient = (struct tdstEngineObject_ *)",
        b"    oso_lum_recipient(p_SuperObjPerso,M_GetSetParam_p_stEngineObjValue(&stParam));",
        b"  if (oso_max_heal_allowed(recipient)) fn_vSetHitPointsToMaxValue(recipient); }",
    )))
    return declarations + nl + source


def hook_switch_visibility(source):
    """Keep normal evaluation and scope the two host visibility exceptions."""
    nl = b"\r\n" if b"\r\n" in source else b"\n"
    decl = b"extern int oso_switch_visible(void *,void *,unsigned long);"
    result = b"            *p_lValue = (long)((ulMask & ulCustomBits) != 0);"
    hook = b"            if (oso_switch_visible(p_SuperObjPerso,hNewSuperObjPerso,ulMask)) *p_lValue = 0;"
    cage_decl = decl.replace(b"oso_switch_visible", b"oso_cage_visible")
    cage_hook = hook.replace(b"oso_switch_visible", b"*p_lValue && oso_cage_visible")
    sites = (b"case eCond_IsCustomBitSet:", result, b"case eCond_IsCurrentStateCustomBitSet:")
    if any(source.count(a) != 1 for a in sites) or list(map(source.index, sites)) != sorted(map(source.index, sites)):
        raise SystemExit("Unexpected custom-bit condition layout in Cond.c")
    if b"oso_switch_visible" in source:
        if (source.count(decl) != 1 or source.count(b"oso_switch_visible") != 2 or
                source.count(result + nl + hook) != 1):
            raise SystemExit("Partial switch condition hook in Cond.c")
    else:
        if b"oso_cage_visible" in source:
            raise SystemExit("Orphan cage condition hook in Cond.c")
        source = decl + nl + source.replace(result, result + nl + hook)
    if b"oso_cage_visible" in source:
        if (source.count(cage_decl) != 1 or source.count(b"oso_cage_visible") != 2 or
                source.count(result + nl + hook + nl + cage_hook) != 1):
            raise SystemExit("Partial cage condition hook in Cond.c")
        return source
    return cage_decl + nl + source.replace(hook, hook + nl + cage_hook)


def hook_guest_switch(source):
    """After the native test, check positive guest reads of switch 28."""
    nl = b"\r\n" if b"\r\n" in source else b"\n"
    decl = b"extern int oso_guest_switch_stale(void *,void *,unsigned long);"
    anchor = b"            if (*p_lValue && oso_cage_visible(p_SuperObjPerso,hNewSuperObjPerso,ulMask)) *p_lValue = 0;"
    hook = anchor.replace(b"oso_cage_visible", b"oso_guest_switch_stale")
    if source.count(anchor)!=1:
        raise SystemExit("Missing native guest switch condition anchor")
    if b"oso_guest_switch_stale" in source:
        if (source.count(decl)!=1 or source.count(b"oso_guest_switch_stale")!=2 or
                source.count(anchor+nl+hook)!=1):
            raise SystemExit("Partial guest switch condition hook in Cond.c")
        return source
    return decl+nl+source.replace(anchor,anchor+nl+hook)


def hook_barrel_touch(source):
    """Keep the operands of an accepted native ZDE contact for the take delay."""
    nl = b"\r\n" if b"\r\n" in source else b"\n"
    decl = b"extern void oso_barrel_touch(void *,void *,void *);"
    anchor = nl.join((b"                                       hCharacter2, ucModuleOrCharacter2, ucChannelNumber2));",
                      b"            else", b"                *p_lValue = (long)FALSE;"))
    hook = nl.join((b"            if (*p_lValue && eCondId==eCond_CollidePersoZDENoWithPersoZDENo)",
                    b"                oso_barrel_touch(p_SuperObjPerso,hCharacter1,hCharacter2);"))
    if source.count(anchor)!=1:
        raise SystemExit("Unexpected ZDE contact layout in Cond.c")
    if b"oso_barrel_touch" in source:
        if source.count(decl)!=1 or source.count(anchor+nl+hook)!=1 or source.count(b"oso_barrel_touch")!=2:
            raise SystemExit("Partial ZDE contact hook")
        return source
    return decl+nl+source.replace(anchor,anchor+nl+hook)


def hook_pool(source):
    """Observe successful native allocations after initialization, excluding player clones."""
    nl = b"\r\n" if b"\r\n" in source else b"\n"
    hooks = (
        (b'#include "../oso_actors.h"', nl.join((
            b'#include "../oso_actors.h"',
            b'extern void oso_world_teardown(void);',
            b'extern void oso_pool_created(unsigned long);',
            b'extern void oso_pool_retired(unsigned long);'))),
        (b"return h_stSuperObject;",
         b"if (!oso_source) oso_pool_created(i);" + nl + b"            return h_stSuperObject;"),
        (b"oso_actor_freed(h_SuperObject);",
         b"oso_pool_retired(ulRank);" + nl + b"    oso_actor_freed(h_SuperObject);"),
        (b"oso_actor_teardown();", b"oso_world_teardown();" + nl + b"    oso_actor_teardown();"),
    )
    if b"oso_pool_created" in source:
        if not all(source.count(patched) == 1 for _, patched in hooks):
            raise SystemExit("Partial world pool hooks in Always.c")
        return source
    for anchor, patched in hooks:
        if source.count(anchor) != 1:
            raise SystemExit("Unexpected actor hook layout in Always.c")
        source = source.replace(anchor, patched)
    return source


def hook_teensie_animation(data):
    """Keep local animation events and idle poses out of a mirrored turn."""
    begin = b"                bSkip = PLA_fn_bSkipCurrentFrame(hCharacter);"
    end = b"                bSkip |= fn_uc3dDataGetFlagEndState(h_Current3dData);"
    guard = b"                if (oso_teensie_owns_animation(hCharacter)) bSkip=TRUE;"
    if data.count(begin) != 1 or data.count(end) != 1 or data.index(begin) >= data.index(end):
        raise SystemExit("Unexpected GameEng animation step")
    start = data.rfind(b"\n", 0, data.index(begin))+1
    block = data[start:data.index(end)+len(end)]
    nl = b"\r\n" if b"\r\n" in block else b"\n"
    if b"oso_teensie_owns_animation(" in data:
        guarded = nl.join((guard, b"                else {", block, b"                }"))
        if data.count(guarded) != 1:
            raise SystemExit("Partial GameEng Teensie animation hook")
        return data
    guarded = nl.join((guard, b"                else {",
                       *(b"    "+line if line else line for line in block.splitlines()),
                       b"                }"))
    return data.replace(block, guarded)


def install(root):
    src = Path(root) / "Rayman2.exe" / "src"
    engine = src / "GAM" / "GameEng.c"
    header = src / "oso_entities.h"
    anchor = b'#include "GAM/Actions/SectInfo.h"'
    include = b'#include "../oso_entities.h"'
    data = engine.read_bytes()
    if data.count(anchor) != 1 or data.count(include) > 1:
        raise SystemExit("Unexpected GameEng.c. Expected 0379c83877bb864177912c00306d3f8db1423332")
    if header.exists() and include not in data:
        raise SystemExit("Unmanaged oso_entities.h already exists")
    keyword = src / "AI" / "Keyword.c"
    raw = keyword.read_bytes()
    key = b"AI_M_pc_GetEngineObject(g_stEngineStructure.g_hMainActor);"
    branch = b"AI_M_pc_GetEngineObject(oso_main);"
    call = b"fn_vMakeCharacterReact(hCharacter);"
    modified = b"oso_react_pickup(hCharacter);"
    if include not in data:
        if data.count(call) != 1 or raw.count(key) != 1:
            raise SystemExit("Unexpected pickup hook layout")
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        data = data.replace(anchor, anchor + nl + include + nl + b'#include "../oso_pickups.h"')
        data = data.replace(call, modified)
        nl = b"\r\n" if b"\r\n" in raw else b"\n"
        statement = b"  M_GetSetParam_p_stEngineObjValue(p_stValue) = " + key
        if raw.count(statement) != 1:
            raise SystemExit("Unexpected MainActor keyword layout")
        raw = raw.replace(statement, nl.join((
            b"  extern HIE_tdstSuperObject *oso_pickup_target(HIE_tdstSuperObject *actor);",
            b"  HIE_tdstSuperObject *oso_main = oso_pickup_target(p_SuperObjPerso);",
            b"  M_GetSetParam_p_stEngineObjValue(p_stValue) = " + branch)))
    if raw.count(branch) != 1 or data.count(modified) != 1:
        raise SystemExit("Use a fresh engine checkout for new pickup hooks")
    procedure = src / "AI" / "Procedur.c"
    actions = hook_interactions(procedure.read_bytes())
    condition = src / "AI" / "Cond.c"
    visibility = hook_barrel_touch(hook_guest_switch(hook_switch_visibility(condition.read_bytes())))
    always = src / "GAM" / "Always.c"
    allocations = hook_pool(always.read_bytes())
    for name in ("oso_entities.h", "oso_platform.h", "oso_pickups.h", "oso_pickup_policy.h", "oso_credit.h",
                 "oso_credit_ledger.h", "oso_basic_lums.h", "oso_special_lum.h", "oso_fixed_alw.h",
                 "oso_cage_lums.h", "oso_megashoot.h", "oso_rescue_profiles.h",
                 "oso_interaction_policy.h", "oso_pool_trace.h", "oso_teensie_animation.h",
                 "oso_actor_pose.h", "oso_actor_sites.h", "oso_guide_display.h"):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    engine.write_bytes(data)
    keyword.write_bytes(raw)
    procedure.write_bytes(actions)
    condition.write_bytes(visibility)
    always.write_bytes(allocations)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("checkout", type=Path)
    install(cli.parse_args().checkout)

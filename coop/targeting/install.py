"""Install scoped server enemy targeting after the world and life hooks."""
import sys
from pathlib import Path


def patch(engine, keyword):
    anchor = b'#include "../oso_life.h"'
    call = b"oso_react_pickup(hCharacter);"
    target = b"oso_pickup_target("
    if engine.count(anchor) != 1 or engine.count(call) != 1 or keyword.count(target) != 2:
        raise ValueError("Expected world and life hooks in a fresh checkout")
    newline = b"\r\n" if b"\r\n" in engine else b"\n"
    engine = engine.replace(anchor, anchor + newline + b'#include "../oso_targeting.h"')
    engine = engine.replace(call, b"oso_react_enemy(hCharacter);")
    return engine, keyword.replace(target, b"oso_ai_target(")


def patch_queries(raw):
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    begin = raw.index(b"/* 0x0047B480 */")
    end = raw.index(b"/* 0x0047BB70 */", begin)
    queries = raw[begin:end]
    decl = b"extern HIE_tdstSuperObject *oso_aim_at(HIE_tdstSuperObject *, HIE_tdstSuperObject *);"
    for expr, count, target in (
        (b"p_SuperObjTarget=M_GetSetParam_p_stSupObjValue(p_stValue);", 2, b"p_SuperObjTarget"),
        (b"p_SuperObjTarget = M_GetSetParam_p_stSupObjValue(p_stValue);", 1, b"p_SuperObjTarget"),
        (b"hAimedPerso = M_GetSetParam_p_stSupObjValue(p_stValue);", 1, b"hAimedPerso"),
        (b"M_Full_GetSetParam_p_stVertex(p_stValue, POS_fn_vGetTranslationVectorReadOnly(hNewSuperObjPerso->hGlobalMatrix));", 1, b"hNewSuperObjPerso"),
        (b"POS_fn_vGetTranslationVector(HIE_fn_hGetSuperObjectGlobalMatrix(hNewSuperObjPerso), &stVector);", 1, b"hNewSuperObjPerso"),
    ):
        if queries.count(expr) != count:
            raise ValueError(f"Unexpected AI spatial query layout at {expr!r}")
        hook = target + b" = oso_aim_at(p_SuperObjPerso, " + target + b");"
        statements = (hook, expr) if target == b"hNewSuperObjPerso" else (expr, hook)
        queries = queries.replace(expr, (nl + b"    ").join(statements))
    return raw[:begin] + decl + nl + queries + raw[end:]


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    engine = src / "GAM/GameEng.c"
    keyword = src / "AI/Keyword.c"
    function = src / "AI/Function.c"
    game, key = patch(engine.read_bytes(), keyword.read_bytes())
    queries = patch_queries(function.read_bytes())
    for name in ("oso_targeting.h", "oso_eligible.h"):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    engine.write_bytes(game)
    keyword.write_bytes(key)
    function.write_bytes(queries)


if __name__ == "__main__":
    install(sys.argv[1])

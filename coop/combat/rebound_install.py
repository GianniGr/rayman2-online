"""Observe accepted native collider operations after the ordinary impact hooks."""


def instrument(procedures, conditions, queries):
    def replace(data, anchor, code):
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous rebound anchor: {anchor!r}")
        return data.replace(anchor, code)

    def include(data):
        if b"oso_rebound_" in data or b"oso_razor_rebound.h" in data:
            raise ValueError("Existing rebound hook")
        return b'#include "../oso_razor_rebound.h"' + newline(data) + data

    def newline(data):
        return b"\r\n" if b"\r\n" in data else b"\n"

    procedures, conditions, queries = map(include, (procedures, conditions, queries))
    nl = newline(procedures)
    priority = b"fn_vCollSetSetColliderPriority(hCollSet, ucPriority);"
    procedures = replace(procedures, priority,
                         b"unsigned oso_previous = fn_ucCollSetGetColliderPriority(hCollSet);"
                         + nl + b"        " + priority)
    for setter, kind, value in (
        (b"fn_vCollSetSetColliderType(hCollSet, (unsigned char)stParam.uParam.cValue);",
         b"TYPE", b"(int)(unsigned char)stParam.uParam.cValue"),
        (b"(MTH3D_tdstVector *)stParam.uParam.a_xVectorValue);", b"VECTOR", b"wIndex"),
        (b"fn_vCollSetSetColliderReal(hCollSet, wIndex, M_ReturnParam_xValue(&stParam));",
         b"REAL", b"wIndex"),
    ):
        procedures = replace(procedures, setter, setter + nl +
            b"            oso_rebound_field(p_SuperObjPerso,hNewSuperObjPerso,hCollSet,"
            b"oso_previous,ucPriority,OSO_RB_" + kind + b"," + value + b");")

    clear = b"fn_vCollSetSetColliderPriority(hCollSet, 0);"
    conditions = replace(conditions, clear,
        b"if (*p_lValue) oso_rebound_consume(p_SuperObjPerso,hCollSet,"
        b"fn_ucCollSetGetColliderPriority(hCollSet));" + newline(conditions) + b"                " + clear)

    for getter, kind in (
        (b"wIndex = fn_ucCollSetGetColliderType(_hCollSet);", b"TYPE"),
        (b"*p_stDstVect = fn_stCollSetGetColliderVector(_hCollSet, wIndex);", b"VECTOR"),
    ):
        # Preserve the enclosing if/else, including the native null-vector fallback.
        queries = replace(queries, getter, b"{ " + getter + newline(queries) +
            b"\t\t\t  if (p_SuperObjPerso==hNewSuperObjPerso) "
            b"oso_rebound_get(p_SuperObjPerso,_hCollSet,OSO_RB_" + kind + b",wIndex); }")
    return procedures, conditions, queries

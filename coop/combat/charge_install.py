"""Install Rhop charge observers and the host's stale pilot contact gates."""
from pathlib import Path


def guard_contacts(proc, cond):
    # Keep the original argument evaluation and the unconditional C66 drain.
    write = b"        if (!oso_impact_write(p_SuperObjPerso,hNewSuperObjPerso,hCollSet,"
    read = b"                if (*p_lValue) oso_rebound_consume(p_SuperObjPerso,hCollSet,"
    if (proc.count(write) != 1 or cond.count(read) != 1 or
            b"oso_charge_stale_write(" in proc or b"oso_charge_stale_read(" in cond):
        raise ValueError("Missing, ambiguous or patched charge contact gate")
    proc = proc.replace(write, b"""        if (ucPriority==100 && oso_charge_stale_write(
            p_SuperObjPerso,hNewSuperObjPerso,hCollSet,p_stTree)) return p_stTree;
""" + write)
    cond = cond.replace(read, b"""                if (*p_lValue && fn_ucCollSetGetColliderPriority(hCollSet)==100 &&
                    oso_charge_stale_read(p_SuperObjPerso,hCollSet,p_stTree)) *p_lValue=0;
""" + read)
    return proc, cond


def install(src):
    edits = {}

    def after(unit, marker, extra):
        path = src / unit
        data = edits[path] if path in edits else path.read_bytes()
        if data.count(marker) != 1 or extra in data:
            raise ValueError(f"Missing, ambiguous or patched charge site in {unit}: {marker!r}")
        edits[path] = data.replace(marker, marker + b"\n" + extra)

    pool, proc, cond, func = "GAM/Always.c", "AI/Procedur.c", "AI/Cond.c", "AI/Function.c"
    header = b'#include "../oso_razor_charge.h"'
    query = "AI/Functio1.c"
    for unit in (pool, proc, cond, query):
        after(unit, b'#include "../oso_razor_rebound.h"', header)
    after(func, b"extern void oso_jano_contact_spawn(void *,void *,void *);", header)
    after(pool, b"void fn_vLastDesinitAlwaysStructure(void)\n{", b"    oso_razor_flight_reset();")
    for index, indent in ((b"i", b"            "), (b"ulRank", b"    ")):
        after(pool, b"oso_jano_contact_forget(" + index + b");",
              indent + b"oso_charge_forget(" + index + b");")
    args = b"(p_SuperObjPerso,p_SuperObjPersoGenerated,p_stTree);"
    after(func, b"oso_jano_contact_spawn" + args, b"                    oso_charge_spawn" + args)

    # Mirror only accepted native writes, before the next operand is evaluated.
    for field in (b"TYPE,(int)(unsigned char)stParam.uParam.cValue", b"VECTOR,wIndex", b"REAL,wIndex"):
        args = (b"(p_SuperObjPerso,hNewSuperObjPerso,hCollSet,oso_previous,ucPriority,OSO_RB_" + field)
        after(proc, b"oso_rebound_field" + args + b");", b"            oso_charge_field" + args + b",p_stTree);")
    args = b"(p_SuperObjPerso,hCollSet,fn_ucCollSetGetColliderPriority(hCollSet)"
    after(cond, b"if (*p_lValue) oso_rebound_consume" + args + b");",
          b"                oso_charge_consume" + args + b",!!*p_lValue,p_stTree);")
    edits[src / proc], edits[src / cond] = guard_contacts(edits[src / proc], edits[src / cond])
    after(query, b"wIndex = fn_ucCollSetGetColliderType(_hCollSet);",
          b"              if (p_SuperObjPerso==hNewSuperObjPerso) "
          b"oso_charge_type(p_SuperObjPerso,_hCollSet,wIndex,p_stTree);")
    # Only F45 can attest a contact, not a procedure or another subtraction.
    after(func, b"extern int oso_combat_begin(void *, void *, int, unsigned);",
          b"extern int oso_combat_begin_at(void *,void *,int,unsigned,void *);")
    pre, tail = edits[src / func].split(b"case eFunc_SubAndGetHitPoints:")
    sub, post = tail.split(b"case eFunc_GetHitPointsMax:")
    call = b"oso_combat_begin(p_SuperObjPerso, oso_target, 1, oso_amount)"
    if sub.count(call) != 1:
        raise ValueError("Missing or ambiguous F45 damage call")
    sub = sub.replace(call, b"oso_combat_begin_at(p_SuperObjPerso,oso_target,1,oso_amount,p_stTree)")
    edits[src / func] = (pre + b"case eFunc_SubAndGetHitPoints:" + sub +
                         b"case eFunc_GetHitPointsMax:" + post)

    setter = b"fn_vStandardGameSetCustomBits(hStdGame, ulCurrentBits);"
    path = src / proc
    boundary = b"  case eProc_ChangeManyCustomBits:"
    single, bulk = edits[path].split(boundary)
    if single.count(setter) != 1 or bulk.count(setter) != 1:
        raise ValueError("Unexpected one/many custom-bit setters")
    single = single.replace(setter, setter + b"""
      if (ulMask==OSO_CH_READY || ulMask==OSO_CH_DOWN)
          oso_charge_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                         fn_ulStandardGameGetCustomBits(hStdGame));""")
    bulk = bulk.replace(setter, setter + b"""
      if (ulBitMask & (OSO_CH_READY|OSO_CH_DOWN))
          oso_charge_bit(NULL,hNewSuperObjPerso,NULL,0,0);""")
    edits[path] = single + boundary + bulk
    after(proc, b"AI_v_InternalChangeComportProcedure(p_SuperObjPerso, 1,"
          b"AI_M_p_stGetReflex(p_stMind),       p_stReflexComport, 0);",
          b"    oso_charge_phase(p_SuperObjPerso,p_stNext);")
    name = "oso_razor_charge.h"
    (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)

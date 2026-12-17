"""Install last, after the actor and pool hooks in the generated checkout."""
from pathlib import Path


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    path = src / "GAM/Always.c"
    header = Path(__file__).with_name("oso_inert_helpers.h")
    dest = src / header.name
    data = path.read_bytes()
    if dest.exists() or b"oso_inert_" in data:
        raise ValueError("Existing or partial inert helper hook")

    signature = b"void fn_vKillAllAlwaysInNonActiveSectors(void)"
    condition = b"              (fn_eStandardGameGetInitFlagWhenOutOfZone(p_stAlwaysEngObj->h_StandardGame)"
    retire = b"            fn_vKillEngineObjectOrAlwaysByPointer(p_stAlwaysEngObj);"
    anchors = (b'#include "../oso_actors.h"', signature, condition, retire,
               b"        if (*p_hGenerator == NULL)")
    if any(data.count(a) != 1 for a in anchors) or not all(
            data.index(a) < data.index(b) for a, b in zip(anchors, anchors[1:])):
        raise ValueError("Missing or ambiguous native Always cleanup pass")

    nl = b"\r\n" if b"\r\n" in data else b"\n"
    data = data.replace(signature, b'#include "../oso_inert_helpers.h"' + nl + signature)
    # Share the existing kill and post-kill slot handling, including all
    # combat, actor and pool retirement callbacks.
    data = data.replace(condition, nl.join((
        b"#ifdef RAYMAN2_NO_PROTECTION",
        b"              oso_inert_helper(hAlwaysSuperObject,p_stAlwaysEngObj,p_hGenerator) ||",
        b"#endif",
        condition)))
    dest.write_bytes(header.read_bytes())
    path.write_bytes(data)

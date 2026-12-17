"""Install last on an instrumented disposable checkout, for both roles."""
from pathlib import Path
import sys


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = Path(__file__).with_name("oso_seat_departure.h")
    dest = src / header.name
    edits = {}
    if dest.exists():
        raise ValueError("Seat departure already installed")

    def replace(name, old, new):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_departure_" in edits[path] or b"oso_seat_departure.h" in edits[path]:
                raise ValueError(f"Existing departure hooks in {name}")
        data = edits[path]
        nl = b"\r\n" if b"\r\n" in data else b"\n"
        old = old.replace(b"\n", nl)
        if data.count(old) != 1:
            raise ValueError(f"Missing or ambiguous departure hook in {name}: {old[:60]!r}")
        edits[path] = data.replace(old, new.replace(b"\n", nl))

    # Keep the byte-checked director and actor headers intact. Route just
    # Always.c's declaration and single pre-apply call through the adapter.
    actors = (src / "oso_actors.h").read_bytes()
    if actors.count(b"oso_chair_prepare(") != 2 or actors.count(
            b"oso_chair_prepare(&oso_native,&frame)") != 1:
        raise ValueError("Unexpected chair batch boundary")
    anchor = b'#include "../oso_actors.h"'
    replace("GAM/Always.c", anchor, b"#define oso_chair_prepare oso_departure_prepare\n" +
            anchor + b"\n#undef oso_chair_prepare")
    anchor = b"    oso_actor_teardown();"
    replace("GAM/Always.c", anchor,
            b"    { extern void oso_departure_close(void); oso_departure_close(); }\n" + anchor)
    anchor = b"        { extern void oso_director_reset(void); oso_director_reset(); }"
    replace("GAM/Engine.c", anchor,
            b"        { extern void oso_departure_close(void); oso_departure_close(); }\n" + anchor)
    anchor = b'#include "../oso_director.h"'
    replace("GAM/GameEng.c", anchor, anchor + b'\n#include "../oso_seat_departure.h"')
    anchor = b"        oso_actor_tick(hMainChar);"
    replace("GAM/GameEng.c", anchor, anchor + b"\n        oso_departure_applied();")
    anchor = b"extern int oso_cinematic_hold(void *);"
    replace("GAM/ia_dnm.c", anchor, anchor + b"\nextern int oso_departure_staged(void *);")
    anchor = b"!oso_cinematic_hold(p_stSuperObj)"
    replace("GAM/ia_dnm.c", anchor, anchor + b" && !oso_departure_staged(p_stSuperObj)")

    anchor = b"                hCharacter2=oso_clark_zone(p_SuperObjPerso,hCharacter1,hCharacter2,ucChannelNumber);"
    replace("AI/Cond.c", anchor, anchor + b"""
            /* The native operand always has priority. */""")
    anchor = b"""            else
                *p_lValue = (long)FALSE;
        }
        if (eCondId==eCond_CollidePersoZDDNoWithPerso)
            oso_clark_detected(p_SuperObjPerso,hCharacter2,*p_lValue!=0);"""
    replace("AI/Cond.c", anchor, b"""            else
                *p_lValue = (long)FALSE;
            if (eCondId==eCond_CollidePersoZDDNoWithPerso) {
                extern int oso_departure_contact(void *,void *,void *,unsigned,void *);
                oso_clark_detected(p_SuperObjPerso,hCharacter2,*p_lValue!=0);
                if (!*p_lValue) *p_lValue=oso_departure_contact(p_SuperObjPerso,hCharacter1,
                        hCharacter2,ucChannelNumber,p_stTree);
            }
        }""")
    anchor = b"extern int oso_direct_step(void *,void *);"
    replace("AI/Intell.c", anchor, anchor + b"""
extern void *oso_departure_site;
extern int oso_departure_step(void *,void *);""")
    anchor = b"    if (p_SuperObjPerso==oso_direct_controller && !oso_direct_step(p_SuperObjPerso,p_stTree)) {"
    replace("AI/Intell.c", anchor, b"""    if (p_stTree==oso_departure_site && !oso_departure_step(p_SuperObjPerso,p_stTree)) {
        M_Full_GetSetParam_ActionReturn(p_stValue,C_TREE_FINISHED);
        return p_stTree;
    }
""" + anchor)
    anchor = b"            oso_director_change(oso_target, oso_reflex, p_stIntelOrReflex, oso_old);"
    replace("AI/Procedur.c", anchor, b"""            extern void oso_departure_change(void *,int,void *,void *);
""" + anchor + b"""
            oso_departure_change(oso_target,oso_reflex,p_stIntelOrReflex,oso_old);""")
    dest.write_bytes(header.read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])

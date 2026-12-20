"""Pair 25 PC source overlay. Return bytes; the caller owns the destination."""
from pathlib import Path

HEADER = "oso_manual_board.h"


def insert(data, anchor, code, before=False):
    key = anchor.encode("ascii")
    if data.count(key) != 1:
        raise ValueError(f"manual board: missing, ambiguous or patched anchor {anchor!r}")
    eol = b"\r\n" if key+b"\r\n" in data else b"\n"
    extra = code.encode("ascii").replace(b"\n", eol)
    return data.replace(key, extra+eol+key if before else key+eol+extra)


def shared(read):
    ride=read("actors/oso_shell_ride.h")
    death=read("life/oso_death_health.h")
    if b"OSO_MANUAL_BOARD" in ride+death:
        raise ValueError("manual board shared headers already installed")
    ride=insert(ride,"    OsoStand floor;",
        "#ifdef OSO_MANUAL_BOARD\n    unsigned manual_guest,manual_zero;\n#endif",True)
    # A dead #1 cannot yield the ordinary twelve grounded, living ticks.
    # On a normal handback release the private copies where they were staged.
    ride=insert(ride,"    if (s->phase==OSO_SHELL_LANDING && !s->awaiting_loss &&",
        """#ifdef OSO_MANUAL_BOARD
    if (s->phase==OSO_SHELL_LANDING && s->manual_zero && s->handback &&
        !s->crash && !s->awaiting_loss && g_stEngineStructure.g_hMainActor==s->hero &&
        !g_stEngineStructure.g_hNextMainActor && !oso_std(s->hero)->ucHitPoints) {
        /* No living floor source: resume guests in place, never clone a corpse. */
        oso_shell_idle(s);
        return 0;
    }
#endif""",True)
    return {
        "actors/oso_shell_ride.h":ride,
        "life/oso_death_health.h": insert(death,
            "    if (!so || actor!=so || !main || g_stEngineStructure.g_hNextMainActor ||",
            "#ifdef OSO_MANUAL_BOARD\n    if (!i && oso_manual_zero(actor)) return oso_deaths[0].st;\n#endif", True),
    }


def kit_headers(root):
    return shared(lambda path: (root/path).read_bytes())


def overlay(src):
    gam, intel, func = "GAM/GameEng.c", "AI/Intell.c", "AI/Function.c"
    edits = {HEADER: Path(__file__).with_name(HEADER).read_bytes()}
    ride, death = [(src/file).read_bytes() for file in ("oso_shell_ride.h", "oso_death_health.h")]
    if b"OSO_MANUAL_BOARD" not in ride+death:
        extra = shared(lambda path: (src/Path(path).name).read_bytes())
        edits.update({Path(k).name: v for k,v in extra.items()})
    elif b"manual_guest,manual_zero" not in ride or b"oso_manual_zero(actor)" not in death:
        raise ValueError("partial manual board installation")
    g = (src/gam).read_bytes()
    f = (src/func).read_bytes()
    ai = (src/intel).read_bytes()
    if b"oso_manual_" in g+f+ai or b"OSO_MANUAL_BOARD" in g:
        raise ValueError("manual board hooks already installed")
    astro = b'#include "../oso_astro_board.h"' in g
    if astro != (b"p_SuperObjTarget=oso_astro_board_range(" in f):
        raise ValueError("partial P267 installation")
    g = insert(g, '#include "../oso_checkpoint.h"',
        "#ifdef RAYMAN2_REGRESS\n#define OSO_MANUAL_BOARD 1\nstatic int oso_manual_zero(void *);\n#endif", True)
    edits[gam] = insert(g,'#include "../oso_whale.h"','#include "../oso_manual_board.h"')
    router = "astro_board" if astro else "carmen"
    edits[func] = insert(f,
        f"            p_SuperObjTarget=oso_{router}_range(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);",
        """            extern void *oso_manual_range(void *,void *,void *,void *);
            p_SuperObjTarget=oso_manual_range(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);""")
    edits[intel] = insert(ai, "            if (oso_routed<0) {",
        """#ifdef RAYMAN2_REGRESS
            if (!oso_routed && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries &&
                (!cNRule || cNRule==2 || cNRule==3)) {
                extern int oso_manual_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                           AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
                oso_routed=oso_manual_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue);
            }
#endif""", True)
    return edits

"""Increment after P278 and P283. Return bytes only; caller chooses the scratch tree."""
from pathlib import Path

HEADER = "oso_manual_crash.h"


def insert(data, anchor, code, before=False):
    key = anchor.encode("ascii")
    if data.count(key) != 1:
        raise ValueError(f"manual crash: missing or ambiguous {anchor!r}")
    eol = b"\r\n" if key+b"\r\n" in data else b"\n"
    extra = code.encode("ascii").replace(b"\n", eol)
    return data.replace(key, extra+eol+key if before else key+eol+extra)


def shared(read):
    ride, death = "actors/oso_shell_ride.h", "life/oso_death_health.h"
    r, d = read(ride), read(death)
    if (b"manual_guest,manual_zero" not in r or b"oso_manual_zero(actor)" not in d or
            b"OSO_MANUAL_CRASH" in r+d):
        raise ValueError("requires P283 shared headers exactly once before P294")
    r = insert(r, "    OsoStand floor;", """#ifdef OSO_MANUAL_CRASH
    unsigned loss_seat,loss_wait,loss_release;
    unsigned long loss_socket,loss_clock;
    HIE_tdstSuperObject *loss_driver;
    AI_tdstNodeInterpret *loss_rule;
#endif""", True)
    r = insert(r, "            g_stEngineStructure.g_hNextMainActor==s->hero;", """#ifdef OSO_MANUAL_CRASH
        if (s->awaiting_loss && s->manual_zero && oso_shell_vehicle()==actor &&
            s->pilot>1 && s->pilot<=4 && oso_shell_alive(s->pilot-1)) {
            /* The pilot is cleared when Always observes the main swap. */
            s->loss_seat=s->pilot;
            s->loss_driver=oso_player_actor(s->pilot);
            s->loss_socket=s->generation[s->pilot-1];
        }
#endif""")
    r = insert(r, "    if (s->phase==OSO_SHELL_LANDING && actor==s->shell) s->awaiting_loss=0;",
        """#ifdef OSO_MANUAL_CRASH
    if (s->phase==OSO_SHELL_LANDING && s->manual_guest && s->awaiting_loss &&
        actor==s->shell && r->from==20 && r->to==19 && oso_shell_behavior(actor,p,1))
        s->loss_release=1;
#endif""", True)
    r = insert(r, "    return actor && s->crash && oso_shell_active() &&",
        """#ifdef OSO_MANUAL_CRASH
    /* A repeat notification by the death that predated boarding cannot
     * stand in for the shell's delayed placement callback. */
    if (s->manual_zero && actor==s->hero) return 0;
#endif""", True)
    r = insert(r, "    if (s->phase==OSO_SHELL_LANDING && !s->awaiting_loss &&",
        """#ifdef OSO_MANUAL_CRASH
    /* I19 has no rules or schedule. Only its actual edge releases a
     * declined loss, on the next seat frame, at the guests' own positions. */
    if (s->phase==OSO_SHELL_LANDING && s->loss_release && !s->awaiting_loss &&
        g_stEngineStructure.g_hMainActor==s->hero && !g_stEngineStructure.g_hNextMainActor) {
        oso_shell_idle(s);
        return 0;
    }
#endif""", True)
    d = insert(d, "    return p->st==oso_death_target(i,p->actor);",
        """#ifdef OSO_MANUAL_CRASH
    if (!i && p==oso_deaths && oso_manual_crash_zero(p->actor)) return 1;
#endif""", True)
    return {ride:r, death:d}


def kit_headers(root):
    return shared(lambda path: (root/path).read_bytes())


def overlay(src):
    gam, func, act = "GAM/GameEng.c", "AI/Function.c", "AI/ActMain.c"
    g, f, a = [(src/name).read_bytes() for name in (gam,func,act)]
    if (b"oso_manual_board.h" not in g or b"oso_astro_survivor.h" not in g or
            b"oso_manual_crash" in g+f+a):
        raise ValueError("apply once, after P278 and P283")
    result = {HEADER:Path(__file__).with_name(HEADER).read_bytes()}
    flags = [b"OSO_MANUAL_CRASH" in (src/name).read_bytes()
             for name in ("oso_shell_ride.h","oso_death_health.h")]
    if not any(flags):
        changes = shared(lambda path: (src/Path(path).name).read_bytes())
        result.update({Path(k).name:v for k,v in changes.items()})
    elif not all(flags):
        raise ValueError("partial P294 headers")
    g = insert(g, "#define OSO_MANUAL_BOARD 1",
               "#define OSO_MANUAL_CRASH 1\nstatic int oso_manual_crash_zero(void *);")
    result[gam] = insert(g, '#include "../oso_manual_board.h"', '#include "../oso_manual_crash.h"')
    result[act] = insert(a, "      oso_mine_loss_wait(p_SuperObjPerso,p_stTree,lTimer); }",
        """#ifdef RAYMAN2_REGRESS
    { extern void oso_manual_crash_wait(void *,void *,long);
      oso_manual_crash_wait(p_SuperObjPerso,p_stTree,lTimer); }
#endif""")
    result[func] = insert(f, "    case eFunc_GetHitPoints:",
        """#ifdef RAYMAN2_REGRESS
        if (!g_ucIsInMacro && g_ucNRule==1) {
            extern void *oso_manual_crash_target(void *,void *,void *);
            p_stObject=oso_manual_crash_target(p_SuperObjPerso,p_stTree,p_stObject);
        }
#endif""")
    return result

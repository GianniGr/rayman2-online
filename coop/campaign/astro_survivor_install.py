"""Increment after P267. Source splices and installed overlay both return bytes only."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
HEADER = "oso_astro_survivor.h"
SHARED = ("actors/oso_shell_ride.h", "life/oso_death_health.h",
          "checkpoint_state/oso_survivors.h", "campaign/oso_mounted_finish.h")


def splice(data, anchor, replacement):
    key = anchor.encode("ascii")
    if data.count(key) != 1:
        raise ValueError(f"missing/ambiguous P278 anchor: {anchor[:70]}")
    eol = b"\r\n" if key+b"\r\n" in data else b"\n"
    return data.replace(key, replacement.encode("ascii").replace(b"\n", eol))


def shared(read):
    ride, death, survivors, finish = SHARED
    edits = {name: read(name) for name in SHARED}
    if any(b"OSO_ASTRO_SURVIVOR" in data for data in edits.values()):
        raise ValueError("P278 headers already present")

    def add(name, anchor, code, before=True):
        extra = "#ifdef OSO_ASTRO_SURVIVOR\n"+code+"\n#endif"
        edits[name] = splice(edits[name], anchor, extra+"\n"+anchor if before else anchor+"\n"+extra)

    add(ride, "    OsoStand floor;", """    unsigned astro,astro_request,astro_cap;
    unsigned long astro_socket;
    HIE_tdstSuperObject *astro_driver;
    unsigned astro_relief,astro_relief_cap;
    unsigned long astro_relief_socket;
    HIE_tdstSuperObject *astro_relief_driver;""")
    add(death, "    return p->st==oso_death_target(i,p->actor);",
        "    if (!i && p==oso_deaths && oso_astro_zero(p->actor)) return 1;")
    add(survivors, "    strcpy(p->next,name);", "    if (!oso_astro_caller(caller)) return;")
    add(survivors, "    unsigned i,alive;", "    int astro=0;")
    key = "    if (fixed!=p->fixed || adult!=p->main) return 0;"
    edits[survivors] = splice(edits[survivors], key, """    if (fixed!=p->fixed || adult!=p->main) {
#ifdef OSO_ASTRO_SURVIVOR
        if (p->fixed!=oso_std(p->main) || !oso_astro_departure(p->main,adult,target)) return 0;
        astro=1;
#else
        return 0;
#endif
    }""")
    key = "                if (d->finale || oso_death_target(i,s->actor)!=s->st) return 0;"
    edits[survivors] = splice(edits[survivors], key, """                if (d->finale || oso_death_target(i,s->actor)!=s->st) {
#ifdef OSO_ASTRO_SURVIVOR
                    if (i || d->finale || !astro || s->actor!=adult) return 0;
#else
                    return 0;
#endif
                }""")
    add(finish, "    s->phase=MF_NEAR;", "    if (!wp && !oso_astro_finish(0)) return 0;")
    add(finish, "    s->refs++;", """    if (s->map==19 && !oso_astro_finish(s->refs ? 2 : 1)) {
        oso_finish_reject();
        return obj;
    }""")
    add(finish, "    return oso_finish_current(s,actor,1) && oso_finish_pair_ok(s) &&",
        "    if (s->map==19 && !oso_astro_finish(2)) return 0;")
    add(finish, "    s->phase=ok && map==62 ? MF_REQUEST : MF_SPENT;",
        "    if (map==19 && oso_ride.astro) oso_ride.astro_request=ok;", False)
    return edits


def kit_headers(root):
    """Apply once to the four shared source files to keep peer_check byte parity."""
    return shared(lambda name: (root/name).read_bytes())


def overlay(src):
    """On a pair-25 + P267 scratch tree, or after installing the merged kit."""
    gam, intel = "GAM/GameEng.c", "AI/Intell.c"
    g, ai = (src/gam).read_bytes(), (src/intel).read_bytes()
    if b"oso_astro_dead_rule" in ai or b"OSO_ASTRO_SURVIVOR" in g or not (src/"oso_astro_board.h").is_file():
        raise ValueError("requires P267 exactly once, before P278")
    edits = {HEADER: (HERE/HEADER).read_bytes()}
    flags = [b"OSO_ASTRO_SURVIVOR" in (src/Path(name).name).read_bytes() for name in SHARED]
    if not any(flags):
        changes = shared(lambda name: (src/Path(name).name).read_bytes())
        edits.update({Path(k).name: v for k, v in changes.items()})
    elif not all(flags):
        raise ValueError("partial P278 headers")
    key = '#include "../oso_checkpoint.h"'
    g = splice(g, key, """#ifdef RAYMAN2_REGRESS
#define OSO_ASTRO_SURVIVOR 1
static int oso_astro_zero(void *);
static int oso_astro_caller(void *);
static int oso_astro_departure(void *,void *,const char *);
static int oso_astro_finish(int);
#endif
"""+key)
    key = '#include "../oso_astro_board.h"'
    edits[gam] = splice(g, key, key+'\n#include "../oso_astro_survivor.h"')
    key = "    ucDepthInit = p_stTree->ucDepth;"
    ai = splice(ai, key, key+"""
#ifdef RAYMAN2_REGRESS
    if (ucDepthInit==1 && g_ucNRule==1 && p_stTree->eType==E_ti_Procedure &&
        p_stTree->uParam.lValue==eProc_FixePositionPerso) {
        extern int oso_astro_pose(HIE_tdstSuperObject *,AI_tdstNodeInterpret *);
        if (oso_astro_pose(p_SuperObjPerso,p_stTree)) {
            p_stTree+=7;
            goto ComputeActionReturn;
        }
    }
#endif""")
    key = "            if (oso_routed<0) {"
    edits[intel] = splice(ai, key, """#ifdef RAYMAN2_REGRESS
            if (!oso_routed && !g_ucIsInMacro && ucIndTabAction>=ucTableNbEntries &&
                (cNRule==0 || cNRule==2 || cNRule==3)) {
                extern int oso_astro_dead_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                              AI_tdstNodeInterpret *,AI_tdstGetSetParam *);
                oso_routed=oso_astro_dead_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue);
            }
#endif
"""+key)
    return edits

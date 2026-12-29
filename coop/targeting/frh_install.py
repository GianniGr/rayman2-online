"""Install last, on the shared combat targeting header and ordinary AI dispatcher."""

TARGET = "oso_targeting.h"
AI = "AI/Intell.c"
HOST = b"#if defined(RAYMAN2_REGRESS) && !defined(OSO_CONTACT_GUEST)\n"


def edits():
    # Only the integrated combat header supplies the FRH declarations. The
    # standalone targeting and Bast gunner readers have no rules engine.
    anchor = b"static int oso_gunner_candidate(int);\n"
    yield TARGET, anchor, anchor + HOST + b"""#define OSO_FRH_TARGETING 1
static int oso_frh_filter(HIE_tdstSuperObject *);
static int oso_frh_candidate(int);
#endif
"""
    anchor = b"        int gunner=oso_guard_standard(oso_std(so)) || oso_water_gunner(so);\n"
    yield TARGET, anchor, anchor + HOST + b"        int frh=oso_frh_filter(so);\n#endif\n"
    anchor = b"            if (gunner && !oso_gunner_candidate(i+1)) continue;\n"
    yield TARGET, anchor, HOST + b"""            if (frh && !oso_frh_candidate(i+1)) { ++present; continue; }
#endif
""" + anchor
    anchor = b"static int oso_frh_candidate(int);\n"
    yield TARGET, anchor, anchor + b"static int oso_guard_mixed(HIE_tdstSuperObject *);\n"
    anchor = b"        int frh=oso_frh_filter(so);\n"
    yield TARGET, anchor, anchor + b"        int mixed=gunner && oso_guard_mixed(so);\n"
    anchor = b"            if (gunner && !oso_gunner_candidate(i+1)) continue;\n"
    yield TARGET, anchor, HOST + b"""            if (mixed) {
                if (!oso_frh_candidate(i+1)) continue;
            } else
#endif
""" + anchor
    anchor = b"            if (gunner) oso_gunner_react(so,slot);\n"
    yield TARGET, anchor, HOST + b"""            if (gunner && slot>1) oso_gunner_react(so,slot);
#else
""" + anchor + b"#endif\n"
    # Retain the original guest dispatcher and non-regression path verbatim.
    for anchor in (
        b"""extern AI_tdstNodeInterpret *oso_collapse_rule(HIE_tdstSuperObject *,AI_tdstIntelligence *,
                                              AI_tdstNodeInterpret *,AI_tdstGetSetParam *,int);
""",
        b"""                p_stTree=oso_collapse_rule(p_SuperObjPerso,p_stIntelligence,p_stTree,&stValue,
                                            ucIndTabAction<ucTableNbEntries);
""",
    ):
        host = anchor.replace(b"oso_collapse_rule", b"oso_frh_rule")
        yield AI, anchor, HOST + host + b"#else\n" + anchor + b"#endif\n"


def project(units, reverse=False):
    out = dict(units)
    if not units[TARGET].startswith(b"#define OSO_COMBAT_TARGETING 1\n"):
        raise ValueError("Install FRH after combat")
    for name, old, new in (reversed(list(edits())) if reverse else edits()):
        raw = out[name]
        if raw.count(old) != 1 or raw.count(new) != int(reverse):
            raise ValueError(f"{name}: missing, duplicate or conflicting FRH hook: {old!r}")
        out[name] = raw.replace(new, old) if reverse else raw.replace(old, new)
    for name in (TARGET, AI):
        baseline = (out if reverse else units)[name]
        if b"oso_frh_" in baseline or b"OSO_FRH_" in baseline:
            raise ValueError(f"{name}: unexpected FRH hooks")
    return out


def install(src):
    units = {n: (src / n).read_bytes() for n in (TARGET, AI)}
    for name, data in project(units).items():
        (src / name).write_bytes(data)

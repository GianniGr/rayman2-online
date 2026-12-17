"""Offline x86 check. python -B campaign/jano_travel_fixture.py [read-only kit root]"""
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else HERE.parent
BASE = ROOT / "campaign"
sys.path.insert(0, str(ROOT))
from campaign.jano_choice_profiles import CAST, DIGEST, NAME, fixed, scripts
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, nodes
from qa.ski_profiles import Script, node
from targeting.check_jano import verify as attacks
from quest_install import travel


def retail():
    data = read_level(levels(), NAME, {NAME: DIGEST})
    scripts(data, fixed(read_level(levels(), "Fix.sna")))
    attacks(data)
    boss, movie = (Script(data, c[:5], *c[6:]) for c in (CAST[0], CAST[4]))
    boss.field(24, 174, 2)
    movie.field(1, 88, 8)
    wp = movie.ptr(movie.ptr(movie.mem+8)+88)
    require(wp == 0xfae5b and movie.ptr(movie.ptr(movie.mem+4)+88) == wp, "reward WP")
    dispatch = boss.macro(0)
    stages = dict(zip((*range(12, 22), 24), (0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 67)))
    for (behavior, stage), i in zip(stages.items(), (3, 11, 19, 27, 35, 42, 50, 58, 66, 74, 82)):
        nodes(data, dispatch+8*(i-2), (1, 4), (11, 24), (12, stage), (0, 8),
              (4, 69), (28, boss.target(behavior)))
    nodes(data, boss.rule(17)+8*23, (4, 69), (28, boss.target(24)))
    nodes(data, boss.rule(19)+8*6, (2, 11), (11, 24), (12, 9))
    nodes(data, boss.rule(19)+8*18, (4, 69), (28, boss.target(5)))
    nodes(data, boss.rule(20)+8*2, (2, 11), (11, 24), (12, 10))
    nodes(data, boss.rule(21)+8, (1, 74), (23, 0x1a22d8), (26, 0x79367c0))
    nodes(data, boss.rule(21)+8*31, (4, 69), (28, boss.target(22)))
    nodes(data, boss.rule(22)+8*4, (4, 69), (28, boss.target(23)))
    nodes(data, boss.rule(23), (5, 0), (12, 20000), (4, 343), (12, 135), (12, 1), (4, 86))

    def point(addr):
        return "{" + ",".join(hex(x) for x in struct.unpack_from("<5I", data, addr)) + "}"

    def span(start, end):
        return "{" + ",".join("{%d,%d,%#x}" % node(data, i) for i in range(start, end, 8)) + "}"

    rows = []
    counts = {7: 0, 17: 0}
    for behavior in (*range(12, 20), 24):
        rules = data[boss.table+12*(behavior-1)+8]
        for r in range(1, rules+1):
            at = start = boss.rule(behavior, r)
            while data[at+6]:
                _, kind, fn = node(data, at)
                if kind == 3 and fn in counts:
                    xy = fn == 7
                    if xy:
                        nodes(data, at+8, (23, 0x1a22d8))
                    else:
                        nodes(data, at-16, (2, 24), (23, 0x1a22d8))
                        require(node(data, at+8)[1] == 26, "literal WP")
                    require(node(data, at+16)[1] == 13, "literal comparison")
                    sample = span(at-(8 if xy else 24), at+24)
                    vertex = "{0}" if xy else point(boss.ptr(at+8))
                    rows.append(f"{{{behavior},{stages[behavior]},{rules},{r},{(at-start)//8+2},"
                                f"{fn},{vertex},{sample}}},")
                    counts[fn] += 1
                at += 8
    require(counts == {7: 2, 17: 22}, "chase predicate inventory")
    print("PASS PC #41 dispatch, 22 F17 + 2 F7, distinct I23 Mapmonde; #65 F17 -> P194 cast", flush=True)
    return ("static Site chase[]={\n" + "\n".join(rows) + "\n};\n"
            f"static Site reward={{3,0,1,1,6,17,{point(wp)},"
            f"{span(movie.rule(3)+8, movie.rule(3)+56)}}};\n")


def harness():
    # Extend the P194 cast fixture with the actual eligibility and node readers.
    original = (BASE/"test_jano_choice.c").read_text()
    code = original[:original.index("    edge(65,3,4,1);")] + "}\n"
    code += original[original.index("static void step("):original.index("static void finish(")]
    code = code.replace("AI_tdstComport c[9]", "AI_tdstComport c[24]")
    code = code.replace("char *p_cDsgMemBuffer;", "char *p_cDsgMemBuffer,*p_cDsgMemBufferInit;")
    code = code.replace("unsigned eType;", """unsigned eType,ucDepth;
    union { long lValue; float xValue; void *m_hWayPoint,*p_stEngObjValue; } uParam;""")
    code = code.replace("*p_stCurrentComport;", "*p_stCurrentComport; void *p_stCurrentSchedule;")
    code = code.replace("Std st;", "Std st; void *hGlobalMatrix;")
    code = code.replace("const char *szLevelName;", "int xDemoMode; const char *szLevelName;")
    code = code.replace("actor(41,15,18,1,1,1)", "actor(41,15,18,24,30,179)")
    code = code.replace("tmpfile()", 'fopen("drivers.test","w+b")')
    code = re.sub(r"static unsigned oso_campaign_live\(unsigned playing\).*",
                  "static unsigned oso_campaign_live(unsigned);", code)
    code = code[:code.index("static struct Actor *oso_ly_find")] + """
enum { C_AlwaysObjectType=1000, E_ti_PersoRef=23, eDsgVarType_WayPoint=8, eDsgVarType_Float=7 };
static void *oso_vulca_live,*terminal;
static unsigned fresh;
static unsigned oso_fresh_clones(void) { return fresh; }
static unsigned oso_combat_roster(void) { return live; }
static unsigned oso_campaign_deaths(void) { return life.dead; }
static int oso_hero_terminal(void *actor) { return actor==terminal; }
static const char *fn_szFindPersonalTypeNameOfPersonalType(long id) {
    switch (id+1) {
""" + "".join(f'    case {c[1]}: return "{c[4]}";\n' for c in CAST) + """
    default: return NULL;
    }
}
""" + code[code.index("static char sample"): ]
    helpers = []
    for name, functions in (
        ("director", ("campaign_live", "comport_id")),
        ("morb_change", ("morb_hero",)), ("ly_rescue", ("ly_find", "ly_mind", "ly_rule")),
        ("clark_movie", ("clark_ready", "clark_ray", "clark_wp", "clark_radius", "clark_nodes")),
        ("temple_movie", ("tm_arg", "tm_ref")), ("vulca_movie", ("vulca_free",)),
    ):
        text = (BASE/f"oso_{name}.h").read_text()
        for fn in functions:
            helpers.append(re.search(r"^static [^\n]*oso_"+fn+r"\([^;]*?\n\{.*?^\}", text, re.S|re.M)[0])
    return code.replace("static char sample", "\n".join(helpers)+"\nstatic char sample")


def main():
    samples = retail()
    with tempfile.TemporaryDirectory(dir=HERE.parent) as tmp:
        work = Path(tmp)
        (work/"retail.inc").write_text(samples)
        (work/"cast.inc").write_text(harness())
        choice = (BASE/"test_jano_choice.c").read_text().replace("tmpfile()", 'fopen("drivers.test","w+b")')
        (work/"choice.c").write_text(choice)
        flags = (f'cl /nologo /std:c11 /W3 /WX /utf-8 /D_CRT_SECURE_NO_WARNINGS /I. '
                 f'/I"{HERE}" /I"{BASE}" /I"{ROOT}/actors"')
        commands = []
        commands += [flags+' choice.c', 'choice.exe', flags+f' "{HERE}/test_jano_travel.c"', 'test_jano_travel.exe']
        setup = os.environ.get("VCVARS32", r"C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat")
        (work/"check.cmd").write_text('@echo off\ncall "'+setup+'"\n' +
            "".join(c+'\nif not "%errorlevel%"=="0" exit /b 1\n' for c in commands))
        subprocess.run(["cmd", "/d", "/c", "check.cmd"], cwd=work, check=True,
                       env=dict(os.environ, TEMP=tmp, TMP=tmp, SDL_AUDIO_DRIVER="dummy", SDL_AUDIODRIVER="dummy"))


if __name__ == "__main__":
    main()

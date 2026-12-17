"""Offline x86 reproduction. The reference kit and PC levels are read-only."""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT))
from qa.grapple_script import read_level, matches
from world.lum_inventory import actors, Script


def retail():
    name = "Astro_10/Astro_10.sna"
    sha = "992470c3228f6532c720b5288c46824652a67c9c3420ff350c632437e429473a"
    game = Path(json.loads((ROOT/"patched/local.json").read_bytes())["gog"])
    data = read_level(game.parent/"Data/World/Levels", name, {name: sha})
    a, b = [v for v in actors(data)[0] if v.uid in (14, 35)]
    assert (a.std, a.family, a.model, a.name) == (0x194d, 11, 13, "fhf_ObusKiVole")
    assert (b.std, b.family, b.model, b.name) == (0x60c1, 12, 19, "MIC_FinDeMap_Normale")
    shell, s = Script(data, a), Script(data, b)
    assert shell.size == 190 and len(shell.fields) == 46 and shell.fields[32] == (183, 0, 0)
    matches(data, 0x9b5df, (4, 83), (0, 11))
    matches(data, 0x9b637, (2, 11), (11, 32), (12, 1))
    assert s.size == 15 and s.w(s.buf) == s.w(a.std+12)
    assert struct.unpack_from("<ffBBB", data, s.buf+4) == (12., 0., 1, 240, 145)
    assert [data[s.table+12*i+8] for i in range(3)] == [1, 8, 1]
    assert s.p(s.rule(1)+21*8) == s.table+24 and s.p(s.rule(3)+15*8) == s.table+12
    assert (s.rule(3), s.rule(2, 2)) == (0xa1feb, 0xa1c53)
    matches(data, s.rule(3), (2, 11), (11, 5), (3, 3), (11, 0), (0, 0), (1, 6),
            (11, 5), (11, 1), (0, 8), (2, 24), (23, 0x1b4e54), (4, 174),
            (12, 17), (12, 1), (4, 69))
    matches(data, s.rule(2, 2), (0, 0), (1, 4), (11, 2), (12, 145), (0, 8),
            (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (12, 1005),
            (12, 1), (4, 86))
    assert data.startswith(b"mapmonde\0", s.p(s.rule(2, 2)+12*8))
    # Check all selectors and lack of an I2 rearm, including the save preamble.
    for r, value in enumerate((30, 145, 12, 125, 225, 235, 240, 185), 1):
        start = s.rule(2, r)
        matches(data, start+(56 if r == 1 else 0), (0, 0), (1, 4), (11, 2), (12, value))
        for i in range(32):
            v, _, depth, tag = struct.unpack_from("<IHBB", data, start+8*i)
            if not depth:
                assert tag == 8
                break
            assert tag not in (28, 29) and (tag, v) != (4, 69)
        else:
            raise AssertionError("unterminated dispatch")
    # Pass typed operands and depths, replacing ALL relocated references.
    lines = []
    for i, (offset, kind, save) in enumerate(s.fields):
        lines += [f"fields[{i}].ulOffsetInDsgMem={offset}; fields[{i}].eDsgVarTypeId={kind};"
                  f" fields[{i}].eSaveType={save};"]
    for label, site, count in (("range", s.rule(3), 16), ("dispatch", s.rule(2, 2), 14)):
        for i in range(count):
            v, _, depth, kind = struct.unpack_from("<IHBB", data, site+8*i)
            target = f"{label}[{i}]"
            if kind in (20, 23, 28):
                arg = {("range", 10): "p_stEngObjValue=objects+7",
                       ("range", 15): "pComport=states+1",
                       ("dispatch", 7): "p_stEngObjValue=objects+6",
                       ("dispatch", 12): 'szString="mapmonde"'}[label, i]
            else:
                arg = f"lValue={v}"
            lines += [f"{target}.eType={kind}; {target}.ucDepth={depth}; {target}.uParam.{arg};"]
    print("PASS PC Astro_10", sha, "#14 d32; #35 I3r1 -> I2r2, 145 / 1005 / mapmonde", flush=True)
    return "\n".join(lines)


def extract(raw, name):
    raw = raw.replace(b"\r\n", b"\n")
    match, = re.finditer(rb"^[a-zA-Z_][\w *]*\b" + name.encode() + rb"\([^;{}]*\)\s*\{", raw, re.M)
    return raw[match.start():raw.index(b"\n}", match.end())+2] + b"\n"


def run(work, fixed):
    src = ROOT/"patched/Rayman2.exe/src"
    code = (src/"AI/Intell.c").read_bytes()
    assert fixed
    for role in ("client", "patched"):
        tree=ROOT/role/"Rayman2.exe/src"
        assert (tree/"oso_shell_interrupt.h").read_bytes()==(HERE/"oso_shell_interrupt.h").read_bytes()
        assert (tree/"AI/Intell.c").read_bytes().count(b"if (oso_shell_interrupt(")==1
    (work/"native.inc").write_bytes(
        extract((src/"AI/StrIntel.c").read_bytes(), "fn_ucChangeComportIntell") +
        extract(code, "fn_ucIntelligenceRulesEngine") +
        extract((src/"AI/Procedur.c").read_bytes(), "fn_p_stSetBooleanInArray"))
    exe = work/("fixed.exe" if fixed else "baseline.exe")
    subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                    "/DRAYMAN2_STANDALONE", "/DNO_STRICT", "/Dinline=__inline",
                    "/DOSO_P217="+str(int(fixed)), "/I", work, "/I", ROOT/"actors",
                    "/I", ROOT/"campaign", "/I", src, "/I", src.parent/"include",
                    HERE/"test_shell_interrupt.c", "/Fe:"+exe.name], cwd=work, check=True)
    result = subprocess.run([exe], cwd=work, timeout=15)
    assert result.returncode == (0 if fixed else 17), result.returncode
    if fixed:
        for file in ("actors/test_shell_ride.c", "campaign/test_shell_exit.c"):
            test = work/(Path(file).stem+".exe")
            subprocess.run(["cl", "/nologo", "/std:c11", "/D_CRT_SECURE_NO_WARNINGS",
                            ROOT/file, "/Fe:"+test.name], cwd=work, check=True)
            subprocess.run([test], cwd=work, check=True, timeout=15)
            print("PASS x86", file, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    args = cli.parse_args()
    if not os.environ.get("VSCMD_ARG_TGT_ARCH"):
        vs = Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat"
        for line in subprocess.check_output(f'call "{vs}" >nul && set', shell=True,
                                            text=True, errors="replace").splitlines():
            k, _, v = line.partition("=")
            if k:
                os.environ[k] = v
    if os.environ["VSCMD_ARG_TGT_ARCH"] != "x86" or not __debug__:
        raise SystemExit("Use x86 MSVC and enable assertions")
    with tempfile.TemporaryDirectory(dir=HERE.parent) as tmp:
        os.environ["TEMP"] = os.environ["TMP"] = tmp
        work = Path(tmp)
        (work/"retail.inc").write_text(retail(), encoding="ascii")
        run(work, True)

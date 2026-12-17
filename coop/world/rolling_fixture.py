"""MSVC x86 fixture against freshly installed interpreter bodies.

Run python -B -m world.rolling_fixture from a configured kit with base.tar.
No game process, renderer, or writes to the configured build trees.
"""
import os
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile

import install
from world.rolling_install import splices


def extract(src, out, groups):
    with out.open("wb") as stream:
        for name, functions in groups:
            data = (src / name).read_bytes().replace(b"\r\n", b"\n")
            for fn in functions.split():
                pattern = rb"^[a-zA-Z_][\w *]*\b" + fn.encode() + rb"\([^;{}]*\)\s*\{"
                (match,) = re.finditer(pattern, data, re.M)
                start = match.start()
                stream.write(data[start:data.index(b"\n}", start)+2] + b"\n")


def installed_source(work):
    root = install.KIT
    names = {}
    exec((root / "refresh.py").read_text().split("check_only =")[0], names)
    with tarfile.open(root / "base.tar") as tar:
        for name in names["names"] + ["Rayman2.exe/src/AI/ActTable.c", "Rayman2.exe/src/AI/StrIntel.c",
                                      "Rayman2.exe/src/GAM/HitPts.c"]:
            (work / name).parent.mkdir(exist_ok=True, parents=True)
            (work / name).write_bytes(tar.extractfile(name).read())
    install.setup(work, True)
    return work / "Rayman2.exe/src"


def run(work, src=None):
    root = install.KIT
    if src is None:
        src = installed_source(work)
    try:
        splices(src)
    except ValueError:
        pass
    else:
        raise AssertionError("duplicate rolling installation accepted")
    extract(src, work / "helpers.inc", (
        ("oso_mushroom.h", "oso_mushroom_table oso_mushroom_mind oso_mushroom_private oso_mushroom_live"),
        ("oso_bast_barrel.h", "oso_bast_fields"),
        ("oso_razor_charge.h", "oso_charge_serial"),
        ("oso_morb_change.h", "oso_morb_hero"),
        ("oso_life.h", "oso_live_support"),
    ))
    extract(src, work / "native.inc", (
        ("AI/StrIntel.c", "fn_ucChangeComportIntell"),
        ("AI/ActMain.c", "fn_p_stFrozenWaitInit fn_ucFrozenWait"),
        ("AI/Keyword.c", "fn_p_stSkipThenElseParameter fn_p_stIfKeyWord fn_p_stElseKeyWord"),
        ("AI/Intell.c", "fn_p_stSwapNextParameter fn_p_stSwapNextParameter2 fn_p_stSkipThisArgument "
                        "fn_p_stEvalKeyWord fn_p_stEvalPersoRef fn_p_stEvalMacro fn_ucComputeActionNextPerso "
                        "fn_p_stComputeActionStartPerso fn_p_stEvalMetaAction fn_ucIsThereAnotherCommand "
                        "fn_ucGetActionReturn oso_mushroom_eval fn_p_stIntelligenceEvalTreeEngine"),
    ))
    inc = root / "patched/Rayman2.exe/include"
    subprocess.run(["cl", "/nologo", "/TC", "/std:c11", "/W3", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                    "/DRAYMAN2_REGRESS", "/DRAYMAN2_STANDALONE", "/DNO_STRICT", "/Dinline=__inline",
                    "/I", work, "/I", src, "/I", inc, Path(__file__).with_name("test_rolling.c"),
                    "/Fe:rolling.exe"], cwd=work, check=True)
    subprocess.run([work / "rolling.exe"], cwd=work, check=True)


if __name__ == "__main__":
    if not os.environ.get("VSCMD_ARG_TGT_ARCH"):
        vs = Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat"
        for row in subprocess.check_output(f'call "{vs}" >nul && set', shell=True,
                                           text=True, errors="replace").splitlines():
            name, sep, value = row.partition("=")
            if name and sep:
                os.environ[name] = value
    if os.environ["VSCMD_ARG_TGT_ARCH"] != "x86":
        raise SystemExit("Use an MSVC x86 developer shell")
    with tempfile.TemporaryDirectory(dir=install.KIT) as temp:
        run(Path(temp))

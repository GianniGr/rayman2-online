"""Assemble the private Windows mod from a clean pair. Never walk an install."""
import hashlib
import json
from pathlib import Path
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from qa import peer_check
from wgl import pad_sdk

EXE = "build/Release/Rayman2.exe"
DLL = "client/build/Release/DLL/GliGL3vf.dll"
NAME = "OpenSpace-Coop"
NET = "__init__ campaign checkpoints cinematics fixed_lums flow generated_lums health_transfer host host_slots menu_host menu_server party permanent_unlocks progress protocol reconnect server wipe".split()


def cmd(action):
    return ("""@echo off
setlocal
cd /d "%~dp0" || exit /b 1
title OpenSpace ACTION
python -I -c "import sys; sys.exit(sys.version_info < (3,8))" >nul 2>nul
if not errorlevel 1 goto python
py -3 -I -c "import sys; sys.exit(sys.version_info < (3,8))" >nul 2>nul
if not errorlevel 1 goto py
echo Install Python 3.8 or later and enable Add to PATH.
pause
exit /b 1
:python
python -E -s -B launch.py ACTION %*
goto done
:py
py -3 -E -s -B launch.py ACTION %*
:done
set "result=%errorlevel%"
if not "%result%"=="0" pause
if "ACTION"=="setup" if "%result%"=="0" pause
exit /b %result%
""".replace("ACTION",action).replace("\n","\r\n")).encode("ascii")


def subset(source, start, end):
    return source[source.index(start):source.index(end, source.index(start))]


def privacy_input(name, raw):
    # Only the reviewed standalone crash prompts contain this public repository slug.
    if name == "play.py" and hashlib.sha256(raw).hexdigest() == "10e29b3043c1d3aea5da86131b1856d952272efbfcfacde46a35a910b622e96c":
        return raw.replace(b"GianniGr/rayman2-online", b"")
    return raw


def package():
    if peer_check.main(["local"]):
        raise RuntimeError("Stale builds")
    report = json.loads((ROOT/"buildlogs/coop-result.json").read_text())
    if not report["passed"] or not report["build"]:
        raise RuntimeError("Run the clean build and offline suite first")
    files = {path:(ROOT/path).read_bytes() for path in
             ["play.py", "campaign/reviewed.rules", DLL] + ["net/"+n+".py" for n in NET]}
    if hashlib.sha256(files[DLL]).hexdigest() != report.get("renderer_sha256"):
        raise RuntimeError("Renderer missing from build report or changed after verification")
    if b"OSO_ResizeCanvas" not in files[DLL]:
        raise RuntimeError("Expected the borderless resize entry point")
    pad = "client/build/Release/SDL3.dll"
    files[pad] = (ROOT / pad).read_bytes()
    if hashlib.sha256(files[pad]).hexdigest() != pad_sdk.DLL_SHA:
        raise RuntimeError("Wrong SDL3 gamepad runtime")
    mapper = "client/build/Release/map_pad.exe"
    files[mapper] = (ROOT / mapper).read_bytes()
    if hashlib.sha256(files[mapper]).hexdigest() != report.get("mapper_sha256"):
        raise RuntimeError("Controller mapper changed after build")
    files["Controllers.cmd"] = (ROOT / "Controllers.cmd").read_text().replace("\n", "\r\n").encode("ascii")
    files["SDL3-LICENSE.txt"] = (ROOT / "client/oso-pad/LICENSE.txt").read_bytes()
    files.update({n:(ROOT/"private_kit"/n).read_bytes() for n in ("launch.py","START-HERE.txt")})
    files.update({name+".cmd":cmd(name.lower()) for name in ("Setup","Server","Play")})
    runtime = (ROOT/"runtime.py").read_text()
    runtime = runtime.replace(subset(runtime, "        if not (root / \"local.json\")", "        game = Path"), "")
    runtime = runtime.replace(subset(runtime, "def enable_diagnostics", "def main("), "")
    runtime = runtime.replace(subset(runtime, "        if os.environ.get(\"OSO_DIAG\")", "        if not hasattr"), "")
    files["runtime.py"] = runtime.encode()
    compare = (ROOT/"qa/peer_check.py").read_text()
    files["compatibility.py"] = (compare.split("ROOT =")[0] + "from net.campaign import installed_levels\n" +
                                 subset(compare, "SHARED =", "def native_files")).encode()
    for tree in ("patched","client"):
        path = tree+"/"+EXE
        binary = (ROOT/path).read_bytes()
        if hashlib.sha256(binary).hexdigest() != report["executable_sha256"][tree]:
            raise RuntimeError("Binary changed after build")
        files[path] = binary
        files[tree+"/tools/run.py"] = (ROOT/"private_kit/run.py").read_bytes()
        original = (ROOT/tree/"tools/regress.py").read_text(encoding="utf-8")
        launch = subset(original, "import argparse\n", "def read_suite(")
        launch = launch.replace(subset(launch,"    if run.WINDOWS and not os.environ", "    exe = run.build_sandbox"),
                                '    if not os.environ.get("R2_RUN_BOX"):\n        raise RuntimeError("No private folder")\n')
        launch += subset(original, "def main():", '    u = sub.add_parser("suite")')
        launch += "    return do_run(ap.parse_args())\n"
        files[tree+"/tools/regress.py"] = launch.encode()
    for name, raw in files.items():
        if name.endswith(".py"):
            compile(raw, name, "exec")
        scan = privacy_input(name, raw).lower()
        for value in ("users\\", "users/", "onedrive", "gog galaxy", '"/im"', "gianni", "personal repos"):
            if any(value.encode(enc) in scan for enc in ("utf-8","utf-16le")):
                raise RuntimeError("Unexpected local reference in " + name + " " + value)
    files["checksums.json"] = json.dumps({k:hashlib.sha256(v).hexdigest() for k,v in files.items()},
                                          indent=2, sort_keys=True).encode()
    path = ROOT/"buildlogs"/(NAME+".zip")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, payload in sorted(files.items()):
            z.writestr(NAME+"/"+name, payload)
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None or len(z.namelist()) != len(files):
            raise RuntimeError("Archive verification failed")
    print(path, len(files), "files", path.stat().st_size, hashlib.sha256(path.read_bytes()).hexdigest())


if __name__ == "__main__":
    package()


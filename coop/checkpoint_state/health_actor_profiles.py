"""Build and run the standalone native OHP1 actor fixture in disposable storage."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
SCRATCH = HERE.parent / "buildlogs" / "p78-actors"


def compiler_env(work):
    env = dict(os.environ, TEMP=str(work), TMP=str(work), TMPDIR=str(work))
    if os.name == "nt" and not shutil.which("cl"):
        setup = Path(os.environ["ProgramFiles"]) / (
            "Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat")
        if setup.is_file():
            lines = subprocess.check_output(
                f'call "{setup}" >nul && set', shell=True, cwd=work,
                env=env, text=True, errors="replace")
            for line in lines.splitlines():
                name, sep, value = line.partition("=")
                if name and sep:
                    env[name.upper()] = value
    return env


def main():
    SCRATCH.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=SCRATCH) as scratch:
        work = Path(scratch)
        env = compiler_env(work)
        for name in ("oso_health_transfer.h", "oso_health_actors.h", "test_health_actors.c"):
            shutil.copyfile(HERE / name, work / name)
        cl = shutil.which("cl", path=env.get("PATH"))
        if cl:
            cmd = [cl, "/nologo", "/std:c11", "/W4", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                   "test_health_actors.c", "/Fe:actors.exe"]
        else:
            cmd = [os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                   "test_health_actors.c", "-o", "actors.exe"]
        subprocess.run(cmd, check=True, cwd=work, env=env)
        subprocess.run([str(work / "actors.exe")], check=True, cwd=work, env=env)


if __name__ == "__main__":
    main()

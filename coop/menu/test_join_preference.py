"""Offline Win32 menu check. In an x86 MSVC prompt run:
python -B menu/test_join_preference.py [path to kit with a refreshed client]
"""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent


def main(base):
    client = base / "client"
    src = client / "Rayman2.exe/src"
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    with tempfile.TemporaryDirectory(dir=HERE) as tmp:
        work = Path(tmp)
        env.update(TEMP=tmp, TMP=tmp)
        gam = work / "GAM"
        gam.mkdir()
        shutil.copyfile(src / "GAM/GAM_advset.c", gam / "GAM_advset.c")
        shutil.copyfile(src / "oso_net.h", work / "oso_net.h")
        for header in ("oso_destination.h", "oso_host_menu.h", "oso_text_input.h", "oso_menu.h"):
            source = HERE / header
            shutil.copyfile(source if source.exists() else base / "menu" / header, gam / header)
        exe = work / "test.exe"
        flags = ["cl", "/nologo", "/O2", "/Gy", "/D_CRT_SECURE_NO_WARNINGS", "/Dinline=__inline",
                 "/DNO_STRICT", "/DWIN32", "/D_DLL_COMPILATION_MODE", "/DUSE_GLI_DX6", "/DUSE_GLI_HW",
                 "/DRAYMAN2_ADVANCED_SETTINGS", "/DRAYMAN2_REGRESS", "/DRAYMAN2_HIGH_FRAMERATE",
                 "/DRAYMAN2_WIDESCREEN", "/DRAYMAN2_RUMBLE", "/I" + str(gam),
                 "/I" + str(client / "Rayman2.exe/include"), "/I" + str(client / "GliDX6vf.dll/include")]

        def build(*defines):
            subprocess.run([*flags, *defines, "/c", gam / "GAM_advset.c"], cwd=work, env=env, check=True)
            subprocess.run([*flags, *defines, HERE / "test_join_preference.c", "user32.lib",
                            "/Fetest.exe", "/link", "/OPT:REF"], cwd=work, env=env, check=True)

        def run(mode, **extra):
            subprocess.run([exe, mode], cwd=work, env=dict(env, **extra), check=True)

        build("/DOSO_WGL_GAMEPAD")
        ini = work / "test-join-Ω.ini"
        ini.write_bytes(b"[Client]\r\nWindowed=1\r\n[Graphics]\r\nBloom=0\r\n")
        run("submit")
        saved = ini.read_bytes()
        assert b"LastJoinIP=192.168.100.200" in saved
        assert b"Windowed=1" in saved and b"Bloom=0" in saved and b"Port=" not in saved
        for case in ("host", "edit", "missing", "active"):
            run(case)
        for key in ("R2_REGRESS_OUT", "R2_REGRESS_INPUT", "OSO_DEMO_WINDOW", "OSO_DIR"):
            run("script", **{key: "1"})
        assert ini.read_bytes() == saved
        run("manual-loopback")
        assert b"LastJoinIP=127.0.0.1" in ini.read_bytes()
        for ip in ("", "0.0.0.0", "1.2.3", "1.2.3.4:5", "01.2.3.4", "256.0.0.1",
                   "192.168.100.200x", "192.168.100.200" + "0" * 50, "ı.2.3.4"):
            ini.write_text("[Client]\nLastJoinIP=" + ip + "\n", encoding="utf-16")
            run("invalid")
        ini.write_bytes(saved)
        build()  # headless build, even with an explicit settings profile
        run("script")
        assert ini.read_bytes() == saved
    print("PASS Join Game profile: restart, edit, host, isolation and malformed addresses")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else HERE.parent)

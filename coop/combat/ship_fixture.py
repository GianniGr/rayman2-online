"""Offline PC profile + baseline/overlay checks. Run with python -B."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

KIT = Path(__file__).resolve().parents[1]
BASE = KIT
sys.path.insert(0, str(BASE))

from qa.mask_profiles import levels
from qa.grapple_script import read_level, require
from qa.razor_rebound_profiles import projectile
from qa.ski_profiles import check
from world.lum_inventory import Script, actors, images


def retail():
    base = levels()
    projectile(read_level(base, "Fix.sna"))
    require(not (base / "Bunker").exists(), "Review Bunker on this version")
    maps = {"Batam_10", "Batam_20", "Boat01", "Boat02", "Astro_00", "Astro_10"}
    for level, data, digest in images(base):
        if level not in maps:
            continue
        maps.remove(level)
        roster, models = actors(data)
        pirates = [a.uid for a in roster if models[a.model] in
                   {"MIC_SbireNinja", "FRH_sbire_gnak", "ARG_SimpleSbire", "OLD_SBIRE_alarm"}]
        require(pirates == ([22] if level == "Astro_00" else []), level)
        if level == "Astro_10":
            guns = [a for a in roster if models[a.model] == "MIC_Tir_Starwars"]
            require([a.uid for a in guns] == [15, 16, 17, 30], "Emitter roster")
            for a in guns:
                s = Script(data, a)
                check(data, s.rule(2), (1, 0, 0), (2, 1, 54), (3, 0, 12))
                check(data, s.rule(2)+28*8, (3, 2, 24), (4, 0, 12), (4, 4, 232),
                      (5, 12, 10), (5, 12, 2))
        if level != "Astro_00":
            continue
        require(digest == "f84a395dcfac981606e442fb8457b8c8b54a35e4c20502f1982d74b9859fd7fd",
                "Unrecognized Astro_00 image")
        by_id = {a.uid:a for a in roster}
        a, shell = by_id[22], by_id[14]
        require((a.family, a.model, a.name, models[a.model]) ==
                (16, 19, "MIC_SbireNoir", "MIC_SbireNinja") and
                data.startswith(b"pirate_sbire\0", a.std+124) and
                data[a.std+33:a.std+36] == b"\3\3\3" and data[a.std+41] == 0x4a,
                "Pirate identity, saved pool or AlwaysActive flags")
        s = Script(data, a)
        require((shell.family, shell.model, shell.name) == (11, 13, "MIC_ObusViolent")
                and s.fields[0] == (0, 9, 0) and s.w(s.buf) == s.w(shell.std+12)
                and s.w(a.std+36) == 0xa002, "Pirate -> shell link or visibility bits")
        check(data, s.rule(1), (1, 0, 0), (2, 1, 49), (3, 11, 0),
              (1, 0, 8), (2, 4, 85), (3, 11, 0))
        intel = s.w(s.p(s.model))
        check(data, s.rule(1, 2)+5*8, (1, 4, 69), (2, 28, intel+9*12))
        check(data, s.rule(10)+2*8, (1, 4, 0), (2, 0, 11), (2, 12, 15),
              (1, 4, 6), (2, 0, 11), (2, 12, 15),
              (1, 4, 175), (2, 12, 0x8a100), (2, 12, 0xa000))
        macros = s.p(s.model+12)
        for rule in (s.rule(4, 3), s.rule(6, 2)):
            check(data, rule, (1, 39, s.w(macros)+5*8), (0, 8, 0))
        damage = s.p(s.p(s.p(macros)+5*8))
        check(data, damage, (1, 0, 0), (2, 1, 66), (1, 0, 8))
        check(data, damage+28*8, (2, 4, 5), (3, 0, 11), (3, 3, 19), (4, 3, 207),
              (5, 12, 0), (2, 0, 1), (3, 3, 43), (4, 0, 11),
              (2, 0, 8), (3, 4, 69), (4, 28, intel+7*12))
        check(data, s.rule(8)+2*8, (1, 4, 84), (2, 11, 0))
    require(not maps, "Missing ship maps")
    print("PASS six retail rosters, Fix projectile P232/233/234, Astro_00 #22 I1/I10, "
          "I4/I6 -> macro[5] -> I8 #14, Astro_10 four emitters", flush=True)


def toolchain(tmp):
    env = dict(os.environ, TEMP=str(tmp), TMP=str(tmp))
    if not shutil.which("cl"):
        vs = Path(os.environ["ProgramFiles"]) / "Microsoft Visual Studio"
        vc = max(vs.glob("*/*/VC/Tools/MSVC/*/bin/Hostx64/x86/cl.exe")).parents[3]
        sdk = Path(os.environ["ProgramFiles(x86)"]) / "Windows Kits/10"
        inc = max(sdk.glob("Include/*/ucrt/stdio.h")).parents[1]
        lib = sdk / "Lib" / inc.name
        env["PATH"] = str(vc / "bin/Hostx64/x86") + ";" + env["PATH"]
        env["INCLUDE"] = ";".join(str(p) for p in (vc/"include", inc/"ucrt", inc/"shared", inc/"um"))
        env["LIB"] = ";".join(str(p) for p in (vc/"lib/x86", lib/"ucrt/x86", lib/"um/x86"))
    return env


def test(work, overlay):
    def src(path):
        return KIT/path if overlay and (KIT/path).exists() else BASE/path

    def function(path, start):
        text = path.read_text(encoding="latin1")
        begin = text.index(start)
        return text[begin:text.index("\n}", begin)+2] + "\n"

    for file in ("combat/test_authority.c", "combat/oso_combat.h", "combat/oso_impact.h",
                 "scaling/oso_scaling.h", "scaling/oso_scale_types.h"):
        shutil.copyfile(src(file), work/Path(file).name)
    proxy = (BASE/"view/test_shell_proxy.c").read_text()
    proxy = proxy.replace("unsigned *h_3dData;", "unsigned *h_3dData; Standard *h_StandardGame;")
    (work/"test_shell_proxy.c").write_text(proxy)
    actions = function(src("world/oso_entities.h"), "int oso_world_guard_action(void *object)\n{")
    obj = BASE/"patched/Rayman2.exe/src/GAM/Objinit.c"
    actions += function(obj, "void __cdecl fn_vDesactiveAnObject(").replace("struct tdstEngineObject_ *",
                                                                           "tdstEngineObject *")
    (work/"ship_actions.inc").write_text(actions)
    print("OVERLAY" if overlay else "BASELINE", flush=True)
    env = toolchain(work)
    compiler = shutil.which("cl", path=env["PATH"])
    for name in ("test_ship", "test_ship_shell"):
        shutil.copyfile(KIT/f"combat/{name}.c", work/f"{name}.c")
        cmd = [compiler, "/nologo", "/std:c11", "/W3", "/D_CRT_SECURE_NO_WARNINGS",
               f"/DPATCHED={int(overlay)}", "/I"+str(work)]
        cmd += ["/I"+str(BASE/part) for part in ("combat", "scaling", "view", "world")]
        cmd += [f"{name}.c", "/link", "/INCREMENTAL:NO"]
        subprocess.run(cmd, check=True, cwd=work, env=env)
        subprocess.run([str(work/(name+".exe"))], check=True, cwd=work, env=env)
        if overlay:
            subprocess.run([str(work/(name+".exe")), "regression"], check=True, cwd=work, env=env)


if __name__ == "__main__":
    retail()
    with tempfile.TemporaryDirectory(dir=KIT) as folder:
        test(Path(folder), True)

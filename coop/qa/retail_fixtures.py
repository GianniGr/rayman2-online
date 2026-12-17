"""Verify script-dependent native hooks against the installed PC data."""
from pathlib import Path
import subprocess
import sys
import tempfile

from campaign import linked_fixtures
from world import air_profiles, cask_fixture, rolling_fixture, vent_profiles


ROOT = Path(__file__).resolve().parents[1]


def interpreter_checks(work):
    src = rolling_fixture.installed_source(work)
    rolling_fixture.run(work, src)
    cask_fixture.run(work, src)
    vent_profiles.fixture(work, src)
    subprocess.run([sys.executable, "-B", "-m", "world.island_profiles", "--fixture", work],
                   cwd=ROOT, check=True, timeout=60)
    rolling_fixture.extract(src, work / "island_keyword.inc", [("AI/Intell.c", "fn_p_stEvalKeyWord")])
    draw = (src / "HIE/HieDraw.c").read_text(encoding="latin1")
    start = draw.index("#ifdef RAYMAN2_REGRESS\n        extern float oso_island_zoom")
    end = draw.index("#endif", draw.index("if (camera) *camera=saved;", start))
    (work / "island_draw.inc").write_text(draw[start:end+6] + "\n")
    subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                    "/DRAYMAN2_REGRESS", "/DRAYMAN2_STANDALONE", "/DNO_STRICT", "/Dinline=__inline",
                    "/I", work, "/I", ROOT / "patched/Rayman2.exe/include",
                    ROOT / "world/test_island.c", "/Fe:island.exe"], cwd=work, check=True, timeout=60)
    subprocess.run([work / "island.exe"], cwd=work, check=True, timeout=30)
    air_profiles.verify(src, work)
    exe = work / "air.exe"
    subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/we4013", "/D_CRT_SECURE_NO_WARNINGS",
                    "/I" + str(work), str(ROOT / "world/test_air.c"), "/Fe:" + str(exe)],
                   cwd=work, check=True, timeout=60)
    subprocess.run([str(exe)], cwd=work, check=True, timeout=30)
    rows = (work / "air.log").read_text().splitlines()
    for kind in ("P92_M58", "P5_TYPE55"):
        if sum(f" {kind} " in row for row in rows) != 1:
            raise RuntimeError("Missing or repeated air operation: " + kind)
    if sum(" 2 6 P382_LUM " in row for row in rows) != 3:
        raise RuntimeError("Wrong number of bubble grants")


def main():
    linked_fixtures.main()
    for profile in ("world.collapse_profiles", "world.chase_profiles"):
        subprocess.run([sys.executable, "-B", "-m", profile, "--fixture"],
                       cwd=ROOT, check=True, timeout=90)
    for profile in ("campaign.clark_wall_profiles", "world.shaft_profiles", "world.water_barrel_profiles",
                    "world.earth_profiles", "world.rolling_profiles", "world.cask_profiles",
                    "world.morb_deck_profiles", "campaign.plum_relocation_profiles", "world.plum_expiry_fixture",
                    "world.carmen_profiles", "campaign.ski_recovery_profiles", "campaign.ski_movie_fixture",
                    "campaign.ski_rescue_fixture", "campaign.temple_movie_fixture",
                    "campaign.rodeo_movie_fixture", "campaign.vulca_movie_fixture",
                    "campaign.glob20_movie_fixture",
                    "campaign.learn_movie_fixture",
                    "campaign.opening_prompts_fixture"):
        subprocess.run([sys.executable, "-B", "-m", profile], cwd=ROOT, check=True, timeout=60)
    with tempfile.TemporaryDirectory() as tmp:
        interpreter_checks(Path(tmp))
        subprocess.run([sys.executable, "-B", "-m", "world.bast10_profiles", "--fixture", tmp],
                       cwd=ROOT, check=True, timeout=60)
        bast = Path(tmp) / "bast10.exe"
        subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/I" + tmp,
                        str(ROOT / "world/test_bast10.c"), "/Fe:" + str(bast)], cwd=tmp, check=True)
        subprocess.run([str(bast)], cwd=tmp, check=True, timeout=30)
        for area, name, flag in (("campaign", "teensie_escort", "--test"),
                                 ("campaign", "teensie_portal", "--test"),
                                 ("view", "bast_playback", "--fixture"),
                                 ("view", "scene_audio", "--fixture"),
                                 ("world", "whale", "--fixture")):
            exe = Path(tmp) / (name + ".exe")
            options = ["/W3", "/D_CRT_SECURE_NO_WARNINGS"] if name == "whale" else ["/W4"]
            if name == "scene_audio":
                options += ["/I", str(ROOT / "client/Rayman2.exe/include")]
            subprocess.run(["cl", "/nologo", "/std:c11", *options, "/WX",
                            str(ROOT / area / ("test_" + name + ".c")), "/Fe:" + str(exe)],
                           cwd=tmp, check=True)
            subprocess.run([sys.executable, "-B", "-m", area + "." + name + "_profiles", flag, str(exe)],
                           cwd=ROOT, check=True, timeout=60)


if __name__ == "__main__":
    main()

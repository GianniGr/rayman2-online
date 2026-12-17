"""Offline x86 developer shell: python -B -m campaign.ski_rescue_fixture."""
from pathlib import Path
import subprocess
import tempfile

from campaign.ski_movie_fixture import fixture
from qa import ski_profiles as ski
from qa.ski_entry import dialogue_layout

HERE = Path(__file__).resolve().parent


def retail():
    data = ski.image(ski.levels(), ski.PROFILES[0])
    scene = ski.Script(data, (0xd7f5, 55, 23, 31, "SDZ_THX"), 9, 4147, 120)
    dialogue_layout(ski.read_level(ski.levels(), "Fix.sna"), data, scene)
    cage = ski.Script(data, (0xd2b1, 54, 18, 22, "SDZ_Cage"), 8, 33, 9)
    ski.Script(data, (0xe48d, 57, 25, 33, "SDZ_Actor2"), 2, 72, 14)
    ski.check(data, cage.rule(7, 2)+7*8, (1, 4, 69), (2, 28, cage.target(8)))
    ski.check(data, scene.rule(6), (1, 0, 0), (2, 2, 24), (3, 11, 2), (3, 1, 75), (4, 12, 28))
    for field in [(2, 92, 9), (3, 96, 9), (4, 100, 9), (49, 2384, 5), (65, 2444, 9),
                  (83, 4128, 2), (96, 2520, 5), (110, 2608, 5)]:
        scene.field(*field)
    for slot in (4, 8):
        buf = scene.ptr(scene.mem+slot)
        ski.require(scene.word(buf+92) == scene.word(0xd2b1+12) and
                    scene.word(buf+100) == scene.word(0xe48d+12) and scene.word(buf+2384) == 1104,
                    "Wrong rescue cast or progression key")
    end = scene.rule(4, 3)
    ski.check(data, end+219*8, (10, 4, 67), (11, 23, ski.HERO), (11, 28, 0x2280c4c),
              (10, 4, 68), (11, 23, ski.HERO), (11, 28, 0x229023c))
    ski.check(data, end+938*8, (4, 4, 69), (5, 28, scene.target(2)))
    print("PASS Ski_10 retail break, cast, six waits, speaker bit, controller clear and handback",
          flush=True)


def part(file, start, stop):
    source = (HERE/file).read_text(encoding="utf-8")
    at = source.index(start)
    return source[at:source.index(stop, at+len(start))]


def main():
    retail()
    types = fixture().replace("a[51]", "a[60]").replace("Ski_60", "Ski_10")
    types += part("oso_clark_movie.h", "static HIE_tdstSuperObject *oso_clark_ray(",
                  "static int oso_clark_visit(")
    votes = part("oso_campaign.h", "static unsigned long oso_last_campaign_tick;",
                 "static void oso_campaign_wipe(")
    votes += part("oso_campaign.h", "static int oso_same_audience(", "/* Submap suffixes")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        (work/"rescue_types.h").write_text(types, encoding="utf-8")
        (work/"rescue_votes.h").write_text(votes, encoding="utf-8")
        subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/WX", "/utf-8",
                        "/D_CRT_SECURE_NO_WARNINGS", "/I.", str(HERE/"test_ski_rescue.c")],
                       cwd=work, check=True)
        subprocess.run([str(work/"test_ski_rescue.exe")], cwd=work, check=True)


if __name__ == "__main__":
    main()

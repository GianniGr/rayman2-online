"""Offline x86 fixture. python -B campaign/jail_recovery_fixture.py [--reference KIT]"""
import argparse
import ctypes
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace

KIT = Path(__file__).resolve().parents[1]


def presence(work):
    from net.server import LiveSeats

    seats = LiveSeats(4)
    peers = {}

    def connect(lease):
        i = lease.seat
        if not seats.identities[i-1]:
            seats.identities[i-1] = lease.generation
        peers[i] = SimpleNamespace(slot=i, lease=lease, token=b"fixture", name=b"P1",
                                   unconfirmed=None, lobby_local=False, cancel_handoff=lambda: None)
        assert seats.ready(lease, seats.snapshot().epoch)

    def snapshot(name):
        _, _, row, drivers = seats.driver_state(peers)
        (work/name).write_text(row + "\n", encoding="ascii")
        return drivers

    connect(seats.join())
    connect(seats.join())
    assert snapshot("party") == "3 1 2 0 0 1 2 0 0"
    seats.release(peers.pop(1))
    assert snapshot("hold") == "2 1 2 0 0 0 2 0 0"
    connect(seats.join())
    snapshot("late")
    _, lease, _ = seats.resume(b"fixture")
    connect(lease)
    assert snapshot("resume") == "7 1 2 4 0 3 2 4 0"
    peers[1].token = None
    seats.release(peers.pop(1))
    snapshot("vacant")
    connect(seats.join())
    snapshot("replace")
    (work/"four").write_text("15 1 2 3 4\n", encoding="ascii")


def archive(folder):
    from abilities.jail_route import definitions, audit_slide
    from qa.grapple_script import read_level
    from qa.mask_profiles import levels, nodes
    from qa.ski_profiles import Script

    base = levels()
    definitions(base)
    key = "Jail_20/Jail_20.sna"
    data = read_level(base, key, {key: "78fb4cade58406184f7f0dcc0ca3a705db0c87c65cc7fb0f10afed7d2154f6da"})
    movie = Script(data, (0x4b29, 18, 13, 14, "SUN_THX_Tuyo_Fin"), 9, 4147, 120)
    nodes(data, movie.rule(1, 4)+15*8, (4, 69), (28, movie.target(9)), (0, 9),
          (4, 69), (28, movie.target(3)))
    gate = ((1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6))
    nodes(data, movie.rule(3), (0, 3), *gate)
    nodes(data, movie.rule(9), (0, 0), (1, 0), *gate, (1, 45), (14, 0x199224))
    for behavior, lock, play in ((3, 207, 283), (9, 110, 186)):
        nodes(data, movie.rule(behavior)+lock*8, (2, 24), (11, 3), (4, 174), (12, 14), (12, 1),
              (2, 24), (11, 3), (4, 174), (12, 17), (12, 1))
        nodes(data, movie.rule(behavior)+play*8, (4, 69), (28, movie.target(4)))
    opening, pipe, *_ = sorted(folder.glob("*.trace"))
    assert "BOUNDARY 110 EXIT jail_20 0" in opening.read_text()
    trace = pipe.read_text().splitlines()
    events = ["AUTO 5214 END_SCENE 15 111", "EDGE 5376 Jail_20 1 0 0 0 41 39",
              "EDGE 5376 Jail_20 1 0 0 1 1 15", "EDGE 5873 Jail_20 18 13 14 0 1 3",
              "EDGE 6173 Jail_20 18 13 14 0 3 4", "AUTO 6173 SCENE 18 112",
              "BOUNDARY 7287 EXIT learn_10 0"]
    assert [r for r in trace if r in events] == events
    assert "Jail_20 7177 13 1 eProc_ChangeMap -1" in pipe.with_suffix(".trace.ai").read_text()
    assert (folder/"jail_20/exit-proof.txt").read_text().strip() == "7287 Jail_20 learn_10 0"
    with (folder/"frames.jsonl").open() as source:
        frames = list(map(json.loads, source))
    leader, _ = audit_slide(pipe, 5214, 7287, players=2, frames=frames)
    assert leader["arrival"] == 6280 and leader["status"] == "reached pipe end"
    point = next(row[3][0] for row in frames if row[0] == 6282)
    assert next(row[:3] for row in frames if row[0] == 7288) == [7288, "learn_10", 7288]
    distance = math.dist(point, (393.22, 321.30, 275.93))
    assert distance < 6
    print(f"Recorded uninterrupted: arm 5983, pre-lock {distance:.3f}, hold 6283-7287, Learn 7288")
    return distance


def headers(work, root):
    from campaign.ski_movie_fixture import fixture

    def part(name, start, end):
        path = KIT/name
        source = (path if path.exists() else root/name).read_text(encoding="utf-8")
        i = source.index(start)
        return source[i:source.index(end, i+len(start))]

    types = fixture().replace("Ski_60", "Jail_20")
    types = types.replace("void *p_stEngObjValue,*pComport;", "void *p_stEngObjValue,*pComport; char *szString;")
    types = types.replace("    Std st;", "    void *hGlobalMatrix; Std st;")
    types = types.replace("static unsigned oso_campaign_survivors(void) { return live; }", "")
    (work/"jail_types.h").write_text(types, encoding="utf-8")

    actors = "actors/oso_actors.h"
    clark = "campaign/oso_clark_movie.h"
    director = "campaign/oso_director.h"
    helpers = part(actors, "unsigned long oso_owner_id(unsigned index) {", "#ifdef RAYMAN2_REGRESS")
    helpers += part(actors, "void *oso_player_actor(int seat)\n{", "/* Encode the azimuth")
    helpers += part("actors/oso_driver_pad.h", "int oso_actor_key_state(", "/* Only P1's native")
    helpers += part("campaign/oso_morb_change.h", "static HIE_tdstSuperObject *oso_morb_hero(",
                    "static float oso_morb_square(")
    temple = "campaign/oso_temple_movie.h"
    helpers += part(temple, "static unsigned long oso_tm_now(", "static const OsoTempleSite *oso_tm_site(")
    helpers += part(temple, "static int oso_tm_ref(", "static int oso_tm_world_arg(")
    helpers += part(director, "static unsigned oso_campaign_live(", "/* Personal IDs")
    helpers += part(clark, "static int oso_clark_bit(", "/* Mirror only")
    helpers += part(clark, "static HIE_tdstSuperObject *oso_clark_ray(", "static int oso_clark_visit(")
    helpers += part(clark, "static int oso_clark_free(", "/* #109")
    helpers += part(clark, "static int oso_clark_wp(", "static float oso_clark_nearest_wp(")
    helpers += part("actors/oso_ski_ride.h", "static int oso_ski_fixed(", "static int oso_ski_bound(")
    # Only the scene/handback branches, without boss and finale dependencies.
    helpers += """static void oso_dispatch(const OsoRule *r) {
    const char *event=r->event; unsigned long token;
    if (0) {
""" + part(director, '    } else if (!strcmp(event,"SCENE")',
           '    } else if (!strcmp(event,"BOSS")') + '    } else assert(0);\n}\n'
    (work/"jail_helpers.h").write_text(helpers, encoding="utf-8")


def main():
    if not ctypes.windll.kernel32.SetPriorityClass(ctypes.c_void_p(-1), 64):
        raise OSError("Unable to select Idle priority")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, default=KIT)
    parser.add_argument("--evidence", type=Path, help="new-game-2p-appn95p7 plus installed PC definitions")
    args = parser.parse_args()
    root = args.reference.resolve()
    sys.path.insert(0, str(root))
    distance = archive(args.evidence) if args.evidence else 4.696
    with tempfile.TemporaryDirectory(dir=KIT) as temp:
        work = Path(temp)
        presence(work)
        headers(work, root)
        setup = Path(os.environ["ProgramFiles"])/"Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars32.bat"
        init = "" if os.getenv("VSCMD_ARG_TGT_ARCH") == "x86" else f'call "{setup}" >nul\nif errorlevel 1 exit /b 1\n'
        (work/"fixture.cmd").write_text(
            f'@echo off\n{init}'
            f'cl /nologo /std:c11 /W3 /WX /utf-8 /D_CRT_SECURE_NO_WARNINGS /I. '
            f'/I"{KIT}/campaign" /I"{root}/actors" "{KIT}/campaign/test_jail_recovery.c"\n'
            f'if errorlevel 1 exit /b 1\ntest_jail_recovery.exe {distance:.6f}\n')
        subprocess.run(["cmd", "/d", "/c", "fixture.cmd"], cwd=work, check=True,
                       creationflags=subprocess.IDLE_PRIORITY_CLASS,
                       env=dict(os.environ, TEMP=temp, TMP=temp))


if __name__ == "__main__":
    main()

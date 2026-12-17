"""Cold restart of a real diagnostic Ly rescue, separate from the Learn_60 exit.

python -B -m qa.ly_restart --record PATH_TO_LY_HANDOFF
python -B -m qa.ly_restart --audit PATH_TO_RESTART
"""
import argparse
import json
import math
from pathlib import Path
import tempfile

from qa import ly_handoff as ly
from qa.health_handoff import health
from qa.hub_destination import host_frames
from qa.learn30_exit import positions
from qa.ly_handoff import SOURCE, require, digest, one_file
from qa.progress_reload import restored_rows


def rescue(folder, binary):
    require(ly.checked_manifest(folder)["host_sha256"] == binary, "Different host builds")
    play = folder/"play"
    report = {}
    ly.partial_rescue(play, one_file(play, "*.trace"), report)
    slot = ly.Progress.for_campaign(play/"campaign.json", 1)
    label, record = slot.choice(SOURCE, 0xffffffff)
    require(label == "primary" and record and report["primary_save"] ==
            dict(tick=record[0], source="GRAPPLE") and
            (play/"checkpoint.log").read_text().splitlines()[-1] ==
            "CAPTURE "+record[1].decode().strip()+" GRAPPLE", "Missing automatic primary rescue")
    return record, report["rescue"]["world_bit_1095"]


def record(folder):
    folder = folder.resolve()
    binary = digest(ly.EXE)
    before, grant = rescue(folder, binary)
    run = Path(tempfile.mkdtemp(prefix="diagnostic-ly-cold-", dir=folder.parent))
    print("Evidence", run, flush=True)
    (run/ly.DIAGNOSTIC).write_text("Private Bast_22 GRAPPLE restore only. No campaign credit.\n")
    ly.copy_slot(folder/"play", run)
    (run/"source.json").write_text(json.dumps(dict(source=folder.name, tick=before[0], grant=grant,
        manifest=digest(folder/"handoff.json"), host=binary)))
    ly.capture(run, None, restart=True, rescue_restart=True)
    require(digest(ly.EXE) == binary, "Host changed")
    (run/"handoff.json").write_text(json.dumps(ly.inventory(run), indent=2))
    return run


def audit(run):
    run = run.resolve()
    require((run/ly.DIAGNOSTIC).is_file() and ly.inventory(run) ==
            json.loads((run/"handoff.json").read_bytes(), object_pairs_hook=ly.unique_fields),
            "Missing or changed restart recording")
    source = json.loads((run/"source.json").read_bytes(), object_pairs_hook=ly.unique_fields)
    folder = (run.parent/source["source"]).resolve()
    require(folder.parent == run.parent and folder.name == source["source"] and
            digest(folder/"handoff.json") == source["manifest"], "Invalid source")
    before, grant = rescue(folder, source["host"])
    base, row, state, _ = before
    play = folder/"play"
    require(source["tick"] == base and source["grant"] == grant and
            ly.committed(run).snapshot == ly.committed(play).snapshot and
            json.loads((run/"initial.json").read_bytes()) == ly.companions(play) == ly.companions(run),
            "Campaign identity or checkpoint changed")
    ly.supervisor(run, [f"Resuming host checkpoint {SOURCE} {base}",
                        f"CAMPAIGN 1 {SOURCE} {base+1}"], SOURCE)
    placement = row.decode().strip()
    require((run/"checkpoint.log").read_text().splitlines() ==
            [f"PREVIEW {placement} WORLD", "PREVIEW_STEP 1 READY", f"RESTORE {placement} WIPE"] and
            (run/"checkpoint-state.bin").read_bytes() == state and
            (run/"checkpoint.txt").read_bytes() == row and
            not (run/"checkpoint-state.entry").exists(), "Fallback or replacement placement")
    applied = [r for r in ly.rows(run/"checkpoint-state.log") if r[0] == "APPLIED"]
    values = ly.world_values(state)
    # On a new listener the OSC8 preview restores the fixed adult and does
    # not lend any prior guest's personal HP to a new connection.
    block = health(state[-60:-4])
    survey = (run/"survey.log").read_text().splitlines()
    require(survey[:4] == [f"OHP1 ENTRY {SOURCE} 1 0 0 0 " + " ".join(map(str, block.fixed)),
                          *(f"OHP1 UNMATCHED {SOURCE} 1 {s} {s} {s} 0 0 0 0" for s in (2, 3, 4))],
            "Missing fixed health or unexpected guest continuation")
    require(len(applied) == 1 and applied[0][1:4] == [SOURCE, str(base), "OSC8"]
            and applied[0][-1] == state[-4:][::-1].hex()
            and restored_rows(survey[4:], SOURCE) == values, "Wrong native World restore")
    trace = one_file(run, "*.trace")
    visit, = ly.parse_trace(trace.read_bytes())
    require(visit["level"] == SOURCE and not visit["boundary"] and
            not any(r[0] == "GRAPPLE_SAVE" for r in ly.rows(trace.with_suffix(".life.log"))),
            "Unexpected departure or repeated grant")
    channels = ly.host_channels(run)
    first, last = base+1, base+265
    ly.clocks(trace, SOURCE, base, max(channels[b"OWNERS"]))
    world, votes = ly.wire(run, channels, first, last, None, rescue_restart=True)
    require(world[first] == values and not any(v[-1] for v in votes), "Changed initial World or voted")
    with one_file(run, "*.world.log").open("rb") as stream:
        frames = list(host_frames(stream, first, last))
    require(len(frames) == last-base, "Truncated restart")
    expected = positions(before)
    jump, peak = [], 0
    for t, frame in enumerate(frames, first):
        state, extra = frame[b"STATE"], frame[b"EXTRA"]
        xyz = [tuple(map(float, s)) for s in (state[:3], state[4:], extra[1:4], extra[6:9])]
        keys = tuple(map(int, frame[b"KEYS"][:4]))
        require(keys in (ly.IDLE, (0, 16, 0, 0)), "Unexpected movement command")
        if t == first:
            require(all(math.dist(a, b) < .02 for a, b in zip(xyz, expected)), "Wrong CP2 poses")
        require(all(math.dist(xyz[i], expected[i]) < .2 for i in (0, 2, 3))
                and math.dist(xyz[1][:2], expected[1][:2]) < .2,
                "Uncommanded relocation after placement")
        if keys[1]:
            jump.append(t)
        if jump and t <= jump[0]+70:
            peak = max(peak, xyz[1][2]-expected[1][2])
    require(jump and jump[0] >= base+ly.REST and jump[-1]+60 <= last and
            jump == list(range(jump[0], jump[-1]+1)) and 5 <= len(jump) <= 24 and peak > 1
            and math.dist(xyz[1], expected[1]) < .2,
            "No physical P2 jump after restart")
    return dict(diagnostic=True, campaign_credit=False, source=folder.name, grant=grant, restored=base,
                shared_ticks=len(world), jump=jump[0], rise=peak, fields=len(values))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--audit", type=Path)
    mode.add_argument("--record", type=Path)
    args = cli.parse_args()
    print(json.dumps(audit(args.audit or record(args.record)), indent=2))

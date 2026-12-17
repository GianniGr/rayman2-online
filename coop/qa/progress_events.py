"""Replay native World progress observations offline.

Pass one Rhop_10 survey directory containing a placement checkpoint, followed
by one or more campaign visit directories containing two guest readbacks.
Optional --boundary directories hold GLob_30 to Mapmonde host transitions.
This compares independent captures. It does not infer a power or quest name
from the timing of a bit change or establish that a checkpoint was reloaded.
"""
import argparse
import json
from pathlib import Path
import sys

if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from net.checkpoints import validate
from qa.checkpoint_live import lines, require, world_fields
from qa.flag_sync import samples


FLAGS = (6, 20, 45, 46, 49, 50, 67)
WORDS = tuple(f"42[{i}]" for i in range(45))
EMPTY_CREDIT = (0, 0, -1)


def only(folder, pattern):
    files = list(folder.glob(pattern))
    require(len(files) == 1, f"Expected exactly one {pattern} in {folder}")
    return files[0]


def opening(folder, world, offset=0):
    """Align the native controller edges with the paired host scene token."""
    events = [row.split() for row in lines(only(folder, "*.trace"))
              if row.startswith(("VISIT ", "AUTO ", "APPLIED ", "BOUNDARY "))]
    require(events[:1] == [["VISIT", "1", "Rhop_10"]] and
            not any(row[0] in ("VISIT", "BOUNDARY") for row in events[1:]),
            "Expected one uninterrupted Rhop_10 visit")
    scene = [row for row in events[1:] if row[2] in ("SCENE", "END_SCENE")]
    require(len(scene) == 2 and scene[0][2:4] == ["SCENE", "50"] and
            scene[1][2:] == ["END_SCENE", "50", scene[0][4]], "Unpaired opening scene")
    begin, end = [int(row[1]) + offset for row in scene]
    token = int(scene[0][4])
    states = samples(world, host=True, channel=b"SCENE")
    require(token > 0 and begin < end and states.get(begin - 1) == (0,) and
            all(states.get(t) == (token,) for t in range(begin, end)) and
            states.get(end) == (0,), "Host scene token did not match the trace")
    return end


def placement(folder):
    cp = only(folder, "*/checkpoint-state.bin")
    directory = cp.parent
    row = (directory / "checkpoint.txt").read_bytes()
    raw = cp.read_bytes()
    require(validate(row, raw, "Rhop_10", 0xffffffff), "Invalid Rhop_10 checkpoint")
    require(f"CAPTURE {row.decode('ascii').strip()} PLACEMENT" in lines(directory / "checkpoint.log"),
            "Missing native placement event")
    tick = int(row.split()[2])
    # Offline surveys include Menu ticks in world.txt. Native trace ticks
    # start on the first update of the requested map.
    maps = [line.split() for line in lines(directory / "maps.txt")]
    require(len(maps) == 2 and maps[0] == ["1", "Menu"] and maps[1][1] == "Rhop_10",
            "Unexpected survey map sequence")
    offset = int(maps[1][0]) - 1
    world = directory / "world.txt"
    end = opening(folder, world, offset)
    credit = samples(world, host=True, channel=b"CREDIT")
    require(tick > end and credit.get(tick) == EMPTY_CREDIT, "Missing post-scene placement")
    saved = world_fields(raw)
    require(set(saved) == set(FLAGS + WORDS), "Incomplete World registrations")
    for i, key in enumerate(WORDS):
        require(saved[key][:-1] == (4, 21, 0x5084, 1, i + 1), f"Invalid {key} registration")
    for key, width, kind in zip(FLAGS, (4, 1, 1, 1, 1, 1, 4), (5, 0, 2, 2, 0, 0, 5)):
        require(saved[key][:-1] == (width, kind, 0x5084, 1, 0), f"Invalid flag {key} registration")
    values = tuple(int.from_bytes(saved[key][-1], "little") for key in FLAGS + WORDS)
    return tick, end - offset, values


def scene_progress(folder, expected_end, saved):
    world = only(folder, "*.world.log")
    end = opening(folder, world)
    require(end == expected_end, "Opening ended on a different native tick")
    flags = samples(world, host=True)
    cells = samples(world, host=True, channel=b"CELLS")
    credit = samples(world, host=True, channel=b"CREDIT")
    require(flags.keys() == cells.keys() == credit.keys() and end in cells and
            end + 1 in cells, "Missing paired progress records")
    before = cells[end]
    after = cells[end + 1]
    require(before[35] == 0 and after == before[:35] + (1 << 23,) + before[36:],
            "Expected a single change in World[42][35] after the scene")
    require(flags[end] + after == saved, "Published World tuple differs from the native checkpoint")
    for tick in flags:
        require(credit[tick] == EMPTY_CREDIT and flags[tick] == flags[end] and
                cells[tick] == (before if tick <= end else after),
                f"Unexpected progress or credit change on tick {tick}")
    common = set(flags)
    for client in (1, 2):
        for channel, reference in ((b"FLAGS", flags), (b"CELLS", cells)):
            path = folder / f"client-{client}.{channel.decode().lower()}.log"
            readback = samples(path, channel=channel)
            require(all(reference.get(t) == value for t, value in readback.items()),
                    f"Mismatched native guest readback in {path.name}")
            common.intersection_update(readback)
    pre = sum(t <= end for t in common)
    require(min(pre, len(common) - pre) >= 20, "Missing guest samples on either side of the change")
    return dict(visit=str(folder), first_set=end + 1, world_42_35=after[35],
                common_before=pre, common_after=len(common) - pre, matching_fields=len(saved))


def boundary_progress(folder):
    """Observe field 50 across an actual exit. The exit frame omits FLAGS."""
    traces = sorted(folder.glob("*.trace"))
    require(len(traces) == 2, "Expected two consecutive native processes")
    events = [row.split() for trace in traces for row in lines(trace)
              if row.startswith(("VISIT ", "BOUNDARY "))]
    require(len(events) == 3 and events[0] == ["VISIT", "1", "GLob_30"] and
            events[1][0] == "BOUNDARY" and events[1][2:] == ["EXIT", "mapmonde", "0"] and
            events[2] == ["VISIT", "1", "Mapmonde"], "Missing GLob_30 to Mapmonde exit")
    exit_tick = int(events[1][1])
    world = only(folder, "*.world.log")
    flags = samples(world, host=True)
    cells = samples(world, host=True, channel=b"CELLS")
    credit = samples(world, host=True, channel=b"CREDIT")
    change = 214
    require(exit_tick > change and flags.get(change - 1) == (0, 0, 255, 0, 0, 0, 0),
            "Missing original World flags on GLob_30")
    for t in range(change - 1, exit_tick + 2):
        require(credit.get(t) == EMPTY_CREDIT, f"Unexpected pickup at {t}")
        if t != exit_tick:
            require(t in cells and cells[t] == cells[change - 1] and
                    flags.get(t) == (0, 0, 255, 0, 0, int(t >= change), 0),
                    f"Unexpected World field change at {t}")
    return dict(visit=str(folder), field_50_set=change, exit=exit_tick,
                first_destination=exit_tick + 1, field_50=flags[exit_tick + 1][FLAGS.index(50)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("survey", type=Path)
    parser.add_argument("visits", nargs="+", type=Path)
    parser.add_argument("--boundary", action="append", type=Path, default=[])
    args = parser.parse_args()
    tick, end, saved = placement(args.survey)
    print(json.dumps(dict(placement=tick, end_scene=end,
                          visits=[scene_progress(d, end, saved) for d in args.visits],
                          boundaries=[boundary_progress(d) for d in args.boundary]), indent=2))


if __name__ == "__main__":
    main()

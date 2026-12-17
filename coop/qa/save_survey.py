"""Inventory engine registrations from private native level launches."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import tempfile


ROOT = Path(__file__).resolve().parents[1]


def summarize(path, level):
    phases = []
    for row in path.read_text().splitlines():
        parts = row.split()
        if parts[0] == "SURVEY":
            if parts[1] != level:
                raise ValueError(f"Unexpected map in {path.name}")
            phases.append(dict(phase=parts[2], reg={}, health=[], fields=[], cells=[]))
        elif parts[0] == "CELL":
            index, value = map(int, parts[1:])
            if index != len(phases[-1]["cells"]) or index >= 45:
                raise ValueError("Invalid World array element")
            phases[-1]["cells"].append(value)
        elif parts[0] == "REG":
            ordinal, flags, memory, size = map(int, parts[1:])
            if ordinal != len(phases[-1]["reg"]) + 1:
                raise ValueError("Invalid registration order")
            phases[-1]["reg"][ordinal] = (flags, memory, size)
        elif parts[0] == "HEALTH":
            phases[-1]["health"].append(tuple(map(int, parts[1:])))
        elif parts[0] == "FIELD":
            _, ordinal, seat, uid, family, model, index, kind, flags, value = parts
            phases[-1]["fields"].append((int(ordinal), int(seat), int(uid), family, model,
                                         int(index), int(kind), int(flags), int(value)))
        else:
            raise ValueError("Unrecognized survey record")
    if not phases or phases[0]["phase"] != "ENTRY":
        raise ValueError("Missing native entry")
    results = []
    for phase in phases:
        regs = phase["reg"]
        players = {n for n, (flags, _, _) in regs.items() if flags & 0xc0}
        fields = phase["fields"]
        health = phase["health"]
        identified = {r[0] for r in fields + health}
        if phase["cells"] and len(phase["cells"]) != 45:
            raise ValueError("Partial World array")
        # The typed array resolver requires a different, matching native
        # registration for each element. Count them only as a complete set.
        unbound = [regs[n] for n in sorted(players - identified)]
        for _ in phase["cells"]:
            unbound.remove((0x5084, 1, 4))
        details = dict(phase=phase["phase"], registrations=len(regs), world_42=phase["cells"],
                       player_fields=[r for r in fields if r[0] in players],
                       health=health, unresolved=unbound,
                       designer_types=dict(Counter(r[6] for r in fields)))
        results.append(details)
        print(level, details, flush=True)
    return results


def main():
    from sync_live import launch
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("levels", nargs="*", default=["Water_10", "Morb_00", "Bast_09", "Helic_30"])
    args = cli.parse_args()
    parent = ROOT / "buildlogs" / "evidence"
    parent.mkdir(parents=True, exist_ok=True)
    output = Path(tempfile.mkdtemp(prefix="save-survey-", dir=parent))
    print("Evidence", output, flush=True)
    report = {}
    for level in dict.fromkeys(args.levels):
        if not re.fullmatch(r"[a-zA-Z0-9_]{1,15}", level):
            raise ValueError("Invalid level name")
        folder = output / level
        folder.mkdir()
        log = folder / "registrations.log"
        launch(folder, ROOT / "patched", "survey", 260, level=level,
               OSO_SAVE_SURVEY=log, OSO_TEST_CHECKPOINT=80)
        report[level] = summarize(log, level)
        (output / "report.json").write_text(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()

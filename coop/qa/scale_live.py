"""Run four isolated null-renderer party fixtures. No network seats are synthesized."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

if __package__:
    from .live import parse, require
else:
    from live import parse, require

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
EXE = ROOT / "patched/build/Release/Rayman2.exe"

# Map, wire id (personal + 1), family and 15-character wire model, baseline.
REGULAR = [
    ("Water_10", 86, "crab", "MIC_Krab", 3),
    ("Water_10", 89, "crab", "MIC_Krab", 3),
    ("Water_10", 24, "pirate_sbire", "FRH_sbire_gnak", 6),
]
BOSSES = [
    ("Water_20", 23, "garde_tfeu", "STN_ouodeugwod", None),
    ("Helic_30", 14, "garde_tfeu", "STN_fayagwod", None),
    ("Plum_20", 73, "araignee", "ARG_Araignee", None),
    ("Morb_20", 16, "Clark", "SUN_Clarky", None),
    ("Vulca_20", 41, "jano", "OLD_jano_boss", None),
]
ACTORS = REGULAR + BOSSES
MAPS = list(dict.fromkeys(row[0] for row in ACTORS))


def sample(directory, party, frames, scripted=False):
    directory.mkdir()
    maps = MAPS[1:] if scripted else [MAPS[0]]
    script = directory / "input"
    script.write_text(("30 1190 UP\n100 105 A\n180 186 A\n260 270 A\n360 390 A\n"
                       "420 430 SPACE\n480 490 A\n550 560 A\n650 660 A\n770 780 A\n"
                       "850 860 A\n960 980 A\n1100 1110 A\n") if scripted else "", encoding="ascii")
    (directory / "party.txt").write_text(str(party) + "\n", encoding="ascii")
    log = directory / "scaling.log"
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_DIR=str(directory), OSO_CAMPAIGN="1", OSO_MAP_LOG="1", OSO_SCALING_LOG=str(log))
    subprocess.run([sys.executable, "-B", "runtime.py", "patched", str(EXE),
                    str(directory / "frames"), "--dx6", "--level", ",".join(maps),
                    "--input", str(script), "--frames", str(frames),
                    "--timeout", "90"], cwd=ROOT, env=env, check=True, stdout=subprocess.DEVNULL)
    boundaries = {}
    for line in (directory / "maps.txt").read_text().splitlines():
        start, name = line.split()
        boundaries[int(start)] = name.casefold()
    _, worlds = parse((directory / "world.txt").read_bytes())
    counts = Counter()
    seen = {a: Counter() for a in ACTORS}
    audits = {a: Counter() for a in ACTORS}
    last = {}
    level = None
    for tick, (_, _, truncated, entities) in worlds.items():
        level = boundaries.get(tick, level)
        counts[level] += 1
        for actor in ACTORS:
            name, uid, family, model, base = actor
            if name.casefold() != level or uid not in entities:
                continue
            fam, mod, flags, hp, maximum, _ = entities[uid]
            require((fam, mod) == (family, model), "Actor identity changed on " + name)
            if flags & 4 and not flags & 17:
                seen[actor][hp, maximum] += 1
                last[actor] = hp, maximum
    for name in maps:
        require(counts[name.casefold()] >= frames, "No full sample for " + name)
    for line in log.read_text().splitlines():
        kind, name, tick, uid, family, model, *values = line.split()
        n, base, old_hp, old_max, hp, maximum, initial_cap, cap = map(int, values)
        require(kind == "SCALE" and n == party, "Party mismatch")
        for actor in ACTORS:
            if (name.casefold(), int(uid), family, model) == (actor[0].casefold(), *actor[1:4]):
                audits[actor][base, hp, maximum] += 1
    print("Sampled party", party, "with", len(worlds), "host frames", flush=True)
    return seen, audits, last


def summarize(actor, samples):
    level, uid, family, model, base = actor
    observed, audited = [], []
    for seen, audits, _ in samples:
        observed.append(seen[actor])
        audited.append(audits[actor])
    data = dict(level=level, wire_id=uid, family=family, model=model,
                active_frames=[sum(row.values()) for row in observed],
                hp_max=[sorted(set(m for h, m in row)) for row in observed])
    if not any(observed):
        data["status"] = "not active"
        return data
    if not any(h and m for row in observed for h, m in row):
        data["status"] = "no live HP pool"
        return data
    if base is None:
        base = next((b for b, h, m in audited[0] if h and m and b), 0)
    expected = [min(255, (base*k+1)//2) for k in (2, 3, 4, 5)]
    data["expected"] = expected
    data["full_hp_frames"] = [row[m, m] for m, row in zip(expected, observed)]
    # Require both a native scaling event and sustained agreement in the
    # published WORLD stream. Ignore initial ticks before scripted HP init.
    data["status"] = "verified" if base and all(
        row[base, m, m] and count >= 10 and last.get(actor) == (m, m)
        for row, (_, _, last), m, count in zip(audited, samples, expected, data["full_hp_frames"])
    ) else "unverified"
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--frames", type=int, default=180)
    args = parser.parse_args()
    require(30 <= args.frames <= 1200, "Use 30..1200 frames per map")
    digest = hashlib.sha256(EXE.read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix="oso-scale-") as work:
        boss_samples = [sample(Path(work)/("boss-%d" % n), n, 1200, True) for n in range(1, 5)]
        samples = [sample(Path(work)/str(n), n, args.frames) for n in range(1, 5)]
    require(hashlib.sha256(EXE.read_bytes()).hexdigest() == digest, "Binary changed during tests")
    actors = [summarize(a, samples if a in REGULAR else boss_samples) for a in ACTORS]
    report = dict(sha256=digest, party_sizes=[1, 2, 3, 4], ordinary_frames=args.frames, boss_frames=1200,
                  scope="Hidden Windows host with party.txt fixtures. Idle ordinary enemies and scripted boss maps. No four-client or damage test.",
                  ordinary=actors[:len(REGULAR)], bosses=actors[len(REGULAR):])
    (HERE/"scale-results.json").write_text(json.dumps(report, indent=2)+"\n", encoding="ascii")
    for row in actors:
        print(row["level"], row["model"], row["status"], row["hp_max"])
    return 0 if all(a["status"] == "verified" for a in report["ordinary"]) else 1


if __name__ == "__main__":
    sys.exit(main())

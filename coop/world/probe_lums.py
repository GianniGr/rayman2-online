"""Hidden calibration of native Lum reactions. Only use with disposable builds.

This deliberately places a second hero near selected Lums on a temporary map.
A successful probe establishes neither natural reachability nor a permanent
award. No profile is installed and no existing campaign is loaded.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

from .profiles import compile_capture, require

# Observed fixed Alw_Lums_Model instances in the entry survey. No assumed IDs.
LEVELS = ("Water_10", "Bast_09", "Bast_10", "Cask_10", "Cask_30",
          "GLob_20", "Jail_20", "Nave_10", "Nave_15", "Nave_20")


def review(folder, levels=LEVELS):
    folder = Path(folder)
    probe, credit = folder / "probe.log", folder / "credit.log"
    attempted, contacts = {}, {}
    if probe.is_file():
        for row in probe.read_text().splitlines():
            _, level, tick, uid, world, before = row.split()
            attempted.setdefault(level, {})[int(uid)] = (int(tick), int(world), int(before))
    if credit.is_file():
        for row in credit.read_text().splitlines():
            if row.startswith(("YELLOW ", "BUNDLE ")):
                _, level, tick, uid, world, before, after, *_ = row.split()
                contacts.setdefault(level, []).append((int(tick), int(uid), int(world),
                                                        int(before), int(after)))
    results = {}
    for level in levels:
        probes = attempted.get(level, {})
        observed = contacts.get(level, [])
        result = results[level] = {"probes": len(probes), "yellow_samples": len(observed)}
        if not observed:
            continue
        result["bundle_samples"] = sum(b - a == 5 for _, _, _, b, a in observed)
        result["yellow_samples"] -= result["bundle_samples"]
        for tick, uid, world, before, _ in observed:
            require(uid in probes and probes[uid][0] <= tick
                    and probes[uid][1:] == (world, before), "unmatched test placement")
        data = compile_capture(folder / "world.txt", folder / "interaction.log", level,
                               credit=credit, pickup=folder / "pickup.log",
                               total=observed[0][3])
        result["observed_counter"] = data["yellow"]
    return results


def verified_keys(rows):
    """Independently match each new award to the actor's designer key and registered bits."""
    keys, paid, tails = {}, {}, set()
    who, key = None, 0
    for row in rows:
        if row[0] in ("YELLOW", "BUNDLE"):
            paid[tuple(row[1:4])] = 5 if row[0] == "BUNDLE" else 1
        elif row[0] == "CONTACT":
            who, key = tuple(row[1:4]), 0
        elif row[:4] == ["VAR", "0", "3", "4"] and row[5] == row[6]:
            key = int(row[5])
        elif row[0] in ("KEYBIT", "KEYBIT_NEXT") and who in paid:
            recorded, word, old, new = map(int, row[1:])
            require(1 <= key == recorded <= 1441-paid[who], "unstable Lum key")
            index, bit = divmod(key - 1, 32)
            extra = int(row[0] == "KEYBIT_NEXT")
            mask = (((1 << paid[who]) - 1) << bit) >> (32 * extra) & 0xffffffff
            require(word == index + extra and mask and not old & mask and new == old | mask,
                    "incorrect registered Lum bits")
            if extra:
                require(who in tails, "unexpected adjacent word")
                tails.remove(who)
            else:
                require(who not in keys, "duplicate key evidence")
                keys[who] = key
                if bit + paid[who] > 32:
                    tails.add(who)
    require(not tails and keys.keys() == paid.keys(), "incomplete registered Lum bits")
    return keys


def confirm(folder, results, basic=False):
    """Match the actual awards to their native reaction, pickup and wire tick."""
    from net.protocol import frame_key
    folder = Path(folder)
    levels = {}
    for line in (folder / "interaction.log").read_text().splitlines():
        if line.startswith("LEVEL "):
            _, wire, native, level = line.split()
            levels[level, int(native)] = int(wire)
    frames = {}
    for raw in (folder / "world.txt").read_bytes().splitlines(keepends=True):
        if raw.startswith((b"WORLD ", b"CREDIT ")):
            key = frame_key(raw)
            require(key and key not in frames, "invalid or repeated snapshot")
            frames[key] = raw.decode("ascii").split()
    credit = [row.split() for row in (folder / "credit.log").read_text().splitlines()]
    keys = verified_keys(credit)
    pickup = [row.split() for row in (folder / "pickup.log").read_text().splitlines()]
    probes = [row.split() for row in (folder / "probe.log").read_text().splitlines()]
    expected = (("Water_10", 44, 1), ("Nave_10", 169, 1),
                ("Bast_09", 14, 5), ("Bast_10", 57, 5))
    if basic:
        expected = (("Learn_40", 26, 1), ("Learn_40", 27, 1), ("Ly_10", 58, 1),
                    ("Ly_10", 62, 1), ("Mine_10", 36, 1))
    model = "CHR_lums_basic" if basic else "Alw_Lums_Model"
    cumulative = {}
    for level, uid, amount in expected:
        cumulative[level] = cumulative.get(level, 0) + amount
        kind = "BUNDLE" if amount == 5 else "YELLOW"
        records = [row for row in credit if row[:2] == [kind, level] and int(row[3]) == uid]
        require(len(records) == 1, level + " missing or repeated typed award")
        tick, _, world, before, after, *progress = map(int, records[0][2:])
        require(world == 3 and before - after == amount and
                (amount == 1 or progress == [50-before, 50-after]), level + " counter mismatch")
        require(any(row[:2] == ["PROBE", level] and int(row[2]) < tick
                    and list(map(int, row[3:])) == [uid, world, before] for row in probes),
                level + " missing matching placement")
        identity = [level, str(tick), str(uid)]
        require(any(row[0] == "TAKEN_OR_DEAD" and row[1:4] == identity
                    and row[4:6] == ["Lums", "2"] and int(row[6]) > 0 for row in pickup),
                level + " missing P2 pickup")
        contacts = [r for r in credit if r[0] == "CONTACT" and r[1:4] == identity]
        require(len(contacts) == 1 and contacts[0][4:7] == ["1", "2", "1"] and
                int(contacts[0][-1]) == cumulative[level], level + " incorrect ledger")
        wire = levels[level, tick]
        entities = frames[b"WORLD", wire]
        require(entities[5] == "0" and any(row.startswith(f"{uid},Lums,{model},")
                for row in entities[6:]) and any(row.startswith("3,World,GlobalActorMode,")
                for row in entities[6:]), level + " actor identity mismatch")
        require(frames[b"CREDIT", wire][2:] == contacts[0][7:], level + " wire credit mismatch")
        award = dict(id=uid, seat=2, tick=tick, amount=amount, before=before, after=after)
        award["key"] = keys[tuple(identity)]
        if basic:
            results[level].setdefault("verified_awards", []).append(award)
        else:
            results[level]["verified_award"] = award
    if not basic:
        # The alias on the next map must retire before any repeated payment.
        alias = [r for r in credit if r[0] == "OWNED" and r[1] == "Bast_10" and r[3] == "59"]
        key = results["Bast_09"]["verified_award"]["key"]
        require(len(alias) == 1 and int(alias[0][4]) == key and int(alias[0][5]) & (1 << ((key-1)%32))
                and not any(r[0] == "CONTACT" and r[1] == "Bast_10" and r[3] == "59" for r in credit),
                "duplicate bundle did not retire cleanly")


def launch(levels, frames=100, item=None, press=0, basic=False, side=False):
    root = Path(__file__).resolve().parents[1]
    evidence = root / "buildlogs" / "evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="item-probe-" if item else "lum-probe-", dir=evidence))
    print(folder, flush=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    env.update(OSO_DIR=str(folder), OSO_DIAG="1", OSO_MAP_LOG="1", OSO_CAMPAIGN="1",
               OSO_LUM_PROBE=str(folder / "probe.log"))
    if basic:
        env["OSO_LUM_BASIC"] = "1"
    if item:
        if side:
            env["OSO_ITEM_SIDE"] = "1"
        env.update(OSO_INTERACTIONS=item, OSO_ITEM_PROBE=item, OSO_TEST_DEATH="2",
                   OSO_PASSENGER_LOG=str(folder / "passenger.log"),
                   OSO_LIFE_LOG=str(folder / "life.log"), OSO_POOL_LOG=str(folder / "pool.log"),
                   OSO_MOVEMENT_LOG=str(folder / "movement.log"))
    for channel in ("CREDIT", "PICKUP", "INTERACTION"):
        env["OSO_" + channel + "_LOG"] = str(folder / (channel.lower() + ".log"))
    (folder / "empty").touch()
    command = [sys.executable, "-B", "runtime.py", "patched", "patched/build/Release/Rayman2.exe",
               str(folder / "frames"), "--dx6", "--level", ",".join(levels),
               "--input", str(folder / "empty"), "--frames", str(frames), "--timeout", "90"]
    with subprocess.Popen(command, cwd=root, env=env) as process:
        # A single normal keyboard pulse expires after 15 native steps.
        # Wait until P2 has been placed and the collision world has settled.
        deadline = time.monotonic() + 90
        log = folder / "interaction.log"
        while item and press and process.poll() is None and time.monotonic() < deadline:
            if (folder / "probe.log").is_file() and log.is_file() and any(
                    line.endswith(" 45 " + levels[0]) for line in log.read_text().splitlines()):
                (folder / "input2.txt").write_text(f"1 {press}")
                break
            time.sleep(.005)
        try:
            if process.wait(timeout=deadline + 20 - time.monotonic()):
                raise subprocess.CalledProcessError(process.returncode, command)
        except subprocess.TimeoutExpired:
            process.kill()
            raise
    entered = [row.split()[1] for row in (folder / "maps.txt").read_text().splitlines()]
    require(entered[-len(levels):] == list(levels), "missing or reordered map visit")
    return folder


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--basic", nargs="*", metavar="MAP",
                        help="sample CHR_lums_basic reactions and check the default five awards")
    args = parser.parse_args()
    if args.basic is not None:
        levels = args.basic or ["Cask_10", "Cask_30", "GLob_10", "GLob_20", "GLob_30",
                                "Helic_20", "Learn_40", "Ly_10", "Ly_20", "Mine_10"]
        folder = launch(levels, basic=True)
        if not args.basic:
            results = review(folder, levels)
            confirm(folder, results, basic=True)
            print(json.dumps(results), flush=True)
            (folder / "observations.json").write_text(json.dumps(results, indent=2))
        for channel in ("probe.log", "credit.log"):
            path = folder / channel
            lines = path.read_text().splitlines() if path.exists() else []
            print(channel, sum(row.startswith(("PROBE ", "CONTACT ")) for row in lines))
        return
    folder = launch(LEVELS)
    results = review(folder)
    confirm(folder, results)
    print(json.dumps(results), flush=True)
    (folder / "observations.json").write_text(json.dumps(results, indent=2))
    require(results["Water_10"]["yellow_samples"], "Water_10 positive control failed")


if __name__ == "__main__":
    main()

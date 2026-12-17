"""Verify guest ownership and optionally a matching native cage or Lum retirement.

Run python -B -m qa.guest_rescue PHASE [--visual] [--late]. A PHASE has
logs/*.world.log and numbered guest folders, or use --guests with flat
<name>.cells.log, .flags.log, .commit.log, .owned.log and .retired.log.
This proves readback and actor state only, not rendering or a new award.
"""
import argparse
import json
import math
from pathlib import Path

from net.protocol import frame_key
from qa.flag_sync import samples
from qa.grapple_script import require


def opened_grille(path,seat,common,cells,frames):
    """Require the guest's own position readback at the host's open pose."""
    seen={}
    for line in path.read_text().splitlines():
        row=line.split()
        if not row or row[0]!="GRILLE":
            continue
        require(len(row)==10 and row[1]=="Learn_10" and row[5]=="77" and int(row[3])==seat,
                "Unrelated guest grille")
        t,epoch=int(row[2]),int(row[4])
        if t not in common or not cells[t][36]&(1<<21) or not cells[t][26]&128:
            continue
        sample=frames.get(t)
        require(epoch>0 and int(row[6])&7==6 and sample is not None,"Inactive guest grille")
        xyz=tuple(map(float,row[7:]))
        require(math.dist(xyz,sample)<.001,"Grille correction differs from host")
        # A restore can replay the travel even with the completion bit set.
        if math.dist(xyz,(-13.44,291.35,-10.82))>=.15:
            require(not seen,"Grille closed after the completed motion")
            continue
        require(t not in seen or seen[t]==epoch,"Repeated grille tick across maps")
        seen[t]=epoch
    require(len(seen)>=10 and len(set(seen.values()))==1,"Missing sustained grille readback")
    return set(seen)


def verify(folder, guests=(), *, actor=78, visual=False, late=False, grille=False):
    require(not grille or actor==81,"The grille check requires Lum 81")
    key = {78: 840, 64: 841, 81: 1399}[actor]
    identity = ["Lums","Alw_Lums_Model"] if actor==81 else ["Cage","ARG_CageLums"]
    cell = (key - 1) // 32
    bit = 1 << ((key - 1) % 32)
    roots = [folder / "logs", folder]
    worlds = [path for root in roots for path in root.glob("*.world.log")]
    require(len(worlds) == 1, "Expected one host recording for this phase")
    world = worlds[0]
    channels = (b"FLAGS", b"CELLS")
    host = {c: samples(world, host=True, channel=c) for c in channels}
    owners, records, gate = {}, {}, {}
    with world.open("rb") as source:
        for line in source:
            if not line.startswith((b"WORLD ", b"OWNERS ", b"STATE ")):
                continue
            require(frame_key(line), "Malformed host frame")
            row = line.split()
            tick = int(row[1])
            if row[0] == b"OWNERS":
                require(tick not in owners, "Duplicate owner frame")
                owners[tick] = tuple(map(int, row[2:]))
            elif row[0] == b"WORLD":
                require(tick not in records, "Duplicate WORLD frame")
                records[tick] = [item.split(b",") for item in row[6:]
                                 if item.startswith(f"{actor},".encode())]
                if grille and row[5]==b"0":
                    matches=[item.split(b",") for item in row[6:] if item.startswith(b"77,")]
                    if len(matches)==1 and matches[0][1:3]==[b"Cage",b"SUN_Grille_Cage"] and int(matches[0][3])&7==6:
                        gate[tick]=tuple(map(float,matches[0][6:9]))
    owned = sorted(t for t, cells in host[b"CELLS"].items() if cells[cell] & bit)
    require(owned and all(cells[cell] & bit for t, cells in host[b"CELLS"].items()
                          if t >= owned[0]), "No stable host rescue bit")
    names = guests or [str(i) for i in range(1, 5) if (folder / str(i)).is_dir()]
    require(names, "Missing guest folders")
    report = {}
    joint = set(owned)
    for name in names:
        def log(label):
            if (folder / name).is_dir():
                return folder / name / label
            return folder / (name + "." + label.lower() + ("" if "." in label else ".log"))

        commits = [s.split() for s in log("commit.log").read_text().splitlines() if s.strip()]
        require(commits and all(len(r) == 5 and r[0] == "COMMIT" and r[3] == "Learn_10"
                                for r in commits), "Missing or mixed Learn_10 commits")
        seat, = {int(r[2]) for r in commits}
        require(1 <= seat <= 4 and seat not in report, "Ambiguous guest identity")
        common = set(owned)
        for channel in channels:
            rows = samples(log(channel.decode()), channel=channel)
            require(all(host[channel].get(t) == values for t, values in rows.items()),
                    "Guest readback differs from host")
            common.intersection_update(rows)
        require(len(common) >= 10, "Insufficient shared ownership readbacks")
        joint.intersection_update(common)
        start, end = min(common), max(common)
        require(start in owners, "Missing host seat identity")
        lease = owners[start][seat - 1]
        require(lease and all(info["lease"] != lease for info in report.values()) and
                any(int(r[1]) <= end and int(r[1]) in owners and
                    owners[int(r[1])][seat - 1] == lease for r in commits) and
                all(t in owners and owners[t][seat - 1] == lease
                              for t in range(start, end + 1)), "Lost or replaced guest lease")
        if late:
            require(owned[0] < start and owned[0] in owners and owners[owned[0]][seat - 1] == 0,
                    "No late arrival after ownership")
        retirements = []
        for label in ("owned.log", "retired.log"):
            path = log(label)
            if not path.is_file():
                continue
            for line in path.read_text().splitlines():
                row = line.split()
                if len(row) < 6 or row[5] != str(actor):
                    continue
                t, who, epoch = map(int, row[2:5])
                require(row[1] == "Learn_10" and t in common and who == seat and epoch > 0,
                        "Unrelated guest retirement")
                if label == "owned.log":
                    require(len(row) == 10 and row[0] == "OWNED_GUEST"
                            and row[6:8] == [str(key), "1"], "Wrong cage key")
                else:
                    require(len(row) == 11 and row[0] == "RETIRED"
                            and row[6:8] == identity
                            and len(records[t]) == 1 and records[t][0][1:4] ==
                            [v.encode() for v in identity+[row[8]]] and int(row[8]) & 7 == 3,
                            "Missing matching host retirement")
                old, new = map(int, row[-2:])
                require(old & 7 in (2, 6) and new & 7 == 3, "Local cage still active")
                retirements.append(dict(tick=t, epoch=epoch, dormant=old & 7 == 2, source=row[0]))
        require(not visual or retirements, "No native guest cage retirement observed")
        report[seat] = dict(first=start, last=end, samples=len(common), lease=lease,
                            count=host[b"FLAGS"][start][2 if actor==81 else 3], retirements=retirements)
        if grille:
            ticks=opened_grille(log("puzzle.log"),seat,common,host[b"CELLS"],gate)
            joint.intersection_update(ticks)
            report[seat]["grille"]=dict(first=min(ticks),last=max(ticks),samples=len(ticks))
    require(len(joint)>=10,"No sustained group of simultaneous guest readbacks")
    return dict(actor=actor, key=key, host_first=owned[0], guests=report, shared_ticks=len(joint))


def progression(folder,guests=(),*,visual=False,late=False):
    # Each call requires the same single recording. Restores can begin with
    # multiple bits already set, so a shared first tick is valid here.
    proofs=[verify(folder,guests,actor=actor,visual=visual,late=late) for actor in (78,81,64)]
    first,lum,second=proofs
    require(first["host_first"]<=lum["host_first"]<=second["host_first"],
            "Out-of-order rescue readbacks")
    leases={seat:p["lease"] for seat,p in first["guests"].items()}
    require(all({seat:p["lease"] for seat,p in proof["guests"].items()}==leases for proof in proofs),
            "Seat changed across progression")
    return proofs


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder", type=Path)
    target=cli.add_mutually_exclusive_group()
    target.add_argument("--actor", type=int, choices=[64, 78, 81], default=78)
    target.add_argument("--progression", action="store_true",help="Both cages and their intervening Lum")
    target.add_argument("--grille",action="store_true",help="Guest Lum 81 and verified open grille position")
    cli.add_argument("--guests", nargs="+", default=[])
    cli.add_argument("--visual", action="store_true")
    cli.add_argument("--late", action="store_true")
    args=vars(cli.parse_args())
    if args.pop("progression"):
        args.pop("actor")
        args.pop("grille")
        print(json.dumps(progression(**args), indent=2))
    else:
        if args["grille"]:
            args["actor"]=81
        print(json.dumps(verify(**args), indent=2))

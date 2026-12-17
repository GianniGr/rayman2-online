"""Read-only PC special Lum profile and optional OSO_CREDIT_LOG receipt check.

python -B -m world.special_lum_profiles [--levels PATH] [--receipt FILE]
Pass one host Morb_00 visit's log. A stored World bit is not a heal receipt.
"""
import argparse
from pathlib import Path

from net.generated_lums import GATE_KEYS
from qa.grapple_script import ROOT, require
from qa.mask_profiles import levels, nodes
from world.collectible_gaps import special, totals
from world.lum_inventory import BASIC, Script, actors, images, inventory


def verify(base):
    # Inventory pins the PC manifest, World schema, all ordinary grant sources,
    # and negotiation's two count intervals. Re-read only matching images.
    result = inventory(base)
    require(result["totals"]["keys"] == 999 and 1014 not in GATE_KEYS and
            result["excluded"].get("Morb_00 #106 special 1014") == 1 and
            result["maps"]["Morb_00"]["bounds"] == (651, 700),
            "Special Lum misclassified")
    pending = {"Fix", "Menu", "Mapmonde", "Morb_00"}
    for level, data, digest in images(base):
        if level not in pending:
            continue
        pending.remove(level)
        require(result["sha256"][level] == digest, f"Changed image: {level}")
        if level != "Morb_00":
            totals(level, data)
            continue
        roster, labels = actors(data)
        actor, = (a for a in roster if a.uid == 106)
        s = Script(data, actor)
        require(labels[actor.model] == BASIC and (s.rule(1), s.rule(2)) == (0x169063, 0x169233),
                "Wrong special Lum script")
        fields = s.p(s.p(s.model+8)+4)
        require(all(s.w(fields+16*i+12) == 4 for i in range(7)), "Wrong field initialization")
        nodes(data, s.rule(2), (0, 0), (1, 6), (2, 24), (0, 12), (3, 10), (0, 11),
              (11, 1), (0, 8))
        special(s, actor)  # exact buffers, ownership test/write, nested max, icons, else, kill
    require(not pending, "Missing retail image")
    header = (ROOT / "world/oso_special_lum.h").read_text(encoding="utf-8")
    require('#define OSO_SPECIAL_LEVEL "Morb_00"' in header and
            "OSO_SPECIAL_ID=106, OSO_SPECIAL_KEY=1014" in header, "C profile drift")


def receipt(path):
    rows = [line.split() for line in path.read_text(encoding="ascii").splitlines()]
    claims = [row for row in rows if row[:1] == ["SPECIAL"]]
    require(len(claims) == 1, "Expected exactly one native special receipt")
    row = claims[0]
    require(len(row) == 14 and row[1].casefold() == "morb_00" and
            all(field.isdecimal() for field in row[2:]), "Malformed SPECIAL")
    tick, uid, seat, lease, key, old, new, hp, after, cap, remaining, ordinal = map(int, row[2:])
    require(0 < tick < 2**32 and uid == 106 and 1 <= seat <= 4 and 0 < lease < 2**64 and
            key == 1014 and old < new < 2**32 and old ^ new == 0x00200000 and
            0 < hp <= after == cap <= 255 and remaining <= 50 and ordinal <= 255,
            "Wrong identity, ownership delta or full heal")
    contacts = [r for r in rows if len(r) >= 4 and r[0] == "CONTACT" and
                r[1].casefold() == "morb_00" and r[3] == "106"]
    require(len(contacts) == 1 and len(contacts[0]) == 10 and
            contacts[0][2:7] == [str(tick), "106", "1", str(seat), "1"],
            "Missing unique fixed collector contact")
    require(not any(len(r) >= 4 and r[0] in ("YELLOW", "BUNDLE") and
                    r[1].casefold() == "morb_00" and r[3] == "106" for r in rows),
            "Special Lum received yellow weight")
    return tick, seat, hp, cap


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--levels", type=Path)
    cli.add_argument("--receipt", type=Path)
    args = cli.parse_args()
    verify(args.levels or levels())
    print("PASS Morb_00 #106: native 1014, hub/menu only; 999 ordinary gate keys")
    if args.receipt:
        tick, seat, hp, cap = receipt(args.receipt)
        print(f"PASS host tick {tick}: P{seat} {hp}->{cap}/{cap}")

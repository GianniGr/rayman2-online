"""Host validation for key-addressed OSC7/OSC8/OSL2 receipts.

The existing codec owns lengths, FNV, counts, weight sums, the W43 marker
and complete World registration. These helpers consume its parsed items and
one-based native gate keys. Neither a cage nor a World bit creates a receipt.
"""
if __package__:
    from . import health_transfer
else:
    import health_transfer

TAG = 0x80000000
FAMILY = 0xffffffff
MODEL = 0x4d554c47  # little-endian GLUM
GATE_KEYS = frozenset(range(1, 801)) | frozenset(range(1201, 1401))

# world.lum_inventory, R20 PC, policy=pool: (first, count, rescue).
# One generator can release several singles or two distinct bundles.
GENERATORS = {
    "Bast_20": [(13, 5, 845), (18, 5, 846)],
    "Cask_10": [(430, 3, 888)],
    "Chase_10": [(122, 2, 854), (118, 2, 855), (132, 3, 857), (112, 2, 858)],
    "Chase_22": [(136, 1, 859)],
    "Earth_10": [(556, 5, 901)],
    "Earth_20": [(575, 3, 902), (578, 3, 903)],
    "Earth_30": [(596, 3, 905), (593, 3, 904)],
    "GLob_20": [(297, 2, 874), (299, 2, 873)],
    "GLob_30": [(267, 2, 871), (269, 2, 872)],
    "Helic_10": [(610, 3, 907), (607, 3, 908)],
    "Helic_20": [(613, 5, 909), (618, 5, 910)],
    "Ile_10": [(721, 5, 919)],
    "Learn_30": [(12, 1, 843), (1, 5, 842)],
    "Learn_31": [(9, 2, 844)],
    "Learn_40": [(701, 3, 917), (704, 3, 918)],
    "Learn_60": [(48, 3, 847)],
    "Morb_00": [(697, 4, 911)],
    "Morb_10": [(671, 10, 913), (681, 10, 912), (661, 10, 915)],
    "Nave_10": [(454, 2, 892), (456, 2, 893), (458, 2, 894)],
    "Nave_15": [(473, 2, 895), (470, 3, 896)],
    "Plum_00": [(359, 5, 883), (364, 5, 885), (369, 5, 884)],
    "Plum_10": [(375, 5, 886)],
    "Plum_20": [(394, 3, 881), (392, 2, 880), (391, 1, 879), (397, 4, 882)],
    "Rodeo_10": [(201, 5, 865), (206, 5, 864), (211, 5, 863)],
    "Rodeo_40": [(236, 3, 867), (219, 3, 868), (216, 3, 866)],
    "Rodeo_60": [(241, 2, 870), (239, 2, 869)],
    "Seat_11": [(514, 3, 898), (511, 3, 899)],
    "Ski_10": [(81, 5, 849), (86, 5, 850), (91, 5, 851)],
    "Water_10": [(151, 3, 861), (156, 3, 862)],
    "Whale_00": [(315, 5, 875)],
    "Whale_05": [(328, 10, 876)],
    "Whale_10": [(310, 5, 877)],
}
PROFILES = {
    name.casefold(): {key: (weight, rescue)
                      for first, count, rescue in sources
                      for weight in [5 if count >= 5 else 1]
                      for key in range(first, first+count, weight)}
    for name, sources in GENERATORS.items()
}
WORLD_KEYS = GATE_KEYS | {rescue for sources in GENERATORS.values() for _, _, rescue in sources}
FIVES = {
    name: tuple((rescue, frozenset(range(key, key+5)))
                for key, (weight, rescue) in profile.items() if weight == 5)
    for name, profile in PROFILES.items()
}


def replay_safe(level, owned):
    """Native I1 tests just the head of each five when replaying a rescue."""
    if not owned:
        return True
    return all(rescue not in owned or block.isdisjoint(owned) or block <= owned
               for rescue, block in FIVES.get(level.casefold(), ()))


def remaining(key, owned):
    """All stages with generators use exactly this 50-key W43 initializer."""
    first = 1 + (key - 1) // 50 * 50
    return sum(k not in owned for k in range(first, first + 50))


def award_payload(raw, count):
    """Item weights and W43 marker, excluding any OHP1 and the checksum."""
    if raw[:4] not in (b"OSC7", b"OSC8", b"OSL2"):
        return b""
    end = len(raw) - 4
    if raw[:4] == b"OSC8":
        end -= health_transfer.SIZE
    return raw[end-count-4:end]


def valid_items(level, raw, entries, owned=None):
    """Replace the fixed-ID loop after structural validation, before set().

    owned is the complete registered gate-key set for full checkpoints, or
    None for ledgers. A structurally valid ledger still needs require_transfer.
    """
    entries = tuple(entries)
    awards = award_payload(raw, len(entries))
    weights = awards[:-4]
    ids = set()
    last = 0
    profile = PROFILES.get(level.casefold(), {})
    for i, (uid, family, model) in enumerate(entries):
        if uid in ids:
            return False
        ids.add(uid)
        # This reset-3 actor may be retired in a full snapshot only.
        if uid == 106 and level.casefold() == "morb_00":
            if ((family, model) != (9, 34) or raw.startswith(b"OSL")
                    or (weights and weights[i])):
                return False
        if 1 <= uid <= 65536 and max(family, model) <= 0x7fffffff and not last:
            continue
        key = uid ^ TAG
        weight, rescue = profile.get(key, (None, None))
        if ((family, model) != (FAMILY, MODEL) or key <= last or i >= len(weights)
                or weight != weights[i]):
            return False
        if raw[:4] != b"OSL2" and (owned is None or rescue not in owned
                                   or not set(range(key, key+weight)) <= owned):
            return False
        last = key
    if not last:
        return True
    return awards[-2] <= 50 and (raw[:4] == b"OSL2" or awards[-1] == remaining(last, owned))


def require_transfer(level, ledger, weighted, owned, *, departure=False):
    """Check a validated source ledger against a complete OSC/OSP World.

    A fresh exit's remaining count must agree exactly. Later submaps may
    spend additional keys of this stage, so older ledgers impose a ceiling.
    """
    for (uid, family, model), weight in weighted:
        if uid <= 65536:
            continue
        key = uid ^ TAG
        expected, rescue = PROFILES.get(level.casefold(), {}).get(key, (None, None))
        if ((family, model) != (FAMILY, MODEL)
                or expected != weight or owned is None or rescue not in owned
                or not set(range(key, key+weight)) <= owned):
            raise ValueError(f"{level} generated Lum {key} lacks World ownership")
        current = remaining(key, owned)
        if current > ledger[-5] or (departure and current != ledger[-5]):
            raise ValueError(f"{level} generated Lum {key} contradicts the stage count")

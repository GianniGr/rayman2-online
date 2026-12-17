"""Read-only PC driver selectors. Run python -B -m actors.razor_driver_profiles."""
from campaign import razor_party_profiles as party
from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


def verify(base=None):
    base = levels() if base is None else base
    data = read_level(base, check_rhop.NAME, check_rhop.KNOWN)
    check_rhop.verify(data)
    # Reuse the installed Fix action scans, literal Ray, C2 activation,
    # mount, energy and gate link/typed-field checks.
    party.scripts(data, party.fixed(read_level(base, "Fix.sna")))
    word, ptr = cage_readers(data)
    actors = {row[1]: row for row in party.ACTORS}

    def rule(uid, behavior, index, rules, fields, size):
        m = mind(data, ptr, actors[uid])
        desc = ptr(ptr(ptr(m + 12)))
        table = ptr(ptr(m))
        require(word(table + 4) == (21 if uid == 24 else 4) and
                data[desc + 12] == fields and word(desc + 8) == size,
                f"Wrong #{uid} script/DSG schema")
        if uid == 24:
            reflex = ptr(ptr(m) + 4)
            require(word(reflex + 4) == 3 and word(reflex) + 2 * 12 == 0x7916c1c,
                    "Wrong #24 launch reflex R3")
        row = ptr(table) + (behavior - 1) * 12
        require(data[row + 8] == rules, f"Wrong #{uid} I{behavior} rule count")
        return ptr(ptr(row) + (index - 1) * 4)

    steer = rule(24, 13, 3, 4, 46, 190)
    nodes(data, steer + 9 * 8, (39, 0x7916e60))
    macro = ptr(ptr(ptr(steer + 9 * 8)))
    # The analog read is inside #24's macro, before the axis fields.
    # It runs through the camera ultra operator, not a second actor step.
    nodes(data, macro + 3 * 8, (2, 24), (23, 0x1b4e54), (4, 346),
          (2, 12), (23, 0x1a22d8), (11, 74), (13, 0x3f800000), (12, 0),
          (2, 12), (23, 0x1a22d8), (11, 73), (12, 1), (12, 1), (12, 1))
    for n, axis in ((20, 13), (30, 13), (38, 12), (49, 12), (52, 14)):
        nodes(data, macro + n * 8, (9, axis))
    nodes(data, macro + 57 * 8, (1, 44), (14, 0x199164), (1, 44), (14, 0x19911c))

    fire = rule(25, 3, 1, 1, 13, 57)
    nodes(data, fire + 8 * 8, (1, 45), (14, 0x199134), (1, 7), (11, 1), (13, 0),
          (1, 48), (11, 12), (12, 200), (0, 8), (2, 11), (11, 2),
          (3, 66), (23, 0x7e513d4), (9, 0), (0, 0), (1, 49), (11, 2))
    require(data[fire + 75 * 8 + 6] == 0 and
            [n for n in range(75) if data[fire + n * 8 + 7] == 3 and
             word(fire + n * 8) == 66] == [19], "Unexpected #25 I3 allocation site")

    gate = rule(28, 1, 1, 1, 22, 45)
    nodes(data, gate + 53 * 8, (0, 1), (11, 3), (0, 8), (4, 69), (28, 0x791abac),
          (0, 9), (0, 0), (1, 0), (1, 0), (1, 2), (2, 24), (11, 4),
          (1, 75), (12, 12), (1, 44), (14, 0x19911c), (1, 44), (14, 0x199134),
          (0, 8), (4, 69), (28, 0x791abac))


if __name__ == "__main__":
    verify()
    print("PASS Rhop_10 PC #24 I13/R3 steering, #25 I3r1 fire and #28 I1r1 gate selectors")

"""Check the installed Rhop guest visual and mount selectors, read-only.

Run python -B -m view.razor_view_profiles [Levels]. This checks the PC data,
not whether a live host actually boarded or a viewport displayed the hull.
"""
import argparse
from pathlib import Path
import re
import struct

from combat import check_rhop
from qa.first_cage import cage_readers
from qa.grapple_script import read_level, require
from qa.mask_profiles import levels, mind, nodes


SHELL = (0x7e2d, 24, 17, 22, "OLD_MIC_Obus_Complexe_I1")
PROP = (0x17a6d, 52, 31, 40, "SUN_Obus_Cine_C2")
C2 = (0x1787d, 51, 15, 39, "SUN_THX_C2")


def verify(data):
    word, ptr = cage_readers(data)
    shell, prop, film = (mind(data, ptr, actor) for actor in (SHELL, PROP, C2))
    require(len({shell, prop, film}) == 3, "Aliased Rhop cast")

    def field(brain, slot, offset, kind):
        memory = ptr(brain + 12)
        desc = ptr(ptr(memory))
        require(slot < data[desc + 12] and offset < word(desc + 8) and
                struct.unpack_from("<II", data, ptr(desc + 4) + slot * 16) == (offset, kind),
                f"Wrong DSG d{slot}")
        values = [ptr(memory + n) + offset for n in (4, 8) if word(memory + n)]
        require(values, f"Missing DSG d{slot}")
        return values

    # #51 d45 is the gameplay shell. The movie's d0[8] is another object.
    require(all(word(x) == word(SHELL[0] + 12) for x in field(film, 45, 2348, 9)) and
            all(word(x + 8 + 8 * 4) == word(PROP[0] + 12) for x in field(film, 0, 0, 18)),
            "C2 shell/prop links changed")
    require(all(data[x] == 0 for x in field(shell, 32, 183, 0)), "Already mounted at load")
    table = ptr(ptr(shell))
    require(word(table + 4) == 21, "Wrong #24 intelligence table")
    rule = ptr(ptr(ptr(table)) + 4)
    nodes(data, rule + 26 * 8, (39, 0x7916e70))
    launch = ptr(ptr(ptr(rule + 26 * 8)))
    nodes(data, launch + 34 * 8, (39, 0x7916e00))
    mount = ptr(ptr(ptr(launch + 34 * 8)))
    nodes(data, mount + 11 * 8, (4, 83), (0, 11))  # SetMainActor(Me)
    nodes(data, mount + 22 * 8, (2, 11), (11, 32), (12, 1))
    nodes(data, launch + 60 * 8, (4, 71), (28, word(table) + 12 * 12), (28, 0x7916c1c))

    # WideTbl / WidePO / WideVS / WideGeo document the PC layouts. Both
    # actors may lack dynamic children. Use the fixed initial table only.
    def objects(actor, count):
        so = ptr(actor[0] + 12)
        require(word(so) == 2, "Not an actor")
        obj = ptr(so + 4)
        data3d = ptr(obj)
        t = ptr(data3d + 12)
        require(ptr(data3d + 16) == t and word(t + 12) & 0xffff == count,
                f"Wrong object table for #{actor[1]}")
        return ptr(t + 4)

    entry = objects(SHELL, 36)
    require(entry != objects(PROP, 74) and not word(entry) and word(entry + 8) == 255 and
            word(entry + 12) & 0xffff == 0, "Wrong physical hull entry")
    po = ptr(entry + 4)
    vs = ptr(po)
    require(word(vs + 4) == 1 and 1.14 < struct.unpack_from("<f", data, ptr(po + 8) + 12)[0] < 1.15,
            "Unexpected hull LOD or bounding sphere")
    geo = ptr(ptr(vs + 12))
    require(struct.unpack_from("<HH", data, geo + 44) == (19, 2), "Wrong shell geometry")
    points = [struct.unpack_from("<fff", data, ptr(geo) + i * 12) for i in range(19)]
    # A hexagonal tail and wider shoulder taper to a single +Z tip.
    for ring, z, radius in ((points[:6], -.56, .245), (points[6:12], .65, .60)):
        require(all(abs(h - z) < .02 and abs((x*x + y*y)**.5 - radius) < .02
                    for x, y, h in ring), "Unexpected shell orientation")
    x, y, z = points[12]
    require(abs(x) < .01 and abs(y) < .01 and abs(z - 1.30) < .02, "Wrong shell nose")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path, nargs="?")
    args = parser.parse_args()
    verify(read_level(args.base or levels(), check_rhop.NAME, check_rhop.KNOWN))
    header = Path(__file__).with_name("oso_razor_view.h").read_text(encoding="utf-8")
    for name, value in zip(("ID", "FAMILY", "MODEL"), SHELL[1:4]):
        require(re.search(rf"\bOSO_RAZOR_{name}\s*=\s*{value}\b", header),
                f"Guest {name} disagrees with retail #24")
    print("PASS Rhop_10 #24 17/22 mount, C2 #52 exclusion, rigid hull PO[0] +Z")


if __name__ == "__main__":
    main()

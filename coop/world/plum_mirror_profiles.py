"""Read-only PC pose, consumer and relay audit: python -B -m world.plum_mirror_profiles."""
import struct
from pathlib import Path

from net.protocol import valid_world
from net.server import legacy_world
from qa.grapple_script import require
from qa.mask_profiles import image, levels
from world.plum_key_profiles import PAIRS, Script, verify as verify_keys


def display(s, actor, socket):
    p, w = s.ptr, s.word
    std = actor[0]
    data = p(p(p(std + 12) + 4))
    require(w(std + 16) == 5 and not w(std + 32) and not s.data[std + 40]
            and w(data + 0x94) == (10 if socket else 1)
            and w(data + 0x80) >> 16 == (7 if socket else 1)
            and w(data) == w(data + 4) == w(data + 8) == w(p(data + 20) + 16)
            and w(data + 12) == w(data + 16)
            and w(p(data + 12) + 12) == (3 if socket else 1),
            f"#{s.uid} display storage")
    # State lists are singly linked on this PC image. No runtime offset math.
    expected = ((341, 60, 30, 7, 1), (342, 1, 30, 1, 0), (343, 60, 30, 7, 2)) if socket else (
        (346, 1, 25, 1, 0), (347, 1, 30, 1, 0), (346, 1, 25, 1, 0),
        (346, 1, 25, 1, 0), (346, 1, 25, 1, 0), (346, 1, 25, 1, 0), (348, 16, 25, 1, 0))
    states = []
    link = data
    for clip, frames, rate, elements, events in expected:
        state = p(link)
        anim = p(state + 4)
        require(struct.unpack_from("<HBB", s.data, anim) == (frames, rate, elements)
                and w(anim + 24) == clip + (events << 16)
                and bool(w(anim + 4)) == bool(events) and not any(s.data[anim + 8:anim + 24]),
                f"#{s.uid} unexpected clip {clip}")
        states.append(w(link))
        link = state
    require(not w(link), f"#{s.uid} unexpected additional state")
    if socket:
        first, empty, transition = states
        s.check(0x1a320f, 15, (3, 4, 72), (4, 24, empty))
        s.check(0x1a32e3, 4, (2, 4, 72), (3, 24, first))
        second = p(p(data))
        require(w(second + 16) == 1 and w(p(second + 8) + 4) == first
                and w(p(second + 8) + 8) == transition and w(p(second) + 32) == first
                and w(p(data) + 32) == first and w(second + 32) == empty,
                "Socket empty -> transition -> lit loop")
        return
    flight, _, held, rest, dock = states[:5]
    s.check(0x1a860b, 19, (2, 4, 72), (3, 24, held))
    s.check(0x1a86e7, 11, (2, 4, 72), (3, 24, flight))
    s.check(0x1a7873, 46, (5, 4, 72), (6, 24, rest))
    s.check(0x1a8d0b, 0, (1, 4, 72), (2, 24, dock))
    s.check(0x1a8fc7, 33, (4, 4, 72), (5, 24, dock))
    macro = 0x1a8c5f
    s.check(0x1a7873, 6, (1, 39, s.macro(7, 2, macro)))
    s.check(macro, 0, (1, 0, 0), (2, 1, 4), (3, 11, 1), (3, 12, 0), (1, 0, 8),
            (2, 4, 94), (3, 31, w(data + 12)), (1, 0, 9), (2, 0, 0), (3, 1, 4),
            (4, 11, 1), (4, 12, 1), (2, 0, 8), (3, 4, 94), (4, 31, 0x7e7aa30),
            (2, 0, 9), (3, 4, 94), (4, 31, 0x7e7aa5c), (0, 8, 0))
    for node, target in ((6, 0x7b9520c), (17, 0x7b957a8)):
        table = p(macro + node * 8)
        element = p(table + 4)
        require(w(table + 12) == 1 and not w(element) and w(element + 4) == target
                and not (w(element + 12) & 0xffff), "M2 colour mesh")


def consumers(data):
    # These are gameplay reads: copying AIUser1 to the guest is unsafe.
    door = Script(data, (0xfb25, 68, 26, 33, "YAL_STN_tour_nique_I2"))
    table = door.table(0, 4, 0x1b08c7)
    for index, field, root in ((2, 1, 0x1b09ff), (4, 0, 0x1b0c9f)):
        ref = door.word(PAIRS[1-field][1][0] + 12)
        door.field(7, 22, field, field * 4, 9, ref)
        door.check(door.rule(table, index, root), 0, (1, 0, 0), (2, 2, 24),
                   (3, 11, field), (3, 1, 75), (4, 12, 28), (1, 0, 8))
    for index, offset in enumerate((0x1550d, 0x15805)):
        cam = Script(data, (offset, 99 + index, 29, 41, f"YAL_MIC_CameraCinoche_I{index+1}"))
        cam.field(25, 95, 4, 12, 9, cam.word(PAIRS[index][1][0] + 12))
        cam.check(cam.rule(cam.table(0, 8, 0x1b8783), 3, 0x1b89b7), 2,
                  (3, 2, 24), (4, 11, 4), (4, 1, 75), (5, 12, 28))


def protocol():
    for key, socket, _ in PAIRS:
        for pose in (5, 7, 13, 15):
            for tag in ((16, 32, 48, 64) if pose == 13 else (0, 96, 128)):
                rows = (f"{key[1]},boule_magique,SUN_magic_key,14,0,0,1,2,3,{tag | pose} "
                        f"{socket[1]},magie,SUN_magie_simpl,14,0,0,4,5,6,{pose}")
                line = f"WORLD 123 12 12 2 0 {rows}\n".encode()
                old = legacy_world(line)
                require(valid_world(line.split()[2:]) and valid_world(old.split()[2:])
                        and all(r.count(b",") == 8 for r in old.split()[6:]), "WORLD/DETAILS mismatch")


def verify(base=None):
    base = levels() if base is None else Path(base)
    pairs = verify_keys(base)
    data = image(base, "Plum_10")
    for ball, socket, _ in PAIRS:
        display(Script(data, ball), ball, False)
        display(Script(data, socket), socket, True)
    consumers(data)
    protocol()
    return pairs


if __name__ == "__main__":
    for key, socket, colour in verify():
        print(f"PASS Plum_10 PC #{key} -> #{socket} colour={colour}: mesh, clips, consumers, DETAILS")

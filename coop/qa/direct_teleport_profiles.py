"""Read-only PC direct teleport audit: python -B -m qa.direct_teleport_profiles.

Check the installed images AND the runtime matcher against independently
pinned controller identities, entry offsets, exit bytes and request sites.
This validates script structure, not activation or arrival in a live game.
"""
import ast
from dataclasses import dataclass
import json
from pathlib import Path
import re
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


@dataclass(frozen=True)
class Profile:
    level: str
    name: str
    destination: str
    uid: int
    family: int
    model: int
    radius: int
    previous: int
    selector: int
    rule: int
    standard: int
    entry: int
    request: int
    digest: str


PROFILES = (
    Profile("Seat_10", "VIM_STH_teleport_I1", "seat_11", 42, 27, 33, 5, 40, 41, 6,
            0xbfc9, 0x11e51f, 0x11dbd7,
            "7edf067907f392f5786df9cc2e3d4f5ce21fba8232d7660617ed3ac8ffaadf28"),
    Profile("Morb_10", "DS1_STH_teleport_Fin", "morb_20", 111, 34, 48, 7, 120, 215, 27,
            0x20359, 0x17122f, 0x170fa7,
            "537e60bb291c43585bbf5fca46aafd59766c46688563a1ff71ce2ba8726a8f03"),
    Profile("Helic_10", "JEZ_teleport_SortieHelic10", "helic_20", 56, 23, 32, 3, 105, 110, 17,
            0xcdd5, 0xee99f, 0xee3eb,
            "a98b2cf52c1bf93cae09306b70b8bb26a05b5bec1b4bdc603a990cad6e3e689d"),
    Profile("Bast_10", "JEZ_teleportVersCask10", "cask_10", 71, 29, 39, 6, 130, 70, 3,
            0x15ded, 0x14a1e7, 0x1497ab,
            "a3e827572787b11a79baf057fba2029d64e5b6c49c82346203b4ad7825996618"),
    Profile("Vulca_10", "OLD_STH_teleport_I1", "vulca_20", 90, 26, 40, 3, 135, 137, 19,
            0x17f3d, 0xe9643, 0xe9133,
            "fcc77e18f0084bf26b2781e57f716ac49535a1c445c8ae788ba1cb4aea315104"),
    Profile("Learn_40", "JCP_STH_teleport_I1", "ball", 59, 24, 35, 5, 12, 222, 29,
            0xfab1, 0xefa63, 0xef87f,
            "2aefeda8e55caf6d1370f6ec03a165b06b43873c60ac045d0a26fd04b3b4fc38"),
)
FIXED = ((0x2e4, "Rayman", 0x1a22d8), (0x12e60, "StdCamer", 0x1b4e54),
         (0x13ae4, "global", 0x1b5ad8))


def levels():
    settings = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    return Path(settings["gog"]).parent / "Data/World/Levels"


def runtime_specs():
    header = (ROOT / "campaign/oso_direct_teleport.h").read_text(encoding="ascii")

    def rows(name):
        body = re.search(r"oso_direct_" + name + r"\[\]=\{([^;]+)\};", header)
        require(body, f"Missing runtime table {name}")
        return ast.literal_eval("[" + body[1].replace("{", "(").replace("}", ")") + "]")

    require(rows("profiles") == [(p.level, p.name, p.destination, p.uid, p.family, p.model,
                                   p.radius, p.previous, p.selector, p.rule) for p in PROFILES],
            "Runtime allowlist differs from the verified direct profiles")
    return {k: rows(k) for k in ("init", "entry", "branch", "save", "select", "bast", "exit")}


def actor(data, ptr, std, uid, family, model, name):
    obj = ptr(ptr(std + 12) + 4)
    require(ptr(obj + 4) == std and data.startswith(name.encode() + b"\0", std + 80)
            and struct.unpack_from("<3I", data, std) == (family, model, uid - 1),
            f"Wrong actor {name} #{uid}")
    return ptr(ptr(obj + 12))


def fixed(data):
    word, ptr = cage_readers(data)
    for i, (std, name, reference) in enumerate(FIXED):
        mind = actor(data, ptr, std, i + 1, i, i, name)
        # Map SNA external references use the Fix block's +8 address bias.
        require(word(ptr(std + 12) + 4) + 8 == reference, f"Wrong fixed operand {name}")
        fields = ptr(ptr(ptr(ptr(mind + 12))) + 4)
        index, offset, kind, save = ((16, 515, 0, 0), (0, 463, 0, 0), (42, 144, 21, 128))[i]
        require(struct.unpack_from("<3I", data, fields + index * 16) == (offset, kind, save),
                f"Wrong fixed field {name}.{index}")


def nodes(data, at, expected, table=None, profile=None):
    word, ptr = cage_readers(data)
    for j, (tag, depth, arg) in enumerate(expected):
        n = at + j * 8
        require((data[n + 7], data[n + 6]) == (tag, depth), f"Wrong node at {n:#x}")
        if tag == 28:
            ok = ptr(n) == table + (arg - 1) * 12
        elif arg == -5:
            ok = data.startswith(profile.destination.encode() + b"\0", ptr(n))
        elif arg == -4:
            ok = word(n) == profile.selector
        elif arg in (-1, -2, -3):
            ok = word(n) == FIXED[-arg - 1][2]
        else:
            ok = word(n) == arg
        require(ok, f"Wrong operand at {n:#x}")


def helic_gate(data):
    word, ptr = cage_readers(data)
    pad = actor(data, ptr, 0x18909, 120, 14, 52, "DS1_GEN_PTC_CodeActif_ActifSocle")
    action = actor(data, ptr, 0x18b01, 121, 14, 51, "DS1_GEN_PTC_Action_ActionTeleport")

    def initial(mind, index, kind=5):
        mem = ptr(mind + 12)
        field = ptr(ptr(ptr(mem)) + 4) + 16 * index
        require(word(field + 4) == kind, f"Wrong prerequisite field {index}")
        at = ptr(mem + 8) + word(field)
        return ptr(ptr(ptr(at) + 4) + 4) if kind == 9 else data[at] if kind == 0 else word(at)

    require((initial(pad, 2), initial(pad, 4), initial(pad, 6, 9), initial(pad, 7)) ==
            (1, 0, 0x18b01, 37), "Wrong Helic pad prerequisites")
    require((initial(action, 12), initial(action, 0), initial(action, 1, 9),
             initial(action, 2), initial(action, 3, 0)) == (0, 30, 0xcdd5, 17, 0),
            "Wrong Helic action prerequisites")
    gate = ptr(ptr(ptr(ptr(ptr(pad))) + 12))
    enable = ptr(ptr(ptr(ptr(ptr(action)))))
    require((gate, enable) == (0x1138df, 0x111c1f), "Wrong Helic prerequisite rules")
    nodes(data, gate, [(0,1,0),(1,2,4),(11,3,2),(11,3,4),(0,1,8),(2,2,5),(2,3,12),
                       (2,4,25),(35,5,0x793ed2c),(11,5,6),(11,4,12),(11,3,7),
                       (2,2,24),(11,3,6),(4,3,174),(12,4,17),(12,4,0)])
    nodes(data, enable, [(0,1,0),(1,2,9),(11,3,12),(11,3,0),(0,1,8),(0,2,0),(11,3,2),
                         (0,2,8),(2,3,24),(11,4,1),(4,4,174),(11,5,2),(11,5,3)])


def check(data, p, specs):
    word, ptr = cage_readers(data)
    mind = actor(data, ptr, p.standard, p.uid, p.family, p.model, p.name)
    disabled = 0x10000 if p.level in ("Helic_10", "Learn_40") else 0
    require(all(word(p.standard + off) & 0x10000 == disabled for off in (36, 44)),
            "Wrong NoAI gate")
    if p.level == "Helic_10":
        helic_gate(data)
    if p.level == "Learn_40":
        from campaign.prelude_profiles import controller
        controller(data)
    mem = ptr(mind + 12)
    model = ptr(ptr(mem))
    fields = ptr(model + 4)
    layout = [(165,0),(0,17),(4,7),(164,2),(163,2),(162,2),(161,2),
              (8,22),(56,5),(60,11),(72,5),(160,2),(76,9)]
    require(word(model + 8) == 166 and data[model + 12] == len(layout) and all(
        struct.unpack_from("<3I", data, fields + 16*i) == (offset, kind, 0)
        for i, (offset, kind) in enumerate(layout)), "Wrong teleport DSG layout")
    for slot in (4, 8):
        buf = ptr(mem + slot)
        require(struct.unpack_from("<f", data, buf + 4)[0] == p.radius and
                data[buf+161:buf+166] == bytes((0, p.selector, 1, p.previous, 0)),
                "Not a verified direct configuration")
    script = ptr(ptr(mind))
    table = ptr(script)
    require(word(script + 4) == 6 and ptr(script + 8) == table and
            [data[table + i*12 + 8] for i in (0,1,2,4)] == [1,34,1,1],
            "Wrong teleport intelligence table")

    def rule(behavior, number=1):
        return ptr(ptr(table + 12*(behavior-1)) + 4*(number-1))

    require(rule(3) == p.entry, "Wrong range site")
    for behavior, key in ((1,"init"), (3,"entry"), (5,"branch"), (2,"save")):
        nodes(data, rule(behavior), specs[key], table, p)
    # All 33 selectors use the same DSG; rule 1 has a 12-node prologue.
    matching = []
    for k in range(1, 34):
        start = rule(2, k) + (96 if k == 1 else 0)
        value = word(start + 24)
        nodes(data, start, [(0,1,0),(1,2,4),(11,3,5),(12,3,value),(0,1,8)])
        if value == p.selector:
            matching.append(k)
    require(matching == [p.rule], "Ambiguous teleport selector")
    selected = specs["select"] + (specs["bast"] if p.level == "Bast_10" else [])
    require(rule(2, p.rule) + len(selected)*8 == p.request, "Wrong request offset")
    nodes(data, rule(2, p.rule), selected + specs["exit"], table, p)


def image(base, p):
    name = f"{p.level}/{p.level}.sna"
    return read_level(base, name, {name: p.digest})


def verify(base):
    specs = runtime_specs()
    from campaign.prelude_profiles import fixed as prelude_fixed
    prelude_fixed(read_level(base, "Fix.sna"))
    for p in PROFILES:
        check(image(base, p), p, specs)


if __name__ == "__main__":
    verify(levels())
    for p in PROFILES:
        print(f"{p.level} #{p.uid} <{p.radius} {p.previous}/1 -> {p.selector} "
              f"I2 r{p.rule}@{p.request:#x} {p.destination} verified")

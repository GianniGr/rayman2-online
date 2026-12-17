"""Read-only PC guardian mask checks. Run python -B -m qa.mask_profiles.

Optional --survey FILE checks Poloc playback identities in a map survey trace.
Repeat --saved LEVEL FILE for OSP2 transfers or sealed .osc checkpoint slots.
Neither script predicates nor a saved bit alone prove a played acquisition.
"""
import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import struct

from net import checkpoints as cp
from net.progress import _decode
from qa.checkpoint_live import world_fields
from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require


@dataclass(frozen=True)
class Mask:
    source: str
    scene: str
    key: int
    icon: int
    # Actor tuples: StandardGame offset, one-based UID, family, model, name.
    senders: tuple
    request_node: int
    controller: tuple
    partner: tuple
    signal: int
    signal_node: int
    key_node: int


MASKS = (
    Mask("Water_20", "Poloc_10", 1112, 3,
         ((0x6c85, 36, 15, 20, "MOM_Ray_Water20"),), 191,
         (0x7bd, 12, 10, 11, "NIK_OLD_THX"), (0x1c95, 15, 12, 14, "NIK_Cine_Polochus"),
         2, 32, 38),
    Mask("Plum_10", "Poloc_20", 1113, 1,
         ((0x17571, 110, 31, 44, "SDZ_RayDum"),), 109,
         (0xa61, 13, 10, 12, "NIK_OLD_THX"), (0xc75, 14, 11, 13, "NIK_Cine_Poloc"),
         12, 127, 142),
    Mask("Helic_30", "Poloc_30", 1114, 4,
         ((0x65dd, 27, 18, 22, "NIK_Ray_Helic30"), (0x7c61, 31, 18, 22, "NIK_Ray_Helic30D")), 125,
         (0xa61, 13, 10, 12, "NIK_OLD_THX"), (0xc75, 14, 11, 13, "NIK_cine_poloc2"),
         56, 15, 30),
    Mask("Mine_10", "Poloc_40", 1115, 2,
         ((0x9405, 39, 21, 29, "MOM_Ray_Mines10"), (0xd189, 46, 21, 29, "MOM_Ray_Mines10_2")), 100,
         (0x7bd, 12, 10, 11, "NIK_OLD_THX"), (0xa69, 13, 11, 12, "NIK_cine_poloc2"),
         2, 38, 53),
)

DIGESTS = {
    "Water_20": "d986bece036f5ff983be0df563d5d059c3f5628972a3f4a04b67baf0200b02ec",
    "Plum_10": "cabf231bb1309a84ea1e69a455733fd72e424d7a286ae79b3cf5a1bcc05d3bf7",
    "Helic_30": "dc96c3467751f2ed625bd708b15263d203068bc2d11b0938a5b36f5624067c3d",
    "Mine_10": "9bc24981603cc8103ac3f998ee4e57d733300fae5eb3ae3a4a1254845cb080a2",
    "Poloc_10": "cee5defabfdb1c5fd690ff370eef4f79ba6fcecda632b1d6b0a8d5a68c5cf996",
    "Poloc_20": "acb370e2de5edb5650d25b4c468a99b55ce030b4782ee031dc1e2d04ebe31000",
    "Poloc_30": "826da81a7cad51751ea627bce5708cf499a633712000c2167b235471fbd41558",
    "Poloc_40": "8bd7f31e7f91872d4a741eb6b743a868b40a8ef6f19822dc1a18c690d2d0422a",
}


def levels():
    settings = json.loads((ROOT / "patched/local.json").read_text(encoding="utf-8-sig"))
    return Path(settings["gog"]).parent / "Data/World/Levels"


def image(base, level):
    name = f"{level}/{level}.sna"
    return read_level(base, name, {name: DIGESTS[level]})


def nodes(data, start, *expected):
    # Some nested cinematic branches exceed grapple_script.matches' depth 16.
    for i, (kind, argument) in enumerate(expected):
        offset = start + i * 8
        value, _, depth, tag = struct.unpack_from("<IHBB", data, offset)
        require(depth and (tag, value) == (kind, argument), f"Wrong script node at {offset:#x}")


def mind(data, ptr, actor):
    std, uid, family, model, name = actor
    obj = ptr(ptr(std + 12) + 4)
    require(ptr(obj + 4) == std and data.startswith(name.encode() + b"\0", std + 80)
            and struct.unpack_from("<3I", data, std) == (family, model, uid - 1),
            f"Wrong actor {name} #{uid}")
    return ptr(ptr(obj + 12))


def messages(data, ptr, actor):
    table = ptr(ptr(ptr(mind(data, ptr, actor))))
    rule = ptr(ptr(table + 12))  # intelligence 2, rule 1
    nodes(data, rule, (2, 11), (11, 0), (3, 46), (0, 11))
    return rule


def destination(data, ptr, at, level):
    nodes(data, at - 8, (4, 86), (20, struct.unpack_from("<I", data, at)[0]))
    require(data.startswith(level.lower().encode() + b"\0", ptr(at)), f"Wrong target {level}")


def source_script(data, mask):
    # Instances sharing a model can request the same map. This does not
    # identify which instance actually received the message during play.
    _, ptr = cage_readers(data)
    for actor in mask.senders:
        rule = messages(data, ptr, actor)
        at = rule + mask.request_node * 8
        # Mine's branch also sets 1117, not the fourth mask.
        back, signal = {"Plum_10": (13, 99), "Mine_10": (12, 10)}.get(mask.source, (6, 99))
        nodes(data, at - back * 8, (0, 0), (1, 4), (11, 0), (12, signal), (0, 8))
        if mask.source == "Mine_10":
            nodes(data, at - 7 * 8, (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (12, 1117), (12, 1))
        destination(data, ptr, at, mask.scene)


def scene_script(data, mask):
    word, ptr = cage_readers(data)
    controller = mind(data, ptr, mask.controller)
    storage = ptr(controller + 12)
    fields = ptr(ptr(ptr(storage)) + 4)
    require(struct.unpack_from("<3I", data, fields + 49 * 16) == (2384, 5, 0)
            and struct.unpack_from("<3I", data, fields + 4 * 16) == (100, 9, 0),
            "Wrong THX key or actor field type")
    for slot in (4, 8):  # Current and initial DSG buffers
        buf = ptr(storage + slot)
        require(word(buf + 2384) == mask.key, f"{mask.scene} wrong DSG 49 key")
        require(ptr(ptr(ptr(buf + 100) + 4) + 4) == mask.partner[0],
                f"{mask.scene} wrong DSG 4 actor binding")

    table = ptr(ptr(ptr(controller)))
    world = ((2, 12), (23, 0x1b5ad8), (11, 42))
    # OLD_THX tests ownership in behavior 1 and sets that same bit in 2.
    nodes(data, ptr(ptr(table) + 12) + 6 * 8, (3, 248), *world, (11, 49), (11, 115))
    nodes(data, ptr(ptr(table + 12)) + 15 * 8, (4, 351), *world, (11, 49), (12, 1))

    # Each partner model has TWO literal writes. Check the branch matching
    # this scene's configured key, not simply the first SetBooleanInArray.
    rule = messages(data, ptr, mask.partner)
    signal = rule + 8 * mask.signal_node
    write = rule + 8 * (mask.key_node - 4)
    nodes(data, signal - 24, (0, 0), (1, 4), (11, 0), (12, mask.signal), (0, 8))
    require(all(data[i + 6] > data[signal + 14] for i in range(signal + 16, write + 1, 8)),
            "Mask write outside signal branch")
    nodes(data, write, (4, 351), *world, (12, mask.key), (12, 1))
    exit_node = rule + 8 * (309 if mask.key < 1114 else 310)
    nodes(data, exit_node - 13 * 8, (0, 0), (1, 4), (11, 0), (12, 99), (0, 8))
    destination(data, ptr, exit_node, "Raycap")


def fixed_script(data):
    word, ptr = cage_readers(data)
    world = mind(data, ptr, (0x13ae4, 3, 2, 2, "global"))
    storage = ptr(world + 12)
    field = ptr(ptr(ptr(storage)) + 4) + 42 * 16
    require(struct.unpack_from("<3I", data, field) == (144, 21, 0x80)
            and struct.unpack_from("<2I", data, ptr(storage + 4) + word(field)) == (5, 45),
            "Expected player-saved World IntegerArray[45]")
    for i, mask in enumerate(MASKS):
        at = 0x6d5a11 + i * 0x100
        nodes(data, at - 40, (0, 0), (3, 248), (2, 12), (23, 0x1b5ad0), (11, 42),
              (12, mask.key), (0, 8), (4, 503))
        require(ptr(ptr(at - 16) + 4) == 0x13ae4, "Wrong HUD World reference")
        nodes(data, at + 14 * 8, (0, 9), (4, 503))
        for offset, suffix in ((12, ""), (25, "b")):
            texture = at + offset * 8
            nodes(data, texture, (32, word(texture)), (12, 15 + i))
            name = f"textures_objets\\divers\\mask{mask.icon}{suffix}_ico_nz.tga\0"
            require(data.startswith(name.encode(), ptr(texture) + 214), "Wrong mask icon")


def verify(base):
    fixed_script(read_level(base, "Fix.sna"))
    for mask in MASKS:
        source_script(image(base, mask.source), mask)
        scene_script(image(base, mask.scene), mask)


def survey(lines):
    """Require both actors and a same-tick AUTO scene within one visit."""
    seen = set()
    current = None
    for line in lines:
        parts = line.lower().split()
        if parts[:1] == ["visit"]:
            current = next((m for m in MASKS if parts[2:] == [m.scene.lower()]), None)
            start = playback = None
            partner = auto = False
        if not current:
            continue
        thx = current.controller[1:4]
        if len(parts) == 9 and parts[0] == "edge" and parts[2] == current.scene.lower():
            edge = tuple(map(int, parts[3:]))
            if edge == (*thx, 0, 1, 6):
                start = int(parts[1])
            elif edge == (*thx, 0, 6, 4) and start and int(parts[1]) > start:
                playback = parts[1]
            elif edge == (*current.partner[1:4], 0, 1, 2):
                partner = True
        elif len(parts) == 5 and parts[:4] == ["auto", playback, "scene", str(thx[0])]:
            auto = int(parts[4]) > 0
        if partner and auto:
            seen.add(current.scene)
            current = None
    require(seen == {m.scene for m in MASKS}, f"Incomplete Poloc playback survey: {sorted(seen)}")


def saved(level, raw):
    if raw.startswith((b"OSP2", b"OSP3")):
        require(cp.valid_entry(raw, level), "Invalid World transfer")
        state = raw
    else:
        record = _decode(raw, level)
        require(record, "Invalid checkpoint slot")
        state = record[2]
    require(cp.registered_world(state), "Missing complete registered World")
    value = int.from_bytes(world_fields(state)["42[34]"][-1], "little")
    # fn_p_stSetBooleanInArray subtracts one before indexing the array.
    keys = [m.key for m in MASKS if value & (1 << ((m.key - 1) % 32))]
    return dict(level=level, tick=cp.HEADER.unpack_from(state)[2], cell34=value, masks=keys)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--survey", type=Path)
    parser.add_argument("--saved", nargs=2, action="append", default=[], metavar=("LEVEL", "FILE"))
    args = parser.parse_args()
    verify(levels())
    for m in MASKS:
        protected = m.key in cp.LOCAL_AWARDS.get(m.scene.lower(), ())
        print(f"{m.source} -> {m.scene} THX {m.controller[1]}, partner {m.partner[1]} "
              f"signal {m.signal}: World 3 DSG 42 key {m.key}, cell 34 bit {(m.key-1)%32}, "
              f"local award protection={protected}")
    if args.survey:
        with args.survey.open() as trace:
            survey(trace)
        print("Verified four Poloc playback starts")
    for level, path in args.saved:
        print(json.dumps(saved(level, cp.bounded(Path(path), cp.MAX_STATE + 544))))


if __name__ == "__main__":
    main()

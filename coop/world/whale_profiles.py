"""Verify the PC whale/air-bubble pair; optionally pipe the rules to the x86 fixture.

python -B -m world.whale_profiles [--fixture PATH/TO/test_whale.exe]
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess

from qa.grapple_script import matches, read_level, require
from qa.mask_profiles import levels
from world.lum_inventory import actors, Script


IMAGES = {
    "Whale_05": ("dd907ddd68e66dcf5774cab2df33c6db36c6b3e6da889d6c351877d26bdd44bd",
                 (0x9fa6b, 0x9ffb3, 0xa011f, 0x982ff, 0x9842b, 0x9847f, 0x98593, 0x98677)),
    "Whale_10": ("277e9ff46ba023af30e0870c535643c1224a9ee440d617a106eb23bce85bb449",
                 (0xcdcc7, 0xce20f, 0xce37b, 0xc8497, 0xc85c3, 0xc8617, 0xc872b, 0xc880f)),
}


def rule(data, root):
    fingerprint = 2166136261
    for i in range(256):
        arg, skip, depth, kind = struct.unpack_from("<IHBB", data, root + 8*i)
        require(not skip and bool(depth) == (kind != 8), f"Invalid node at {root:#x}+{i}")
        for word in (depth, kind, 0 if kind >= 23 else arg):
            fingerprint = ((fingerprint ^ word) * 16777619) & 0xffffffff
        if kind == 8:
            return data[root:root+8*(i+1)], (i+1, fingerprint)
    raise ValueError(f"Unterminated rule at {root:#x}")


def verify(base, fixture=None):
    header = Path(__file__).with_name("oso_whale.h").read_text(encoding="utf-8")
    signatures = {(int(n), int(h, 16)) for n, h in re.findall(r",(\d+),0x(\w{8})u\)", header)}
    for index, (level, (digest, offsets)) in enumerate(IMAGES.items()):
        filename = f"{level}/{level}.sna"
        data = read_level(base, filename, {filename: digest})
        roster, labels = actors(data)
        whale, = [a for a in roster if labels[a.model] == "CHR_Baleine_a_bulles"]
        child, = [a for a in roster if labels[a.model] == "MIC_LumsBulle"]
        s = Script(data, whale)
        w, p = s.w, s.p
        require(whale.family == 13 and child.family == 9 and data[whale.std+40] == 0
                and not data[whale.std+41] & 16 and data[child.std+41] & 16
                and w(child.std+20) == 0, f"{level} fixed/template flags")
        require(s.size == 183 and len(s.fields) == 29 and
                [s.fields[i] for i in (5, 7, 10, 11, 14, 17, 20, 26)] ==
                [(20, 7, 0), (28, 5, 0), (48, 7, 0), (52, 7, 0), (72, 11, 0),
                 (92, 9, 0), (182, 0, 0), (180, 0, 0)], f"{level} controller DSG")
        pace, = struct.unpack_from("<f", data, s.buf+20)
        period = w(s.buf+28)
        profile = (whale.uid, whale.model, w(whale.std+20), child.uid, child.model, int(pace), period)
        require(pace == int(pace) and '{"' + level + '",' + ','.join(map(str, profile)) + '},' in header,
                f"{level} header mismatch")
        cruise, stop = s.rule(3), s.rule(4)
        reflex = p(p(s.model+4))+12
        emit = p(p(reflex))
        require(w(p(s.model)+4) == 4 and w(p(s.model+4)+4) == 2 and
                p(cruise+133*8) == s.table+36, f"{level} whale behavior table")
        for start, body, speed in ((cruise, 65, -25), (stop, 15, -5)):
            matches(data, start+8*body, (2, 11), (11, 14), (2, 12), (0, 12), (9, 1),
                    (2, 11), (2, 14), (11, 14), (12, speed & 0xffffffff),
                    (2, 24), (0, 12), (4, 277), (13, 0x3dcccccd),
                    (2, 24), (0, 12), (4, 276), (3, 53), (11, 14),
                    (2, 24), (0, 12), (4, 260), (12, 1))
        matches(data, emit+8*44, (2, 11), (11, 17), (3, 66), (23, w(emit+8*47)), (11, 9))
        b = Script(data, child, p(emit+8*47))
        require(w(emit+8*11) != w(emit+8*47) and w(p(b.model)+4) == 2 and b.size == 9
                and b.fields == [(0, 5, 0), (8, 1, 0), (4, 9, 0)], f"{level} F66 template")
        for entry, count in ((s.table+24, 2), (s.table+36, 1), (reflex, 1),
                             (b.table, 2), (b.table+12, 3)):
            require(not w(entry+4) and data[entry+8] == count, f"{level} rule table")
        roots = (cruise, stop, emit, b.rule(1), b.rule(1, 2), b.rule(2), b.rule(2, 2), b.rule(2, 3))
        require(roots == offsets, f"{level} unexpected script pointers")
        matches(data, roots[-2], (0, 0), (1, 6), (3, 3), (0, 12), (13, 0x41000000),
                (0, 8), (4, 382), (13, 0x42480000))
        matches(data, roots[-1], (0, 3), (1, 1), (1, 48), (11, 0), (12, 20000), (1, 5),
                (2, 12), (23, 0x1a22d8), (11, 9), (12, 25))
        scripts, actual = zip(*(rule(data, root) for root in roots))
        require(set(actual) == signatures, f"{level} interpreter signature drift")
        print(f"{level} #{whale.uid} d5={pace:g} d7={period} F66={emit+46*8:#x} "
              f"-> #{child.uid}: {sum(n for n, _ in actual)} nodes verified", flush=True)
        if fixture:
            subprocess.run([str(fixture.resolve()), str(index)], input=b"".join(scripts), check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--levels", type=Path)
    parser.add_argument("--fixture", type=Path)
    opt = parser.parse_args()
    verify(opt.levels or levels(), opt.fixture)

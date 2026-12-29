"""Verify retail PC timed supports. python -B -m world.collapse_profiles [--fixture]

--fixture also compiles and runs the isolated test in an x86 MSVC developer
shell. Its rule inputs and native interpreter excerpts live only in scratch.
"""
import argparse
from pathlib import Path
import re
import struct
import subprocess
import tarfile
import tempfile

from qa.first_cage import cage_readers
from qa.grapple_script import ROOT, read_level, require
from qa.mask_profiles import levels, nodes
from world.collapse_install import DISPATCH, HOOK
from world.lum_inventory import actors
from world.plum_key_profiles import Script


DIGESTS = {
    "Chase_10": "4a061ff7526a060821fe5d19e6e9b8fbc136e672ba2270664eb79b78e1f50bed",
    "Nave_10": "b7001f3322ff41accdca02857dad51cd1987444ff4e9c2ab7e9d6e8a53748ab1",
    "Nave_15": "361f3153bd11d6ac26184a72bf028e8f147abcb5df759c60417d9c5dca4cfa57",
    "Nave_20": "e0236a5064fcda5f2f6628027c5c30da28d8cc885955f24100beed9dc2222d30",
    "Cask_30": "a5a1956bfc85cb46810c8ac7cd4872afc5620637cfefc5e3737febb84af12eb9",
    "Cask_10": "586aa5d94c932b95a34c616809670114fcf44dbd06742a38b6686034889730b0",
    "Ski_60": "09428e6ac19d28bded987b6f823501d62cbc2372e8cad36ca1e32f727d099a7f",
}
KINDS = {"MIC_PasserelleMarais": "BRIDGE", "STN_varappe": "WALL",
         "STN_planches": "PLANK", "STN_filetGI": "NET"}
# Local behavior table, one-based intelligence and rule, decoded node address.
TABLES = {
    ("Chase_10", "BRIDGE"): (0x10a74f, 0x10ad57, 0x10a92b),
    ("Nave_10", "WALL"): (0xb40b3, 0xb4243, 0xb4597),
    ("Cask_30", "WALL"): (0xfbaa3, 0xfbc33, 0xfbf87),
    ("Nave_10", "PLANK"): (0xb245f, 0xb267b, 0xb3167, 0xb2a8b),
    ("Nave_15", "PLANK"): (0xbe3ab, 0xbe5c7, 0xbf0b3, 0xbe9d7),
    ("Nave_20", "PLANK"): (0xef4c7, 0xef6e3, 0xf01cf, 0xefaf3),
    ("Nave_10", "NET"): (0xba9bf, 0xbab17, 0xbac03),
    ("Nave_15", "NET"): (0xc26a3, 0xc27fb, 0xc28e7),
    ("Nave_20", "NET"): (0xf823f, 0xf8397, 0xf8483),
    ("Cask_10", "PLANK"): (0xc502f, 0xc524b, 0xc5d37, 0xc565b),
    ("Cask_30", "PLANK"): (0xfa4d7, 0xfa6f3, 0xfb1df, 0xfab03),
    ("Ski_60", "PLANK"): (0xb2a4b, 0xb2c67, 0xb3753, 0xb3077),
}
RULES = {
    "BRIDGE": (6, [(6, 1), (3, 1)]),
    "WALL": (6, [(2, 1), (4, 1)]),
    "PLANK": (9, [(2, 1), (7, 1), (5, 4)]),
    "NET": (4, [(2, 1), (4, 1)]),
}
RAY = (23, 0x1a22d8)
MAIN = (0, 12)


def fixed(data):
    hero = Script(data, (0x2e4, 1, 0, 0, "Rayman"))
    require(hero.obj + 8 == RAY[1], "Wrong fixed hero")
    hero.table(0, 46, 0x6b2621)
    hero.table(4, 16, 0x6c1be1)
    schema = hero.ptr(hero.brain+8)
    require(hero.word(schema+8) == 523 and data[schema+12] == 115, "Wrong hero memory")
    for i, offset, kind in ((8, 28, 5), (10, 518, 0), (11, 32, 11), (15, 48, 7),
                            (26, 88, 7), (27, 92, 7), (28, 96, 7), (59, 260, 9)):
        require(struct.unpack_from("<3I", data, hero.ptr(schema+4)+16*i) == (offset, kind, 0),
                f"Unexpected Ray.d{i}")
    return {hero.word(hero.ptr(hero.brain+offset))+12*(index-1): index
            for offset, index in ((0, 10), (4, 14))}


def shape(data, root, table, n, hero):
    """Canonicalize pointers but retain every depth, type and scalar."""
    _, ptr = cage_readers(data)
    result, refs, waits = [], [], []
    h = 2166136261
    for i in range(182):
        at = root + 8*i
        v, skip, depth, kind = struct.unpack_from("<IHBB", data, at)
        require(not skip and (kind == 8) == (not depth), f"Invalid node at {at:#x}")
        if (kind, v) in (MAIN, RAY):
            refs.append(i)
        if kind == 5:
            waits.append(i)
        if kind == 23:
            v = int(v == RAY[1])
        elif kind == 28 and v in hero:
            v = hero[v]
            require(result[-1][1:] in (MAIN, (23, 1)) and
                    result[-2][1:] == (4, 67 if v == 10 else 68), "Wrong I10/R14 recipient")
        elif kind == 28:
            delta = ptr(at)-table
            require(0 <= delta < n*12 and delta % 12 == 0, f"Bad transition at {at:#x}")
            v = delta//12+1
        elif kind in (30, 32):
            v = 0
        result.append((depth, kind, v))
        for word in result[-1]:
            h = ((h ^ word)*16777619) & 0xffffffff
        if not depth:
            return result, h, refs, waits
    raise ValueError(f"No end at {root:#x}")


def timer(data, ptr, kind, table, roots):
    def rule(i):
        return ptr(ptr(table + 12*(i-1)))
    start, end = roots[0], roots[-1]
    nodes(data, start, (0, 0), (2, 24), MAIN, (1, 104), (0, 11), (0, 8))
    if kind == "BRIDGE":
        nodes(data, start+6*8, (2, 11), (11, 3), (3, 60))
        nodes(data, end, (0, 5), (1, 48), (11, 3), (11, 2))
        nodes(data, end+40*8, (4, 333), (12, 0), (2, 11), (11, 0), (3, 66))
    elif kind == "WALL":
        nodes(data, start+13*8, (5, 0), (12, 500))
        nodes(data, rule(3)+14*8, (5, 0), (12, 200))
        nodes(data, rule(6), (0, 3), (1, 48), (11, 3), (11, 10))
        require(ptr(rule(6)+19*8) == table+36, "Missing varappe I4 edge")
    elif kind == "NET":
        nodes(data, start+11*8, (2, 11), (11, 1), (3, 60))
        nodes(data, end, (0, 4), (1, 48), (11, 1), (11, 0))
        nodes(data, end+23*8, (5, 0), (12, 200))
        nodes(data, end+33*8, (2, 24), MAIN, (1, 104), (0, 11))
    else:
        nodes(data, roots[1]+2*8, (2, 11), (11, 6), (3, 60), (2, 11), (2, 12), RAY, (11, 15))
        nodes(data, rule(6), (0, 3), (1, 48), (11, 6), (11, 4))
        require(ptr(rule(6)+10*8) == table+48, "Missing plank I5 edge")
        nodes(data, end, (0, 0), (2, 24), RAY, (1, 104), (0, 11), (0, 8),
              (0, 0), (1, 49), (2, 12), RAY, (11, 59), (0, 8), (2, 11), (11, 5),
              (2, 12), RAY, (11, 59), (2, 24), (11, 5), (4, 174), (12, 8), (12, 1),
              (4, 344), (11, 6), (11, 7))
        for i, ident in ((30, 85), (33, 15), (36, 75)):
            nodes(data, end+(i-2)*8, (1, 4), (11, 6), (12, ident))
        nodes(data, end+119*8, (0, 9), (2, 24), RAY, (4, 302))
        nodes(data, end+164*8, (0, 9), (4, 344), (11, 6), (11, 7))


def rumble(trees):
    """Reconstruct only the rules the PC rumble loader changes here.
    101/102 encode the platform's two added reflex behaviors."""
    with tarfile.open(ROOT/"base.tar") as archive:
        folder = "Rayman2.exe/include/GAM/Specif/"
        text = archive.extractfile(folder+"RumbleSites.h").read().decode("latin1")
        require(re.search(rb"#define GAM_C_uwProcedureRumble\s+514\b",
                          archive.extractfile(folder+"Rumble.h").read()), "Rumble procedure changed")
    patches = re.findall(r"\{ GAM_C_ucRumble(\w+), (\d+), (\d+), 0x(\w+)", text)
    for (kind, i, r), original in list(trees.items()):
        model = next(m for m in KINDS if KINDS[m] == kind)
        prefix = f'{{ "{model}", GAM_C_ucRumbleIntel, {i-1}, {r-1}, 0, '
        rows = re.findall(re.escape(prefix) + r"(\d+), (\d+), (\d+), (\d+), (\d+) \}", text)
        if not rows:
            continue
        tree = original.copy()
        for row in reversed(rows):
            size, start, end, first, length = map(int, row)
            require(size == len(original) and start <= end < size, "Rumble layout changed")
            add = []
            for op, depth, typ, arg in patches[first:first+length]:
                require(op in ("Value", "Call", "ReflexComport"), f"Unexpected rumble op {op}")
                v = int(arg, 16)
                add.append((int(depth), int(typ), 514 if op == "Call" else
                            101+v if op == "ReflexComport" else v))
            tree[start:end] = add
        h = 2166136261
        for node in tree:
            for word in node:
                h = ((h ^ word)*16777619) & 0xffffffff
        yield (kind, i, r), tree, h


def verify():
    base = levels()
    hero = fixed(read_level(base, "Fix.sna"))
    header = Path(__file__).with_name("oso_collapse.h").read_text()
    timed, impact = header.split("static const OsoCollapsePlatform oso_impact_platforms[]={")
    ids_by_map = {}
    for lev, fam, mod, ids in re.findall(
            r'\{"(\w+)",(\d+),(\d+),OC_PLANK,\{([0-9,]+)\}\}', impact.split("};",1)[0]):
        group = list(map(int, ids.split(",")))
        require(0 < len(group) <= 32, "Impact table overrun")
        for uid in group:
            require((lev,uid) not in ids_by_map, "Duplicate impact placement")
            ids_by_map[lev,uid] = int(fam), int(mod)
    actual_impacts = {}
    declared = {(lev, kind): (int(fam), int(mod), list(map(int, ids.split(","))))
                for lev, fam, mod, kind, ids in re.findall(
                    r'\{"(\w+)",(\d+),(\d+),OC_(\w+),\{([0-9,]+)\}\}', timed)}
    require(declared.keys() == TABLES.keys(), "Platform scope drift")
    rules, variants = {}, {}
    for k, i, r, count, size, wait, sig, sites, loaded_size, loaded_sig in re.findall(
            r'\{OC_(\w+),(\d+),(\d+),(\d+),(\d+),(\d+),(0x\w+),\{([\d{},\s]+?\})\}'
            r'(?:,(\d+),(0x\w+))?\},', header):
        spec = k, int(i), int(r)
        rules[spec] = (int(count), int(size), int(sig, 16),
                       [int(x) for x in re.findall(r'\{\d+,(\d+)\}', sites)],
                       [int(wait)] if int(wait) else [])
        if loaded_size:
            variants[spec] = int(loaded_size), int(loaded_sig, 16)
    require(len(rules) == 9, "Rule allowlist drift")
    actual, fixture = {}, {}
    for level, digest in DIGESTS.items():
        path = f"{level}/{level}.sna"
        data = read_level(base, path, {path: digest})
        roster, labels = actors(data)
        w, ptr = cage_readers(data)
        buffers = set()
        for a in roster:
            kind = KINDS.get(labels[a.model])
            key = level, kind
            if kind == "PLANK" and level in ("Chase_10","Nave_10","Nave_15","Nave_20"):
                plank = Script(data, (a.std, a.uid, a.family, a.model, a.name))
                mem = ptr(plank.mind+12)
                layout = ptr(ptr(mem))
                if data[ptr(mem+8)+28] == 0:
                    require(layout == ptr(plank.brain+8) and w(layout+8) == 30 and
                            data[layout+12] == 9 and struct.unpack_from("<III", data, ptr(layout+4)+48)
                            == (28,0,0), "Impact layout mismatch")
                    table, _, i7, i5 = (0xeda13, 0xedc2f, 0xee71b, 0xee03f) if level=="Chase_10" else TABLES[key]
                    plank.table(0, 9, table)
                    require(ptr(ptr(plank.mind+4)+8)==table, "Unexpected impact entry")
                    for i,r,root in ((7,1,i7),(5,4,i5)):
                        plank.rule(table,i,root,r)
                        spec = kind,i,r
                        result,h,refs,waits = shape(data,root,table,9,hero)
                        require((data[table+12*(i-1)+8],len(result),h,refs,waits)==rules[spec] and
                                fixture.setdefault(spec,result)==result, "Impact recipient rule drift")
                    actual_impacts[level,a.uid] = a.family,a.model
            if key not in TABLES:
                continue
            s = Script(data, (a.std, a.uid, a.family, a.model, a.name))
            mem = ptr(s.mind+12)
            schema, buf = ptr(ptr(mem)), ptr(mem+8)  # Cask #54 has no instance Init buffer
            if kind == "PLANK":
                require(w(schema+8) == 30 and data[schema+12] == 9 and
                        struct.unpack_from("<III", data, ptr(schema+4)+48) == (28, 0, 0),
                        f"Unexpected plank layout #{a.uid}")
                if data[buf+28] != 1:
                    continue
            wrapper = ptr(a.std+12)
            require((a.family, a.model) == declared[key][:2] and w(wrapper) == 2 and
                    w(ptr(wrapper+28)) == 1 and ptr(ptr(wrapper+4)+4) == a.std and data[a.std+40] == 1 and
                    not data[a.std+41] & 0x11 and buf not in buffers and schema == ptr(s.brain+8),
                    f"Unexpected fixed platform {level} #{a.uid}")
            buffers.add(buf)
            delay = w(buf+8 if kind in ("PLANK", "BRIDGE") else buf)
            require(delay in {"BRIDGE": (2000,), "WALL": (3000 if level == "Cask_30" else 5000,),
                              "NET": (5000,), "PLANK": (
                                  (950,) if level == "Cask_10" else
                                  (2000,) if level in ("Cask_30", "Ski_60") else
                                  (3000, 3500, 5000))}[kind],
                    f"Unknown delay {level} #{a.uid}: {delay}")
            table, *roots = TABLES[key]
            n, entries = RULES[kind]
            s.table(0, n, table)
            for (i, r), root in zip(entries, roots):
                s.rule(table, i, root, r)
                if key not in actual:
                    result, h, refs, waits = shape(data, root, table, n, hero)
                    spec = kind, i, r
                    require((data[table+12*(i-1)+8], len(result), h, refs, waits) == rules[spec],
                            f"Wrong shape or subject list: {level} {spec}")
                    require(fixture.setdefault(spec, result) == result, f"Model mismatch {spec}")
            if key not in actual:
                timer(data, ptr, kind, table, roots)
            actual.setdefault(key, []).append(a.uid)
    for key, (_, _, ids) in declared.items():
        require(actual[key] == ids, f"UID drift: {key}")
        print(*key, len(ids), "verified:", *ids)
    require(actual_impacts==ids_by_map and len(actual_impacts)==116, "Impact placement drift")
    print("116 impact/chain planks checked separately for I7r1 and I5r4 only")
    require(len(variants) == 4, "Expected four PC loader variants")
    loaded = fixture.copy()
    for spec, tree, h in rumble(fixture):
        require(variants.pop(spec, None) == (len(tree), h), f"Rumble mismatch {spec}")
        require(tree[:rules[spec][3][-1]+1] == fixture[spec][:rules[spec][3][-1]+1],
                f"Rumble moved a subject {spec}")
        loaded[spec] = tree
    require(not variants, "Missing loader variants")
    print(sum(map(len, actual.values())),
          "fixed supports; 9 retail rules + 4 PC rumble variants; 8 PC images verified", flush=True)
    return fixture, loaded


def native():
    """Use the kit's support, seat and private-state checks, plus the native
    dispatcher and If/Else (including skip caching), without linking a game."""
    def functions(src, names):
        for name in names.split():
            pat = r"^(?:static )?[\w *]+\b" + name + r"\([^;{]*\)\s*\{.*?^\}"
            block, = re.findall(pat, src, re.M | re.S)
            yield block

    for path, names in [
            ("life/oso_life.h", "oso_live_support"),
            ("campaign/oso_director.h", "oso_campaign_deaths oso_campaign_live"),
            ("campaign/oso_morb_change.h", "oso_morb_hero"),
            ("world/oso_mushroom.h", "oso_mushroom_table oso_mushroom_mind oso_mushroom_private")]:
        yield from functions((ROOT/path).read_text(), names)
    with tarfile.open(ROOT/"base.tar") as archive:
        intel = archive.extractfile("Rayman2.exe/src/AI/Intell.c").read()
        keys = archive.extractfile("Rayman2.exe/src/AI/Keyword.c").read()
        cond = archive.extractfile("Rayman2.exe/src/AI/Cond.c").read()
        actions = archive.extractfile("Rayman2.exe/src/AI/ActMain.c").read()
        yield archive.extractfile("Rayman2.exe/include/AI/ActConst.h").read().decode("latin1")
    yield from functions(intel.decode("latin1"), "fn_p_stSkipThisArgument fn_p_stSwapNextParameter")
    yield from functions(keys.decode("latin1"), "fn_p_stSkipThenElseParameter fn_p_stIfKeyWord fn_p_stElseKeyWord")
    yield from functions(cond.decode("latin1"), "fn_p_stTimeCondition")
    yield from functions(actions.decode("latin1"), "fn_p_stFrozenWaitInit fn_ucFrozenWait")
    require(intel.count(DISPATCH) == 1, "Unexpected native dispatcher")
    yield from functions(intel.replace(DISPATCH, HOOK+DISPATCH).decode("latin1"),
                         "fn_p_stEvalTree fn_p_stIntelligenceEvalTreeEngine")


def test(trees):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        (root/"collapse_native.inc").write_text("\n".join(native()))
        with (root/"collapse_retail.inc").open("w") as out:
            for mode, fixture in enumerate(trees):
                for (kind, i, r), tree in fixture.items():
                    print(f"{{{mode},OC_{kind},{i},{r},{len(tree)},{{", file=out)
                    for d, t, v in tree:
                        print(f"{{{{{v}u}},0,{d},{t}}},", file=out)
                    print("}},", file=out)
        subprocess.run(["cl", "/nologo", "/TC", "/W3", "/we4013", "/std:c11", "/I"+work,
                        str(Path(__file__).with_name("test_collapse.c"))], check=True, cwd=work)
        subprocess.run([str(root/"test_collapse.exe")], cwd=work, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixture", action="store_true")
    args = parser.parse_args()
    trees = verify()
    if args.fixture:
        test(trees)

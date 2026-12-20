"""Installed PC Cask fixture. From an MSVC x86 shell: python -B -m world.cask_fixture"""
import contextlib
import io
from pathlib import Path
import subprocess
import tarfile
import tempfile

from world import cask_profiles as pc, rolling_fixture


ROOT = Path(__file__).resolve().parents[1]


def profiles(work):
    root = pc.levels()
    fix = pc.read_level(root, "Fix.sna")
    first = pc.read_level(root, "Cask_10/Cask_10.sna", pc.FILES)
    second = pc.read_level(root, "Cask_30/Cask_30.sna", pc.FILES)
    morb = pc.read_level(root, "Morb_10/Morb_10.sna", pc.FILES)
    tables = pc.fixed(fix)
    pc.verify("Cask_10", first, tables)
    pc.verify("Cask_30", second, tables)
    pc.verify("Morb_10", morb, tables)
    # One-bit faults in the interpreted data only. Include both approach rules.
    faults = (
        (fix, (0x6ba021+75*8, 0x6c29e9+27*8)),
        (first, (0x47e5+20, 0x4b4d+16, 0x488d, 0x4bfd, 0xb8bd3+11*8, 0xb8cd3+40*8,
                 0xb886f+4*8, 0xb88c3+3*8, 0xb88c3+13*8, 0xace37+121*8, 0x9f29+36,
                 0xbfd2b+5*8, 0xbfd2b+8*8, 0xc0407+2*8, 0xc0517+24*8,
                 0xc134b+28*8, 0xbed13+113*8, 0xbed13+123*8, 0xbeb27+54*8)),
        (second, (0xeab37+20*8, 0xe93e7+4*8, 0xe9c9b+16*8, 0xe9b43+12*8,
                  0x4591+36, 0x4c29+42, 0xe8a9f+13*8, 0xea6c3+4*8, 0xea6c3+16*8, 0xec3c3+161*8, 0xea49f+55*8,
                  0xeafd3+61*8, 0xebd73+28*8)),
        (morb, (0x154ad+20, 0x2d8ed+36, 0x14c493+13*8, 0x15b613+28*8, 0x15cde7+4*8, 0x15d5d3+19*8,
                0x15d4c3+2*8, 0x14c517+12*8, 0x14c517+37*8, 0x14c517+50*8,
                0x15bdcf+123*8, 0x15bdcf+143*8, 0x15bbe3+10*8, 0x15cbc3+55*8)),
    )
    with contextlib.redirect_stdout(io.StringIO()):
        for data, offsets in faults:
            for pos in offsets:
                data[pos] ^= 1
                try:
                    if data is fix:
                        pc.fixed(data)
                    elif data is morb:
                        pc.verify("Morb_10", data, tables)
                    else:
                        pc.verify("Cask_10" if data is first else "Cask_30", data, tables)
                except ValueError:
                    pass
                else:
                    raise AssertionError(f"Accepted Cask operand mutation at {pos:#x}")
                finally:
                    data[pos] ^= 1

    # The barrel model is relocated as a unit. The two controllers are not.
    shared = {"i29": 0x6bb999, "accept_body": 0x6c7e59, "stand": 0x6b2ea1}
    barrels = {"r5": 0xbfd2b, "r6": 0xbfdcb, "r1": 0xbf617, "m4": 0xc044b,
               "m5": 0xc0517, "m3": 0xc0407, "i4": 0xbed13, "r2": 0xbf783,
               "r3": 0xbfb07, "i3": 0xbeb27, "m2": 0xc0263, "m6": 0xc063b}
    controllers = {"fire": (0xc134b, 0xe8b23), "spray": (0xbcd9b, 0xec3c3),
                   "spray3": (0xbd327, 0xec94f)}
    roots = {name: (addr, addr+0xe92e7-0xbe94f) for name, addr in barrels.items()}
    roots.update(controllers)
    roots.update({name: (addr, addr) for name, addr in shared.items()})

    def tree(data, addr):
        end = addr
        while data[end+7] != 8:
            end += 8
        return data[addr:end+8]

    with (work/"nodes10.bin").open("wb") as left, (work/"nodes30.bin").open("wb") as right, \
            (work/"morb.bin").open("wb") as shore, \
            (work/"tables.inc").open("w") as out:
        for name, (addr, other) in roots.items():
            a = tree(fix if name in shared else first, addr)
            b = tree(fix if name in shared else second, other)
            if a[6::8] != b[6::8] or a[7::8] != b[7::8]:
                raise ValueError(f"Cask node layout differs: {name}")
            left.write(a)
            right.write(b)
            if name in barrels or name == "fire" or name in shared:
                base, _, flame = pc.LAYOUT["Morb_10"]
                c = a if name in shared else tree(morb, flame[3] if name == "fire" else addr+base-0xbe94f)
                if a[6::8] != c[6::8] or a[7::8] != c[7::8]:
                    raise ValueError(f"Morb_10 node layout differs: {name}")
                shore.write(c)
            out.write(f"READ({name},{len(a)//8})\n")


def helpers(work, src):
    # rolling_fixture.installed_source installs the changed files only. Supply
    # the untouched engine bodies locally, without modifying that shared tree.
    with tarfile.open(ROOT/"base.tar") as archive:
        for name in ("AI/ActParam.c", "AI/AITools.c", "POS/Position.c", "GAM/Actions/CollSet.c"):
            path = work/name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(archive.extractfile("Rayman2.exe/src/"+name).read())
    extract = rolling_fixture.extract
    extract(work, work/"distance.inc", (
        ("POS/Position.c", "fn_vSetMatrixAsIdentity POS_fn_vSetIdentityMatrix POS_fn_vMulMatrixVector "
                           "POS_fn_vInvertIsoMatrix POS_fn_vGetTranslationVector"),
        ("AI/AITools.c", "fn_vGetCenterOfBoundingVolume fn_xInternalDistance fn_xExtendedDistanceBetweenPerso"),
    ))
    extract(src, work/"deps.inc", (
        ("AI/StrIntel.c", "fn_ucChangeComportIntell"),
        ("AI/ActMain.c", "fn_p_stFrozenWaitInit fn_ucFrozenWait"),
        ("AI/Intell.c", "fn_p_stSwapNextParameter2 fn_ucComputeActionNextPerso "
                        "fn_p_stComputeActionStartPerso fn_p_stEvalMetaAction"),
        ("AI/Procedur.c", "fn_hGetSuperObjectInChannel"),
        ("oso_entities.h", "oso_std oso_local_puzzle"),
        ("oso_pickups.h", "oso_interaction_seat oso_barrel_rule oso_world_interaction "
                          "oso_barrel_edge oso_has_interaction"),
        ("oso_life.h", "oso_intangible_pair oso_life_slot oso_skip_character_collision"),
        ("oso_mushroom.h", "oso_mushroom_table oso_mushroom_mind oso_mushroom_private oso_mushroom_live"),
        ("oso_plum_keys.h", "oso_key_field oso_key_byte oso_key_item oso_key_mind oso_key_player oso_key_root"),
    ))
    extract(work, work/"stores.inc", (
        ("GAM/Actions/CollSet.c", "fn_ucCollSetGetColliderPriority fn_vCollSetSetColliderPriority "
                                  "fn_vCollSetSetColliderType fn_vCollSetSetColliderVector fn_vCollSetSetColliderReal"),
    ))
    extract(src, work/"coll.inc", (("AI/Procedur.c", "fn_p_stCollideCommunicationProc"),))
    extract(src, work/"door.inc", (("GAM/Objinit.c", "fn_vKillEngineObjectNotAlways"),
                                   ("oso_entities.h", "oso_replicated_family oso_sync_puzzle")))
    extract(src, work/"flame.inc", (("oso_sector_union.h", "oso_cask_flame_due oso_sector_controller_due"),))
    proc = (src/"AI/Procedur.c").read_bytes()
    start = proc.index(b"POS_fn_vCopyMatrix(hGLobalMovedMatrix, HIE_fn_hGetSuperObjectGlobalMatrix(hChannelSuperObject));")
    (work/"copy.inc").write_bytes(proc[start:proc.index(b"goto label_UpdateRelativeMatrix;", start)])


def run(work, src):
    """Use the host source already installed for qa.retail_fixtures."""
    src = Path(src).resolve()
    work = Path(work).resolve()/"cask"
    work.mkdir(exist_ok=True)
    profiles(work)
    helpers(work, src)
    subprocess.run(["cl", "/nologo", "/TC", "/std:c11", "/W3", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                    "/DRAYMAN2_REGRESS", "/DRAYMAN2_STANDALONE", "/DNO_STRICT", "/Dinline=__inline",
                    "/I", src, "/I", work, "/I", ROOT/"patched/Rayman2.exe/include",
                    Path(__file__).with_name("test_cask.c"), "/Fe:cask.exe"],
                   cwd=work, check=True, timeout=60)
    subprocess.run([work/"cask.exe"], cwd=work, check=True, timeout=30)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        run(Path(tmp), rolling_fixture.installed_source(Path(tmp)))

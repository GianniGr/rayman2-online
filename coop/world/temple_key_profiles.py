"""Read-only PC audit: python -B -m world.temple_key_profiles."""
from pathlib import Path
import re
import struct

from actors.check_carry import FILES
from net.protocol import valid_world
from net.server import legacy_world
from qa.grapple_script import read_level, require
from qa.mask_profiles import image, levels
from world.plum_key_profiles import PAIRS, Script
from world import plum_mirror_profiles, plum_recovery_profiles


WATER = {
    27: (0x8f01, 19, 25, "STH_STN_Porto_I1"),
    28: (0x9285, 20, 26, "STH_SUN_magie_simple_red"),
    29: (0x9805, 20, 26, "STH_SUN_magie_simple_blue"),
    34: (0xb731, 16, 31, "DS1_ARG_SimpleSbire_I1"),
    94: (0x1b539, 32, 43, "STH_SUN_magic_key_I2"),
    95: (0x1c071, 32, 43, "STH_SUN_magic_key_I1"),
}
VULCA = {
    20: (0x5079, 12, 19, "OLD_janold_I1"),
    21: (0x59b9, 12, 19, "OLD_janold_I2"),
    22: (0x60f5, 14, 20, "OLD_interupt_acteurs_I1"),
    23: (0x63ad, 15, 21, "OLD_vlc_platform_I1"),
    24: (0x68b1, 16, 22, "OLD_SUN_magic_key_I1"),
    25: (0x7545, 17, 23, "OLD_SUN_magie_simple_I1"),
    44: (0xcded, 16, 22, "FRH_SUN_magic_key_I1"),
    45: (0xd521, 16, 22, "FRH_SUN_magic_key_I2"),
    60: (0x12115, 17, 23, "DS1_SUN_magie_simple_I2"),
    61: (0x125f9, 17, 23, "DS1_SUN_magie_simple_I1"),
    62: (0x12add, 21, 33, "DS1_FRH_porte_I3"),
}


def clips(a, std, channels, elements, tables, expected):
    p, w = a.ptr, a.word
    data = p(p(p(std+12)+4))
    require(w(data) == w(data+4) == w(data+8) == w(p(data+20)+16) and
            w(data+12) == w(data+16) and w(p(data+12)+12) == tables and
            w(data+0x94) == channels and w(data+0x80) >> 16 == elements, f"#{a.uid}: 3D storage")
    link, refs = data, []
    for clip, frames, rate, count in expected:
        refs.append(w(link))
        link = p(link)
        anim = p(link+4)
        require(struct.unpack_from("<HBB", a.data, anim) == (frames, rate, count) and
                w(anim+24) & 65535 == clip and not any(a.data[anim+8:anim+24]),
                f"#{a.uid}: clip {clip}")
    require(not w(link), f"#{a.uid}: extra clip")
    if channels == 10:
        second = p(p(data))
        require(w(second+16) == 1 and w(p(second+8)+4) == refs[0] and
                w(p(second+8)+8) == refs[2] and w(p(second)+32) == refs[0] and
                w(second+32) == refs[1], "empty -> transition -> lit")
    return refs


def program(a, std, receiver, hero):
    """Compare every tree to the already audited Plum program by semantic index.

    Sound IDs and the generator template are level local. Verify reference
    kinds there; resolve hero, states, model, macro and behavior operands.
    """
    p, w = a.ptr, a.word
    refs = {(23, hero): 'hero', (35, receiver): 'receiver'}
    roots = {}
    for off, kind in ((0, 'I'), (4, 'R')):
        if not w(a.brain+off):
            continue
        model = p(a.brain+off)
        for j in range(w(model+4)):
            comp = p(model)+12*j
            refs[28, w(model)+12*j] = (kind, j)
            for r in range(a.data[comp+8]):
                roots[kind, j, r] = p(p(comp)+4*r)
    if w(a.brain+12):
        macros = p(a.brain+12)
        require(w(macros+4) == 7, "key macro count")
        for j in range(7):
            refs[39, w(macros)+8*j] = j
            roots['M', j, 0] = p(p(p(macros)+8*j))
        for j, node in enumerate((6, 14, 17)):
            at = roots['M', 1, 0]+8*node
            table = p(at)
            require(w(table+12) == 1 and not w(p(table+4)) and w(p(table+4)+4),
                    f"#{a.uid}: M2 colour mesh")
            refs[31, w(at)] = j
        require(len({w(p(p(roots['M', 1, 0]+8*n)+4)+4) for n in (6, 14, 17)}) == 3,
                "colour mesh alias")
    link = p(p(p(std+12)+4))
    if w(a.brain+12):
        require(refs[31, w(link+12)] == 0, "red mesh not initial")
    for j in range(7):
        if not w(link):
            break
        refs[24, w(link)] = j
        link = p(link)
    out = {}
    for rule, root in roots.items():
        for i in range(200):
            v, pad, d, tag = struct.unpack_from("<IHBB", a.data, root+8*i)
            require(not pad, f"#{a.uid}: unexpected padding")
            if tag in (24, 28, 31, 35, 39):
                v = refs[tag, v]
            elif tag == 23:
                v = refs.get((tag, v), 'template')
            elif tag == 30:
                v = 'sound'
            out[rule, i] = (d, tag, v)
            if tag == 8:
                break
    return out


def reset(a, std, colour, mode, source, initial_r, private):
    p, w, data = a.ptr, a.word, a.data
    obj = p(p(std+12)+4)
    mem = p(a.mind+12)
    schema = p(p(mem))
    info = p(schema+4)
    require(p(mem) == a.brain+8 and w(schema+8) == 158 and data[schema+12] == 29 and
            [struct.unpack_from("<4I", data, info+16*j) for j in range(29)] ==
            plum_recovery_profiles.schema(), "reset layout")
    require([j for j in range(14) if w(obj+4*j)] == [0, 1, 2, 3, 5, 8] and
            p(p(std+12)+32) == p(obj)+24 and p(p(std+12)+36) == p(p(obj)+112) and
            p(p(p(obj+32)+4)) == p(std+12), "native reset handles")
    require(bool(w(mem+4)) == (a.uid != 94), f"#{a.uid}: default vs instance")
    init = p(mem+4) if w(mem+4) else p(schema)
    handles = [obj, mem, init, p(mem+8), p(obj), p(obj+8), p(obj+32), p(obj+20), a.mind]
    for buf in (init, p(mem+8)):
        require(data[buf+157] == mode and data[buf+156] == colour and w(buf) == source and
                not any(data[buf+8:buf+20]) and data[buf+52:buf+54] == b'\0\x0a' and
                not w(buf+116) and not data[buf+148] and not data[buf+153] and
                w(buf+132) == 0x42c80000, f"#{a.uid}: d0/1/2/4/7/list/d22/24/26")
    for off, start, count in ((0, 1, 5), (4, initial_r, 3)):
        ai, model = p(a.mind+4+off), p(a.brain+off)
        actions = p(ai+16)
        require(p(ai+20) == a.table(off, count, p(model), start)+12*(start-1) and
                p(model+8) == p(model) and data[model+12] == 3 and
                data[actions+4:actions+6] == b'\3\0', "native reset cursor")
        handles.extend((ai, actions, p(actions)))
    require(len(handles) == len(set(handles)) and private.isdisjoint(handles), "shared key storage")
    private.update(handles)


def controllers(actors, rows):
    def link(uid, count, size, targets):
        a = actors[uid]
        for i, key in enumerate(targets):
            a.field(count, size, i, 4*i, 9, a.word(rows[key][0]+12))
        return a

    if rows is WATER:
        door = link(27, 10, 45, [29, 28, 34])
        clips(door, rows[27][0], 3, 3, 3, [(367, 1, 30, 3)])
        t = door.table(0, 6, 0x106743)
        for j, root in enumerate((0x10687b, 0x1068cf)):
            door.check(door.rule(t, j+2, root), 0, (1, 0, 0), (2, 2, 24), (3, 11, j),
                       (3, 1, 75), (4, 12, 28), (1, 0, 8))
        door.check(0x1068cf, 6, (2, 0, 1), (3, 1, 49), (4, 11, 2), (2, 0, 8))
        door.check(0x1068cf, 12, (3, 4, 174), (4, 12, 28), (4, 12, 1))
        door.check(door.rule(t, 4, 0x106993), 1, (2, 1, 48), (3, 11, 7), (3, 12, 2000))
        door.check(door.rule(t, 5, 0x106aff), 1, (2, 1, 7), (3, 11, 8), (3, 13, 0x40c00000))
        door.check(0x106aff, 7, (2, 2, 11), (3, 11, 3), (3, 12, 1))
        root = door.rule(t, 6, 0x106d0b)
        for j, (channel, axis, distance) in enumerate(((0, 2, -6), (2, 0, -6), (1, 0, 6))):
            vec = [0]*3
            vec[axis] = struct.unpack('<I', struct.pack('<f', distance))[0]
            door.check(root, 6+7*j, (1, 4, 219), (2, 16, 0), *((3, 13, v) for v in vec),
                       (2, 18, channel), (2, 12, 0))
        return
    gate = link(22, 20, 58, [24, 20, 21])
    gate.field(20, 58, 8, 56, 2, 2)
    gate.field(20, 58, 10, 54, 0, 1)
    t = gate.table(0, 3, 0xd110b)
    gate.check(gate.rule(t, 3, 0xd1533), 0, (1, 0, 0), (2, 1, 6), (3, 3, 14),
               (4, 23, 0x1a22d8), (3, 13, 0x42700000), (1, 0, 8))
    for j, root in enumerate((0xd1187, 0xd1253)):
        gate.check(gate.rule(t, 2, root, j+1), 9, (3, 2, 24), (4, 11, j+1), (4, 1, 75),
                   (5, 12, 28), (2, 0, 8), (3, 2, 11), (4, 11, j+13), (4, 12, 1),
                   (3, 2, 9), (4, 11, 11))
    gate.check(gate.rule(t, 2, 0xd131f, 3), 1, (2, 1, 9), (3, 11, 11), (3, 11, 8))
    gate.check(0xd131f, 23, (4, 2, 24), (5, 11, 0), (5, 4, 174), (6, 12, 29), (6, 12, 1))
    gate.check(0xd131f, 37, (3, 4, 174), (4, 12, 29), (4, 12, 1))
    lift = link(23, 3, 12, [25, 24])
    clips(lift, rows[23][0], 2, 2, 2, [(335, 1, 25, 2)])
    lift.check(lift.rule(lift.table(0, 2, 0xd17ff), 2, 0xd1897), 1,
               (2, 2, 24), (3, 11, 0), (3, 1, 75), (4, 12, 17))
    for j in range(2):
        lift.check(0xd1897, 19+8*j, (2, 4, 200), (3, 11, j))
    door = link(62, 2, 8, [61, 60])
    states = clips(door, rows[62][0], 3, 2, 4, [(350, 1, 60, 2), (351, 1, 60, 2),
                                                (352, 49, 60, 2), (350, 1, 60, 2)])
    root = door.rule(door.table(0, 3, 0xe008f), 3, 0xe00f3)
    door.check(root, 1, (2, 1, 0), (3, 2, 24), (4, 11, 0), (4, 1, 75), (5, 12, 28),
               (3, 2, 24), (4, 11, 1), (4, 1, 75), (5, 12, 28))
    door.check(root, 13, (2, 5, 1), (3, 24, states[2]), (2, 4, 72), (3, 24, states[1]))


def verify():
    base = levels()
    plum_mirror_profiles.verify(base)
    plum_recovery_profiles.verify(base)
    data = image(base, 'Plum_10')
    receiver = Script(data, PAIRS[0][1])
    ref = [program(Script(data, row), row[0], receiver.word(receiver.mind), 0x1a22d0)
           for row in PAIRS[0][:2]]
    require(sum(map(len, ref)) == 942, "Plum script anchor")
    source = Path(__file__).with_name('oso_key_maps.h').read_text(encoding='utf-8')
    for level, rows, pairs, ball_clip, lit, br, sr, reflex, saved in (
            ('Water_10', WATER, [(94, 28, 0), (95, 29, 2)], 395, 368, 2, 2, 1, 128),
            ('Vulca_10', VULCA, [(24, 25, 0), (44, 60, 2), (45, 61, 0)], 336, 339, 0, 0, 3, 2)):
        data = read_level(base, f'{level}/{level}.sna', FILES)
        actors = {k: Script(data, (row[0], k, *row[1:])) for k, row in rows.items()}
        controllers(actors, rows)
        private, declarations = set(), []
        for key, socket, colour in pairs:
            b, s = actors[key], actors[socket]
            enabled = int(key != 24)
            declarations.append((key, socket, colour, enabled, *rows[key][1:3], *rows[socket][1:3],
                                 br, sr, reflex, ball_clip, lit, saved))
            for idx, (a, policy) in enumerate(((b, br), (s, sr))):
                std = rows[a.uid][0]
                require(a.word(std+16) == 5 and a.word(std+20) == policy and not a.word(std+32)
                        and data[std+40:std+42] == b'\0\x0a', "PC reset policy")
                require(program(a, std, s.word(s.mind), 0x1a22d8) == ref[idx], f"#{a.uid}: program")
            std = rows[key][0]
            require(b.word(std+36) == b.word(std+44) == saved, "saved custom bits")
            reset(b, std, colour, enabled, 0 if enabled else b.word(rows[22][0]+12), reflex, private)
            s.field(3, 3, 0, 2, 2, colour)
            s.field(3, 3, 1, 1, 2, 1)
            s.field(3, 3, 2, 0, 0, enabled)
            socket_table = s.table(0, 3, 0x10704b if enabled and rows is WATER else 0xd404f)
            s.check(s.rule(socket_table, 3, 0x10724b if rows is WATER else 0xd424f), 15,
                    (1, 4, 174), (2, 12, 17), (2, 12, 1))
            clips(s, rows[socket][0], 10, 7, 3, [(lit, 60, 30, 7), (lit+1, 1, 30, 1), (lit+2, 60, 30, 7)])
            still = (ball_clip, 1, 25, 1)
            clips(b, std, 1, 1, 1, [still, (ball_clip+1, 1, 30, 1), *([still]*4), (ball_clip+2, 16, 25, 1)])
            if not enabled:
                b.check(0xd1fa3, 72, (2, 4, 174), (3, 12, 4), (3, 12, 0))
                b.check(b.rule(b.table(0, 5, 0xd1f5b), 2, 0xd2247), 1,
                        (2, 2, 24), (3, 11, 2), (3, 1, 75), (4, 12, 29))
                b.check(0xd2247, 18, (2, 4, 174), (3, 12, 8), (3, 12, 1))
            for pose in (5, 7, 13, 15):
                tag = 64 if pose == 13 else 128
                line = (f'WORLD 101 12 12 2 0 {key},boule_magique,SUN_magic_key,14,0,0,1,2,3,{tag|pose} '
                        f'{socket},magie,SUN_magie_simpl,14,0,0,1,2,3,{pose}\n').encode()
                require(valid_world(line.split()[2:]) and valid_world(legacy_world(line).split()[2:]),
                        "DETAILS/legacy WORLD")
            print(f'PASS {level} #{key} -> #{socket} colour={colour} d0={enabled} socket d1/d2=1/{enabled} '
                  f'I1/R{reflex} clips={ball_clip}/{lit} 942 nodes')
        actual = [tuple(map(int, row.split(','))) for row in re.findall(r'\{"'+level+r'",([\d,]+)\},', source)]
        require(actual == declarations, f'{level} C manifest')


if __name__ == '__main__':
    verify()

"""Read-only PC selectors for DOCK1. Run python -B -m campaign.mine_dock_profiles."""
import struct

from qa.first_cage import cage_readers
from qa.grapple_script import require
from qa.mask_profiles import image, levels, mind, nodes


DOCKS = ((0x6761, 23, "MIC_Quai_Debut"), (0x73d9, 25, "MIC_Quai_2"),
         (0x75b9, 26, "MIC_Quai_3"), (0x7799, 27, "MIC_Quai_4"))


def verify(base=None):
    data = image(levels() if base is None else base, "Mine_10")
    word, ptr = cage_readers(data)

    def profile(actor, table, count, fields, size):
        m = mind(data, ptr, actor)
        script, mem = ptr(ptr(m)), ptr(m+12)
        desc = ptr(ptr(mem))
        require(ptr(script) == table == ptr(ptr(m+4)+8) and word(script+4) == count
                and data[table+3*12+8] == 2 and data[desc+12] == fields and word(desc+8) == size,
                f"Wrong I4 or DSG layout for #{actor[1]}")
        return mem, ptr(desc+4)

    def field(info, index, offset, kind):
        require(struct.unpack_from("<II", data, info+16*index) == (offset, kind),
                f"Wrong d{index} at {info:#x}")

    ship = 0x47f5, 19, 14, 18, "MIC_NefVolee"
    mem, info = profile(ship, 0x125353, 8, 20, 87)
    field(info, 3, 12, 9)
    field(info, 11, 85, 2)
    require(all(data[ptr(mem+slot)+85] == 0 for slot in (4, 8)), "Nonzero initial d11")
    rule = ptr(ptr(0x125353+3*12))
    require(rule == 0x125d67, "Wrong #19 I4r1")
    nodes(data, rule+17*8, (2, 9), (11, 11), (4, 117))
    nodes(data, rule+21*8, (4, 88), (12, 1), (4, 69), (28, word(rule+24*8)))
    require(ptr(rule+24*8) == 0x125353+12, "Wrong ship release behavior")

    for std, uid, name in DOCKS:
        mem, info = profile((std, uid, 16, 22, name), 0x12a95f, 7, 17, 70)
        field(info, 0, 0, 9)
        require(all(ptr(ptr(mem+slot)) == ptr(ship[0]+12) for slot in (4, 8)),
                f"Wrong dock #{uid} backlink")
    rule = ptr(ptr(0x12a95f+3*12)+4)
    nodes(data, rule+5*8, (2, 24), (11, 0), (4, 174), (12, 28), (12, 1),
          (4, 69), (28, word(rule+11*8)))
    require(ptr(rule+11*8) == 0x12a95f+6*12, "Wrong dock release behavior")


if __name__ == "__main__":
    verify()
    print("PASS Mine_10 PC: #19 I4r1 ++d11, dock backlinks and release selectors")

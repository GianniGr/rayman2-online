"""Install Ly interpreter hooks after world + campaign + grapple progress.

python -B -m campaign.ly_rescue_install CHECKOUT
patch(src) only prepares edits. install() checks all anchors before writing.
"""
from pathlib import Path
import sys


def patch(src):
    src = Path(src)
    edits = {}

    def hook(name, anchor, code, *, before=False, replace=False):
        path = src / name
        if path not in edits:
            edits[path] = path.read_bytes()
            if b"oso_ly_" in edits[path]:
                raise ValueError(f"Existing Ly hook in {name}")
        data = edits[path]
        if data.count(anchor) != 1:
            raise ValueError(f"Missing or ambiguous Ly hook in {name}: {anchor!r}")
        end = data.index(anchor) + len(anchor)
        nl = b"\r\n" if data[end:end+2] == b"\r\n" else b"\n"
        if not data.startswith(nl, end):
            raise ValueError(f"Unexpected Ly hook suffix in {name}")
        new = code.replace(b"\n", nl)
        if not replace:
            new = new+nl+anchor if before else anchor+nl+new
        edits[path] = data.replace(anchor, new)

    # Native headers stay byte-identical to their checked kit copies.
    for name, anchor in (("oso_entities.h", b"static OsoGuestSwitch oso_ly_applied;"),
                         ("oso_sector_union.h", b"oso_ly_guest_due(so)"),
                         ("oso_director.h", b'#include "oso_ly_rescue.h"')):
        if (src/name).read_bytes().count(anchor) != 1:
            raise ValueError(f"Missing Ly support in {name}")
    hook("AI/Procedur.c", b"      if (ulMask==(1ul<<16) && !(oso_bits_before & ulMask) &&",
         b"""      if (ulMask==(1ul<<27)) {
          extern void oso_ly_bit(void *,void *,void *,unsigned long,unsigned long);
          oso_ly_bit(p_SuperObjPerso,hNewSuperObjPerso,p_stTree,oso_bits_before,
                     fn_ulStandardGameGetCustomBits(hStdGame));
      }""", before=True)
    for just, anchor in ((0, b"        pressed=oso_poloc_button(p_SuperObjPerso,hHandle,p_stTree,pressed);"),
                         (1, b"        pressed=oso_hub_button(p_SuperObjPerso,hHandle,pressed);")):
        hook("AI/Cond.c", anchor,
             b"""        { extern long oso_ly_button(void *,void *,void *,int,long);
          pressed=oso_ly_button(p_SuperObjPerso,hHandle,p_stTree,%d,pressed); }""" % just)
    return edits


def install(checkout):
    src = Path(checkout) / "Rayman2.exe/src"
    header = src / "oso_ly_rescue.h"
    if header.exists() or not all((src / name).is_file() for name in
                                   ("oso_poloc_dialogue.h", "oso_grapple_progress.h", "oso_pickups.h")):
        raise ValueError("Expected a fresh generated PC checkout with campaign and world adapters")
    edits = patch(src)
    edits[header] = Path(__file__).with_name(header.name).read_bytes()
    for path, data in edits.items():
        path.write_bytes(data)


if __name__ == "__main__":
    install(sys.argv[1])

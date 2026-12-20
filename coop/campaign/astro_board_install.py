"""Checked final source overlay, after the whale and Carmen installers."""
from pathlib import Path


def overlay(src):
    header = "oso_astro_board.h"
    edits = {header: Path(__file__).with_name(header).read_bytes()}
    for name, anchor, extra in (
        ("GAM/GameEng.c", '#include "../oso_whale.h"', '#include "../oso_astro_board.h"'),
        ("AI/Function.c",
         "            p_SuperObjTarget=oso_carmen_range(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);",
         "            extern void *oso_astro_board_range(void *,void *,void *,void *);\n"
         "            p_SuperObjTarget=oso_astro_board_range(p_SuperObjPerso,hNewSuperObjPerso,p_SuperObjTarget,p_stTree);"),
    ):
        data = (src / name).read_bytes()
        key = anchor.encode("ascii")
        if data.count(key) != 1 or b"oso_astro_board" in data:
            raise ValueError(f"{name}: missing, ambiguous or already patched site")
        eol = b"\r\n" if key+b"\r\n" in data else b"\n"
        edits[name] = data.replace(key, key+eol+extra.encode("ascii").replace(b"\n", eol))
    return edits

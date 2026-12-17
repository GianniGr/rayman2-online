"""Apply after the campaign and Clark hooks, on host and client."""
from pathlib import Path


def overlay(src):
    header = src/"oso_shell_interrupt.h"
    if header.exists():
        raise ValueError(f"Existing {header}")
    changes = {header: Path(__file__).with_name(header.name).read_bytes()}

    def after(path, anchor, extra):
        data = path.read_bytes()
        if data.count(anchor) != 1 or b"oso_shell_interrupt" in data:
            raise ValueError(f"{path}: missing or duplicate shell approach hook")
        pos = data.index(anchor) + len(anchor)
        nl = b"\r\n" if data[pos:pos+2] == b"\r\n" else b"\n"
        if not data.startswith(nl, pos):
            raise ValueError(f"{path}: unexpected anchor suffix")
        changes[path] = data[:pos] + nl + extra.replace(b"\n", nl) + data[pos:]

    if (src/"oso_director.h").read_bytes().count(b'#include "oso_shell_interrupt.h"') != 1:
        raise ValueError("Missing or duplicate shell recovery include")
    # Already inside the fresh, non-macro rule-one branch. Same stop
    # convention as Clark; no resumable action or synthetic behavior change.
    after(src/"AI/Intell.c",
          b"                if (oso_clark_defer(p_SuperObjPerso,p_stTree)) return C_ACTION_ENGINE_STOP;",
          b"""                extern int oso_shell_interrupt(void *,void *);
                if (oso_shell_interrupt(p_SuperObjPerso,p_stTree)) return C_ACTION_ENGINE_STOP;""")
    return changes


def install(root):
    for path, data in overlay(Path(root)/"Rayman2.exe/src").items():
        path.write_bytes(data)

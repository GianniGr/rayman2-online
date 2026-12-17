"""Install after actor, world and lifecycle hooks. Only GameEng.c is changed."""
from pathlib import Path
import sys


def install(root):
    src = Path(root) / "Rayman2.exe/src"
    engine = src / "GAM/GameEng.c"
    raw = engine.read_bytes()
    marker = b'#include "../oso_view.h"'
    tick = b'        oso_actor_tick(hMainChar);'
    hook = b'#include "../oso_scaling.h"'
    if raw.count(marker) != 1 or raw.count(tick) != 1 or hook in raw:
        raise ValueError("Expected world, view and actor hooks in a fresh checkout")
    newline = b"\r\n" if b"\r\n" in raw else b"\n"
    raw = raw.replace(marker, hook + newline + marker)
    raw = raw.replace(tick, tick + newline + b'        oso_scale_enemies();')
    for name in ("oso_scale_policy.h", "oso_scale_types.h", "oso_scaling.h"):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    engine.write_bytes(raw)


if __name__ == "__main__":
    install(sys.argv[1])

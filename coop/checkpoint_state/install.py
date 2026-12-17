"""Install after world, life and checkpoint in a disposable game checkout."""
from pathlib import Path
import sys


def install(root):
    src = Path(root) / "Rayman2.exe" / "src"
    checkpoint = src / "oso_checkpoint.h"
    raw = checkpoint.read_bytes()
    nl = b"\r\n" if b"\r\n" in raw else b"\n"
    for anchor, replacement in (
        (b"#define OSO_CP_SAVE(key) 1", b'#include "oso_checkpoint_state.h"' + nl +
         b"#define OSO_CP_SAVE(key) oso_checkpoint_capture(key)"),
        (b"#define OSO_CP_LOAD(key) 1", b"#define OSO_CP_LOAD(key) oso_checkpoint_restore(key)"),
    ):
        if raw.count(anchor) == 1:
            raw = raw.replace(anchor, replacement)
        if raw.count(replacement) != 1 or anchor in raw:
            raise SystemExit("Unexpected checkpoint hook layout")
    for name in ("oso_checkpoint_state.h", "oso_flags.h", "oso_generated_lums.h", "oso_rescue_replay.h",
                 "oso_health_transfer.h", "oso_health_actors.h", "oso_survivors.h", "oso_wipe.h",
                 "oso_wipe_source.h", "oso_wipe_runtime.h"):
        (src / name).write_bytes(Path(__file__).with_name(name).read_bytes())
    checkpoint.write_bytes(raw)


if __name__ == "__main__":
    install(sys.argv[1])

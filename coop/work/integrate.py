"""Install OSO hooks in an isolated Torisutan/rayman2-pc-sdl checkout."""
import argparse
import hashlib
from pathlib import Path

PIN = "0379c83877bb864177912c00306d3f8db1423332"
BLOBS = {
    "app/regress.c": "c22c6354299d669e16aed4767ecf4d08c4e43f86",
    "GAM/GameEng.c": "be140e8edfc8fe7903c5c92e07af72afeb833177",
}


def install(root):
    src = root / "Rayman2.exe" / "src"
    edits = {}
    for name, expected in BLOBS.items():
        path = src / name
        raw = path.read_bytes()
        data = raw.replace(b"\r\n", b"\n")
        blob = b"blob %d\0" % len(data) + data
        if hashlib.sha1(blob).hexdigest() != expected:
            raise SystemExit(f"Expected clean {name} from {PIN}. No changes made.")
        if name == "app/regress.c":
            anchor = b"static short fn_wReadKeyboardScript("
            data = data.replace(anchor, b'#define OSO_IMPLEMENTATION\n#include "../oso.h"\n' + anchor)
            anchor = b"    memset(p_ucBuf, 0, 256);"
            data = data.replace(anchor, anchor + b"""
    if (lFrame >= 0 && g_stEngineStructure.eEngineMode == E_EM_ModePlaying)
        oso_keyboard(p_ucBuf);""", 1)
        else:
            data = b'#include "../oso.h"\n' + data
            anchor = b"        PRF_fn_vStopChrono(PRF_C_ulFctCamera, PRF_C_pvMisc);"
            data = data.replace(anchor, anchor + b"""
#ifdef RAYMAN2_REGRESS
        if (hMainChar && HIE_fn_hGetSuperObjectGlobalMatrix(hMainChar))
        {
            MTH3D_tdstVector *pos = POS_fn_p_stGetTranslationVector(
                HIE_fn_hGetSuperObjectGlobalMatrix(hMainChar));
            oso_world(pos->xX, pos->xY, pos->xZ);
        }
#endif""", 1)
        edits[path] = data.replace(b"\n", b"\r\n") if b"\r\n" in raw else data
    header = src / "oso.h"
    with header.open("xb") as output:
        output.write(Path(__file__).with_name("oso.h").read_bytes())
    for path, data in edits.items():
        path.write_bytes(data)
    print("Installed OSO hooks in", src)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    install(parser.parse_args().checkout)

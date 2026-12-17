"""Inject Mapmonde pad diagnostics into a disposable host Procedur.c only.

python -B -m qa.hub_pad_probe <temporary-tree>/Rayman2.exe/src/AI/Procedur.c
Build that tree separately. Set OSO_HUB_PAD_LOG to a fresh absolute filename
on the diagnostic host. Rows use the columns below, with the most recently
published snapshot tick and native frame number. Seat 0 is an unowned actor.
Direction bits are UP 1, DOWN 2, LEFT 4, RIGHT 8. Basis -2 means the heading
branch was never reached, -1 clone fallback, 0 native, 1 submitted.
"""
import argparse
import hashlib
import os
from pathlib import Path
import tempfile


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "patched/Rayman2.exe/src/AI/Procedur.c"
START = b"AI_tdstNodeInterpret *__cdecl fn_p_stReadAnalogJoystickMario(\n"
DIGEST = "2e362dad25e8fa91d77b774d7db4a66163137210c363815348e5e3a377b2d004"
COLUMNS = ("PAD tick frame seat plane bound validated keyboard kbd_x kbd_y "
           "center raw_force basis basis_x basis_y axis_x axis_y force true_force "
           "joy_x joy_y joy_z angle sector")

TRACE = r'''
    /* OSO_HUB_PAD_LOG is QA-only. Never re-poll IPT or re-evaluate the script. */
    if (!_stricmp(g_stEngineStructure.szLevelName, "Mapmonde"))
    {
        extern void *oso_player_actor(int);
        extern unsigned long oso_snapshot_tick(void);
        const char *qa_path = getenv("OSO_HUB_PAD_LOG");
        FILE *qa_file = qa_path && *qa_path ? fopen(qa_path, "ab") : NULL;
        if (qa_file)
        {
            int qa_i, qa_seat = 0;
            unsigned qa_bound = (AI_PAD_hKeyUp ? 1u : 0u) | (AI_PAD_hKeyDown ? 2u : 0u)
                              | (AI_PAD_hKeyLeft ? 4u : 0u) | (AI_PAD_hKeyRight ? 8u : 0u);
            for (qa_i = 1; qa_i <= 4; ++qa_i)
                if (p_SuperObjPerso && p_SuperObjPerso == oso_player_actor(qa_i))
                    qa_seat = qa_i;
            fprintf(qa_file, "PAD %lu %lu %d %ld %u %u %d %.6g %.6g %.6g %.6g "
                    "%d %.6g %.6g %d %d %.6g %.6g %.6g %.6g %.6g %.6g %ld\n",
                    oso_snapshot_tick(), (unsigned long)g_stEngineStructure.stEngineTimer.ulTrameNumber,
                    qa_seat, iMovementPlane, qa_bound, qa_validated, (int)bKeyboardUsed,
                    xKbdX, xKbdY, xCenterValue, qa_raw, qa_basis, qa_bx, qa_by,
                    iXValue, iYValue, xAnalogForce, xTrueAnalogForce,
                    stJoyVector.xX, stJoyVector.xY, stJoyVector.xZ, xAngleRotation, iComputeStrafeSector);
            fclose(qa_file);
        }
    }
'''


def inject(source):
    newline = b"\r\n" if b"\r\n" in source else b"\n"
    data = source.replace(b"\r\n", b"\n")
    if data.count(START) != 1 or b"OSO_HUB_PAD_LOG" in data:
        raise ValueError("pad reader missing, ambiguous or already instrumented")
    start = data.index(START)
    end = data.index(b"\n}\n", start) + 3
    reader = data[start:end]
    if hashlib.sha256(reader).hexdigest() != DIGEST:
        raise ValueError("native Mario pad reader changed, review all probe anchors")

    def after(anchor, extra):
        nonlocal reader
        key = anchor.encode("ascii")
        if reader.count(key) != 1:
            raise ValueError("missing or ambiguous probe anchor " + anchor)
        reader = reader.replace(key, key + extra.encode("ascii"))

    after("    char  bKeyboardUsed = 0;",
          "\n    unsigned qa_validated = 0;\n    int qa_basis = -2;"
          "\n    float qa_raw = 0, qa_bx = 0, qa_by = 0;")
    for key, bit, spaces in (("Up", 1, 4), ("Down", 2, 2), ("Left", 4, 2), ("Right", 8, 1)):
        after("IPT_fn_bIsValidated(AI_PAD_hKey" + key + "))" + " " * spaces + "{",
              " qa_validated |= %du;" % bit)
    after("    xTrueAnalogForce = MTH3D_M_xNormVector(&stJoyVector);",
          "\n    qa_raw = xTrueAnalogForce;")
    after("        int oso_basis_mode=oso_control_heading(p_SuperObjPerso,&oso_x,&oso_y);",
          "\n        qa_basis = oso_basis_mode;")
    after("            if (oso_basis_mode) oso_record_axis(stJ.xX,stJ.xY);",
          "\n            qa_bx = stJ.xX; qa_by = stJ.xY;")
    after("\nfin:\n", TRACE)
    return (data[:start] + reader + data[end:]).replace(b"\n", newline)


def prepare(path):
    target = Path(path).resolve()
    if target.name.lower() != "procedur.c" or not any(
        folder.resolve() in target.parents
        for folder in (Path(tempfile.gettempdir()), ROOT / "buildlogs")
    ) or any((ROOT / tree).resolve() in target.parents for tree in ("patched", "client")):
        raise ValueError("use a disposable Procedur.c under TEMP or buildlogs")
    template = SOURCE.read_bytes()
    if target.exists():
        if target.stat().st_nlink != 1:
            raise ValueError("refusing a linked source")
        original = target.read_bytes()
        if original.replace(b"\r\n", b"\n") != template.replace(b"\r\n", b"\n"):
            raise ValueError("temporary copy differs from the host template")
    else:
        original = template
    output = inject(original)
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as handle:
        temp = Path(handle.name)
        handle.write(output)
    try:
        os.replace(temp, target)
    finally:
        temp.unlink(missing_ok=True)
    return target


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    try:
        print(prepare(args.destination))
        print(COLUMNS)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))

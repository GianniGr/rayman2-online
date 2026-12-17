"""Install a Win32 regression-only in-memory driver in an isolated checkout."""
import re
import sys
from pathlib import Path


def install(root):
    link = root / "Rayman2.exe/src/GLI/GLI_linkdrv.c"
    header = root / "GliDX6vf.dll/include/GliDX6vf/GliDX6vf.h"
    anchor = '#include "GliDX6vf/GliDX6vf.h"'
    code = link.read_text(encoding="latin1")
    if code.count(anchor) != 1 or "null_driver.h" in code:
        raise ValueError("Expected unpatched GLI_linkdrv.c")
    types = re.findall(r"__declspec\(dllexport\)\s+((long|void)\s+__cdecl\s+GLI_DRV_(\w+)\([^;]*?\));", header.read_text(encoding="latin1"))
    slots = set(re.findall(r"GLI_M_LinkedProc\(GLI_DRV_(\w+)\)", code))
    if {name for _, _, name in types} != slots or len(types) != 42:
        raise ValueError("Unexpected driver ABI")
    keep = {"lGetDllInfo", "lSetCommonData", "lSetCommonFct", "xClearViewingList"}
    custom = {"xInitDriver", "fn_lGetAllDisplayConfig", "fnl_EnumModes", "bLockDevice", "vGetStats"}
    lines = [anchor, '#include "null_driver.h"']
    for signature, ret, name in types:
        if name in keep or name in custom:
            continue
        body = "" if ret == "void" else "return 1;"
        if name in {"bWindowedModeIsOptimized", "lGetSizeOfTexture"}:
            body = "return 0;"
        lines.append(signature.replace("vFlipDevice()", "vFlipDevice(void)") + " { " + body + " }")
    hook = link.with_name("null_driver.h")
    with hook.open("xb") as f:
        f.write(Path(__file__).with_name(hook.name).read_bytes())
    link.write_text(code.replace(anchor, "\n".join(lines)), encoding="latin1")


if __name__ == "__main__":
    install(Path(sys.argv[1]))

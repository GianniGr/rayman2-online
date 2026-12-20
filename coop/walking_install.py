"""Apply after actors.inert_install to a generated engine checkout."""
from pathlib import Path
import re


def once(data, before, after):
    if data.count(before) != 1 or after in data:
        raise ValueError("Missing, ambiguous or patched engine anchor: " + repr(before))
    return data.replace(before, after)


def pool(data):
    # A pooled child can outlive its generator. KillAlways clears the
    # generator's engine object but leaves the child's non-null backlink.
    # Empty generator slots are unallocated; do not kill those as children.
    return once(data, b"""               && !M_ObjectIsActive(
                       (struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(*p_hGenerator)))""",
                b"""               && *p_hGenerator
               && (!HIE_fn_hGetSuperObjectObject(*p_hGenerator)
                   || !M_GetMSHandle(*p_hGenerator, StandardGame)
                   || !M_ObjectIsActive(
                       (struct tdstEngineObject_ *)HIE_fn_hGetSuperObjectObject(*p_hGenerator))))""")


def camera(data, names):
    anchor = b'#include "GAM/PlayAnim.h"'
    data = once(data, anchor, anchor + b'\n#include "oso_camera_channel.h"')
    for name in names:
        indent = b"\t\t\t" if name == b"h_Perso" else b"\t\t"
        block = indent + (b"\n" + indent).join((
            b"h3dData = M_GetMSHandle(" + name + b", 3dData);",
            b"hChannelList = h3dData->hArrayOfChannels;",
            name + b" = hChannelList ? hChannelList[(unsigned int)(short)ucChannel].hSupObject : NULL;"))
        data = once(data, block, indent + name + b" = oso_camera_channel(" + name + b", ucChannel);")
    for decl in (rb"CHN_tdxHandleToChannelArray[ \t]+hChannelList", rb"MS_tdxHandleTo3dData[ \t]+h3dData"):
        data, n = re.subn(rb"(?m)^\t" + decl + rb";\n", b"", data)
        if n != len(names):
            raise ValueError("Unexpected camera declarations")
    if b"hPerso" in names:
        # ComputeMovePos still asks for the sight axis in its no-target
        # branch. Keep the saved axis returned by fn_vGetPersoSightAxisSystem.
        anchor = b"\tp_stPersoGlobalMatrix = HIE_fn_hGetSuperObjectGlobalMatrix(hPerso);"
        data = once(data, anchor, b"""\tif (!hPerso || !hPerso->hGlobalMatrix)
\t{
\t\tif (_p_stAxisZ) MTH3D_M_vSetBaseKVector(_p_stAxisZ);
\t\treturn;
\t}
""" + anchor)
    return data


def update(data):
    # A work-only target clear is legal. The next frame must be allowed to
    # refresh Work from Current, even when this update omits target physics.
    anchor = b"    MEC_fn_vUpdateSpeed (stStruct.hCineinfoWork->hSuperObjectTargeted);"
    return once(data, anchor, b"""    if (!stStruct.hCineinfoWork->hSuperObjectTargeted)
    {
        hCineinfo->ucVolIAFlags &= ~C_VolIAFlags_CurrentAlreadyCopiedInWork;
        return p_stTree;
    }
""" + anchor)


def overlay(src):
    header = Path(__file__).with_name("oso_camera_channel.h")
    dest = src / "AI" / header.name
    if dest.exists():
        raise ValueError("Camera channel helper already installed")
    edits = {dest: header.read_bytes()}
    for filename, transform in (("GAM/Always.c", pool), ("AI/CAM_Proc.c", update),
                                ("AI/CAM_Base.c", lambda d: camera(d, (b"_hPerso", b"h_Perso"))),
                                ("AI/CAM_Tool.c", lambda d: camera(d, (b"hPerso",)))):
        path = src / filename
        raw = path.read_bytes()
        data = raw.replace(b"\r\n", b"\n")
        result = transform(data)
        edits[path] = result.replace(b"\n", b"\r\n") if b"\r\n" in raw else result
    return edits


def install(checkout):
    for path, data in overlay(Path(checkout) / "Rayman2.exe/src").items():
        path.write_bytes(data)

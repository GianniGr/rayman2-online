"""Pinned development dependency for the Win32 renderer's input bridge."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

VERSION = "3.4.22"
NAME = f"SDL3-devel-{VERSION}-VC.zip"
SHA = "8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b"
DLL_SHA = "2aee8bc9b9dc4fdb00890013ab872dbdd4f04c2c474f9d6f96c116835d0d6ef8"


def sdk(destination):
    cache = Path(tempfile.gettempdir()) / "opencode"
    cache.mkdir(exist_ok=True)
    archive = cache / NAME
    if not archive.exists():
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            download = Path(tmp) / NAME
            subprocess.run(["curl.exe", "-fsSL", "--max-time", "75", "-o", str(download),
                            f"https://github.com/libsdl-org/SDL/releases/download/release-{VERSION}/{NAME}"],
                           check=True)
            if hashlib.sha256(download.read_bytes()).hexdigest() != SHA:
                raise ValueError("Unexpected SDL3 SDK download")
            os.replace(download, archive)
    with archive.open("rb") as stream:
        if hashlib.sha256(stream.read()).hexdigest() != SHA:
            raise ValueError(f"Unexpected SDL3 SDK: {archive}")
        with zipfile.ZipFile(stream) as z:
            for name in z.namelist():
                rel = name.split("/", 1)[-1]
                if rel.startswith("include/SDL3/") and rel.endswith(".h") or rel in (
                        "lib/x86/SDL3.dll", "lib/x86/SDL3.lib", "LICENSE.txt"):
                    dest = destination / rel
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    data = z.read(name)
                    if not dest.is_file() or dest.read_bytes() != data:
                        dest.write_bytes(data)


def install(root):
    sdk(root / "oso-pad")
    for source in ("oso_pad.c", "oso_pc.c", "map_pad.c"):
        shutil.copyfile(Path(__file__).with_name(source), root / "oso-pad" / source)
    cmake = root / "CMakeLists.txt"
    if "# OSO_GAMEPAD" not in cmake.read_text(encoding="latin1"):
        with cmake.open("a", encoding="ascii") as out:
            out.write("""
# OSO_GAMEPAD: joystick input only. Windows still owns the window and renderer.
set(OSO_PAD "${CMAKE_CURRENT_SOURCE_DIR}/oso-pad")
target_sources(Rayman2 PRIVATE "${OSO_PAD}/oso_pad.c" "${OSO_PAD}/oso_pc.c")
target_compile_definitions(Rayman2 PRIVATE OSO_WGL_GAMEPAD)
target_include_directories(Rayman2 PRIVATE "${OSO_PAD}/include")
target_link_libraries(Rayman2 PRIVATE "${OSO_PAD}/lib/x86/SDL3.lib")
add_custom_command(TARGET Rayman2 POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${OSO_PAD}/lib/x86/SDL3.dll" "$<TARGET_FILE_DIR:Rayman2>/SDL3.dll" VERBATIM)
""")
    if "add_executable(map_pad " not in cmake.read_text(encoding="latin1"):
        with cmake.open("a", encoding="ascii") as out:
            out.write("""
add_executable(map_pad "${OSO_PAD}/map_pad.c")
set_target_properties(map_pad PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>" MSVC_RUNTIME_LIBRARY MultiThreaded)
target_include_directories(map_pad PRIVATE "${OSO_PAD}/include")
target_link_libraries(map_pad PRIVATE "${OSO_PAD}/lib/x86/SDL3.lib")
""")


def verify():
    with tempfile.TemporaryDirectory(prefix="pad-check-") as tmp:
        root = Path(tmp)
        sdk(root)
        lib = root / "lib/x86"
        fixture = Path(__file__).with_name("test_pad.c").resolve()
        subprocess.run(["cl", "/nologo", "/std:c11", "/W3", "/c",
                        str(fixture.with_name("pad_view_fixture.c"))], cwd=lib, check=True)
        subprocess.run(["cl", "/nologo", "/std:c11", "/W4", "/WX", "/D_CRT_SECURE_NO_WARNINGS",
                        "/I" + str(root / "include"), str(fixture), "pad_view_fixture.obj", str(lib / "SDL3.lib"),
                        "user32.lib", "/Fe:check.exe"], cwd=lib, check=True)
        subprocess.run([str(lib / "check.exe")], cwd=lib, timeout=30, check=True)


if __name__ == "__main__":
    verify()

"""Windows release zip of an SDL3 build with the OpenGL and Vulkan renderers (R2_GLI_VK=ON).

  python tools/win/package.py VERSION BUILD_DIR [--out dist] [--config Release]

BUILD_DIR is a Windows build, x86 (-A Win32) or x64 (-A x64); the exe's PE header tells which. Writes
OUT/rayman2-pc-sdl-vVERSION-win32.zip or -win64.zip with Rayman2.exe, SDL3.dll,
recomplauncher.json (RecompLauncher reads it at the top) and README.txt
(tools/win/README.txt, CRLF), and prints each file's SHA-256 for the release notes.
"""
import argparse, hashlib, os, struct, sys, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

KINDS = {
    0x014C: dict(tag="win32", bits="32-bit (x86)", redist="x86 (32-bit)",
                 renderer="The install's own renderers (Direct3D 6, Glide)\n"
                          "are not used any more."),
    0x8664: dict(tag="win64", bits="64-bit (x64)", redist="x64 (64-bit)",
                 renderer="The install's own renderers (Direct3D 6, Glide)\n"
                          "are not used."),
}


def machine(path):
    with open(path, "rb") as f:
        head = f.read(0x400)
    pe = struct.unpack_from("<I", head, 0x3C)[0]
    if head[pe:pe + 4] != b"PE\0\0":
        sys.exit("%s: not a PE file" % path)
    return struct.unpack_from("<H", head, pe + 4)[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("version", help="e.g. 0.5.0")
    ap.add_argument("build")
    ap.add_argument("--out", default="dist")
    ap.add_argument("--config", default="Release")
    a = ap.parse_args()
    rel = os.path.join(a.build, a.config)
    files = [("Rayman2.exe", os.path.join(rel, "Rayman2.exe")),
             ("SDL3.dll", os.path.join(rel, "SDL3.dll")),
             ("recomplauncher.json", os.path.join(ROOT, "recomplauncher.json"))]
    for name, path in files:
        if not os.path.isfile(path):
            sys.exit("package.py: %s not found (build first)" % path)
    m = machine(files[0][1])
    if m not in KINDS or machine(files[1][1]) != m:
        sys.exit("package.py: Rayman2.exe and SDL3.dll must be both x86 or both x64")
    kind = KINDS[m]
    text = open(os.path.join(ROOT, "tools", "win", "README.txt"), encoding="utf-8").read()
    text = text.format(version="v" + a.version, **kind).replace("\r\n", "\n").replace("\n", "\r\n")
    os.makedirs(a.out, exist_ok=True)
    zpath = os.path.join(a.out, "rayman2-pc-sdl-v%s-%s.zip" % (a.version, kind["tag"]))
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, path in files:
            z.write(path, name)
            print("%s  %s" % (hashlib.sha256(open(path, "rb").read()).hexdigest(), name))
        z.writestr("README.txt", text)
    print("%s  %s" % (hashlib.sha256(open(zpath, "rb").read()).hexdigest(), os.path.basename(zpath)))


if __name__ == "__main__":
    main()

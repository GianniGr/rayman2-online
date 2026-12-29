#!/usr/bin/env python3
"""The picture check: frames 60 and 300 of every level, compared pixel by pixel.

  python tools/pictures.py take EXE DIR [--vk] [--jobs 2] [--frames 60,300] [--levels A,B] [--ini KEY=VALUE]
  python tools/pictures.py compare A B [--tolerance 0] [--allow 0]

take plays every level with tools/regress.py (sweep, fixed clock, input and random numbers) and keeps
the pictures as DIR/LEVEL_FRAME.png, with the original's look: every setting that changes the
lighting is off. Two runs of one build give the same pixels, so a change that should not be seen
is compared exactly. Two renderers or graphics cards differ slightly: --tolerance (the largest
difference of a colour channel still equal) and --allow (the pixels per picture that may exceed it).

compare names every picture that differs or is missing; exit code 0: none.
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor

from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
# the first two lines: settings only builds up to v0.8.0 have (the others ignore the keys)
ORIGINAL = ["SceneryLights=0", "MovingLights=0", "PixelLighting=0", "Shadows=0", "AmbientOcclusion=0",
            "GlobalIllumination=0", "HDR=0", "Bloom=0", "RenderScale=100", "AntiAliasing=1", "Anisotropy=1",
            "ModernGraphics=0"]


def to_png(path):
    Image.open(path).convert("RGB").save(path[:-4] + ".png", compress_level=1)
    os.remove(path)


def take(a):
    folder = os.path.abspath(a.dir)
    os.makedirs(folder, exist_ok=True)
    for name in os.listdir(folder):
        if name.endswith((".png", ".bmp")):
            os.remove(os.path.join(folder, name))
    last = max(int(f.split("-")[-1]) for f in a.frames.split(","))
    argv = [sys.executable, os.path.join(HERE, "regress.py"), "sweep", os.path.abspath(a.exe), folder + "_state",
            "--jobs", str(a.jobs), "--frames", str(last + 2), "--shots", folder, a.frames, "--vk" if a.vk else "--gl3"]
    if a.levels:
        argv += ["--levels", a.levels]
    for kv in ORIGINAL + a.ini:
        argv += ["--ini", kv]
    log = folder + "_state.log"
    with open(log, "w") as f:
        rc = subprocess.call(argv, stdout=f, stderr=subprocess.STDOUT)
    if rc:                                      # the sweep's own words: why levels are missing
        sys.stdout.write("".join(open(log, errors="replace").readlines()[-40:]))
    with ProcessPoolExecutor(4) as pool:
        list(pool.map(to_png, [os.path.join(folder, n) for n in os.listdir(folder) if n.endswith(".bmp")]))
    print("%s: %d pictures, sweep exit %d" % (a.dir, sum(n.endswith(".png") for n in os.listdir(folder)), rc))
    return rc


def differing(job):
    """(name, pixels above the tolerance, largest difference); -1 pixels: one is missing or of another size."""
    name, a, b, tolerance = job
    if not os.path.exists(a) or not os.path.exists(b):
        return name, -1, 0
    first, second = Image.open(a), Image.open(b)
    if first.size != second.size:
        return name, -1, 0
    r, g, bl = ImageChops.difference(first, second).split()
    histogram = ImageChops.lighter(ImageChops.lighter(r, g), bl).histogram()
    return name, sum(histogram[tolerance + 1:]), max(i for i, n in enumerate(histogram) if n)


def compare(a):
    names = sorted({n for d in (a.a, a.b) for n in os.listdir(d) if n.endswith(".png")})
    with ProcessPoolExecutor(4) as pool:
        results = list(pool.map(differing, [(n, os.path.join(a.a, n), os.path.join(a.b, n), a.tolerance) for n in names]))
    bad = [r for r in results if r[1] < 0 or r[1] > a.allow]
    for name, pixels, largest in bad:
        print("  %-22s %s" % (name[:-4], "missing or another size" if pixels < 0 else
                              "%d pixels, largest difference %d" % (pixels, largest)))
    print("pictures: %d compared, %d differ" % (len(results), len(bad)))
    return 1 if bad or not results else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    t = sub.add_parser("take")
    t.add_argument("exe")
    t.add_argument("dir")
    t.add_argument("--vk", action="store_true", help="the Vulkan renderer (default: OpenGL)")
    t.add_argument("--jobs", type=int, default=2)
    t.add_argument("--frames", default="60,300")
    t.add_argument("--levels", help="comma-separated level names (default: every level of the install)")
    t.add_argument("--ini", action="append", default=[], metavar="KEY=VALUE")
    c = sub.add_parser("compare")
    c.add_argument("a")
    c.add_argument("b")
    c.add_argument("--tolerance", type=int, default=0)
    c.add_argument("--allow", type=int, default=0)
    a = ap.parse_args()
    return take(a) if a.cmd == "take" else compare(a)


if __name__ == "__main__":
    sys.exit(main())

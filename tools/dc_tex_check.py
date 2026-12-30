#!/usr/bin/env python3
"""Check GLI/GLI_pvr.c (the Dreamcast texture decoder, RAYMAN2_DREAMCAST_LEVELS) on every texture
of a Dreamcast data folder: the C decoder and an independent Python decoder (numpy) must give the
same texels for every texture.

  python3 tools/dc_tex_check.py DCDATA          Linux or WSL; needs gcc -m32
  python tools/dc_tex_check.py DCDATA --sheet OUT.png [--level MENU] [--count 48]
                                               also the level's first textures as a picture

DCDATA is the folder of the player's own Dreamcast disc (FIX.TEX, LEVEL/LEVEL.TEX); nothing of it
is written. Exit code 0 when every texture matches.
"""
import argparse
import os
import struct
import subprocess
import sys

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE_DIR = os.path.join(ROOT, "Rayman2.exe")
INC = os.path.join(EXE_DIR, "include")

SRC = os.path.join(ROOT, "tools", "dc_tex_check")
PVR_C = os.path.join(EXE_DIR, "src", "GLI", "GLI_pvr.c")
OUT = os.path.join(ROOT, "build", "dc_tex_check")


def run(cmd):
    p = subprocess.run(cmd, cwd=OUT, capture_output=True, text=True, errors="replace")
    if p.returncode:
        print(" ".join(cmd))
        print((p.stdout + p.stderr).strip()[-3000:])
        sys.exit("build failed")


def build_check():
    exe = os.path.join(OUT, "dc_tex_check")
    run(["gcc", "-m32", "-O2", "-I" + INC, "-DRAYMAN2_DREAMCAST_LEVELS", "-o", exe,
         os.path.join(SRC, "check.c"), PVR_C])
    return exe


# ---- Python reference ----------------------------------------------------------------------

def unpack(src):
    out = bytearray()
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        i += 1
        if c == 0:
            out += src[i:i + 4]
            i += 4
        elif c & 1:
            off = struct.unpack_from("<H", src, i)[0]
            length = src[i + 2]
            i += 3
            d = len(out) - ((off << 7) + (c >> 1))
            for _ in range(length):
                out.append(out[d])
                d += 1
        else:
            while c > 2:
                out.append(src[i])
                i += 1
                c >>= 1
    return bytes(out)


def textures(path):
    data = open(path, "rb").read()
    if data[:4] != b"LZSS":
        sys.exit("%s: not a texture container" % path)
    pos = 4
    while pos + 4 <= len(data):
        end = pos + struct.unpack_from("<I", data, pos)[0]
        yield unpack(data[pos + 4:end])
        pos = end


_TWIDDLE = {}


def twiddle(w, h):
    """Index of texel (x, y) in Morton order (y in the even bits, x in the odd), per (h, w) array."""
    key = (w, h)
    if key not in _TWIDDLE:
        x = np.arange(w, dtype=np.uint32)[None, :]
        y = np.arange(h, dtype=np.uint32)[:, None]
        t = np.zeros((h, w), dtype=np.uint32)
        for b in range(11):
            t |= ((y >> b) & 1) << (2 * b)
            t |= ((x >> b) & 1) << (2 * b + 1)
        _TWIDDLE[key] = t
    return _TWIDDLE[key]


def to_argb(v, pix):
    v = v.astype(np.uint32)
    if pix == 0:
        a = np.where(v & 0x8000, 255, 0)
        r, g, b = (v >> 10 & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v & 31) * 255 // 31
    elif pix == 1:
        a = np.full_like(v, 255)
        r, g, b = (v >> 11 & 31) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31
    else:
        a, r, g, b = (v >> 12 & 15) * 17, (v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17
    return (a.astype(np.uint32) << 24) | (r << 16) | (g << 8) | b


def decode(t):
    o = 8 + struct.unpack_from("<I", t, 4)[0] if t[:4] == b"GBIX" else 0
    size, pix, fmt, _, _, w, h = struct.unpack_from("<IBBBBHH", t, o + 4)
    data = t[o + 16:o + 16 + size - 8]
    if fmt == 4:
        cb = np.frombuffer(data[:2048], dtype="<u2").reshape(256, 4)
        idx = np.frombuffer(data[len(data) - (w // 2) * (h // 2):], dtype=np.uint8)
        e = idx[twiddle(w // 2, h // 2)]                       # (h/2, w/2) codebook entries
        k = twiddle(2, 2)                                      # texel of a 2x2 entry
        v = cb[np.repeat(np.repeat(e, 2, 0), 2, 1), np.tile(k, (h // 2, w // 2))]
    else:
        top = np.frombuffer(data[len(data) - 2 * w * h:], dtype="<u2")
        s = min(w, h)
        x = np.arange(w)[None, :]
        y = np.arange(h)[:, None]
        v = top[(x // s + y // s) * s * s + np.tile(twiddle(s, s), (h // s, w // s))]
    return w, h, pix, fmt, to_argb(v, pix)


def digest(texels):
    """Two 32-bit sums over the texels in order: v * (i + 1), and v ^ (i * 0x9E3779B1)."""
    v = texels.astype(np.uint64)
    i = np.arange(len(v), dtype=np.uint64)
    s1 = int(np.sum((v * (i + 1)) & 0xFFFFFFFF) & 0xFFFFFFFF)
    s2 = int(np.sum(v ^ ((i * 0x9E3779B1) & 0xFFFFFFFF)) & 0xFFFFFFFF)
    return "%08x%08x" % (s1, s2)


def containers(d):
    files = [os.path.join(d, "FIX.TEX")]
    for lv in sorted(os.listdir(d)):
        p = os.path.join(d, lv, lv + ".TEX")
        if os.path.isfile(p):
            files.append(p)
    return files


def sheet(d, level, count, out):
    from PIL import Image
    tiles = []
    for i, t in enumerate(textures(os.path.join(d, level, level + ".TEX"))):
        if i >= count:
            break
        w, h, _, _, argb = decode(t)
        rgba = np.stack([argb >> 16 & 255, argb >> 8 & 255, argb & 255, argb >> 24], axis=-1).astype(np.uint8)
        tiles.append(Image.fromarray(rgba, "RGBA").resize((128, 128)))
    img = Image.new("RGBA", (8 * 128, ((len(tiles) + 7) // 8) * 128), (40, 40, 40, 255))
    for i, im in enumerate(tiles):
        img.paste(im, ((i % 8) * 128, (i // 8) * 128), im)
    img.save(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("dcdata")
    ap.add_argument("--sheet", help="PNG of a level's first textures (Python decoder)")
    ap.add_argument("--level", default="MENU")
    ap.add_argument("--count", type=int, default=48)
    a = ap.parse_args()
    if a.sheet:
        sheet(a.dcdata, a.level, a.count, a.sheet)
    os.makedirs(OUT, exist_ok=True)
    exe = build_check()
    files = containers(a.dcdata)
    p = subprocess.run([exe] + files, capture_output=True, text=True)
    lines = p.stdout.splitlines()
    n = bad = 0
    for fi, f in enumerate(files):
        for ti, t in enumerate(textures(f)):
            w, h, pix, fmt, argb = decode(t)
            want = "%d %d %d %d %d %d %s" % (fi, ti, w, h, pix, fmt, digest(argb.ravel()))
            got = lines[n] if n < len(lines) else "(missing)"
            if got != want:
                bad += 1
                if bad <= 10:
                    print("%s #%d: C %s, Python %s" % (os.path.basename(f), ti, got, want))
            n += 1
    extra = len(lines) - n
    print("%d containers, %d textures: %d differ%s; C exit %d" % (len(files), n, bad,
          ", %d extra C lines" % extra if extra else "", p.returncode))
    sys.exit(0 if bad == 0 and extra == 0 and p.returncode == 0 else 1)


if __name__ == "__main__":
    main()

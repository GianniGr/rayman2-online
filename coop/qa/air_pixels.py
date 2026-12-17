"""Check WGL backbuffer bytes against the status font, never generate evidence."""
import ctypes as c
from functools import lru_cache
from hashlib import sha256
import math
import struct

from qa.grapple_script import require


@lru_cache(maxsize=64)
def glyphs(text, size):
    """Same Windows font metrics as wgl/oso_hud.inc. Read just the coverage mask."""
    gdi = c.WinDLL("gdi32")
    handle = c.c_void_p
    for fn in (gdi.CreateCompatibleDC, gdi.CreateFontW, gdi.CreateDIBSection, gdi.SelectObject):
        fn.restype = handle
    dc = handle(gdi.CreateCompatibleDC(None))
    font = handle(gdi.CreateFontW(-size, 0, 0, 0, 700, 0, 0, 0, 1, 0, 0, 4, 0, "Segoe UI"))
    bitmap = None
    try:
        require(dc and font and gdi.SelectObject(dc, font), "Cannot select Segoe UI")
        extent = (c.c_long*2)()
        require(gdi.GetTextExtentPoint32W(dc, text, len(text), extent), "No HUD metrics")
        w, h = extent[0]+24, extent[1]+8
        require(24 < w <= 768 and 8 < h <= 88, "Bad text extent")
        header = struct.pack("<IiiHH24x", 40, w, -h, 1, 32)
        bits = handle()
        bitmap = handle(gdi.CreateDIBSection(dc, header, 0, c.byref(bits), None, 0))
        require(bitmap and bits and gdi.SelectObject(dc, bitmap), "Cannot select HUD mask")
        gdi.SetBkColor(dc, 0)
        gdi.SetTextColor(dc, 0xffffff)
        c.memset(bits, 0, w*h*4)
        require(gdi.TextOutW(dc, 12, 4, text, len(text)) and gdi.GdiFlush(), "No HUD mask")
        return w, h, c.string_at(bits, w*h*4)[::4]
    finally:
        gdi.DeleteDC(dc)
        if bitmap:
            gdi.DeleteObject(bitmap)
        if font:
            gdi.DeleteObject(font)


def bitmap(data, width, height):
    require(len(data) == 54+4*width*height and data[:2] == b"BM" and
            struct.unpack_from("<I4xIIiiHHI", data, 2) == (len(data), 54, 40, width, height, 1, 32, 0)
            and width >= 320 and height >= 240, "Malformed GL capture")
    body = data[54+4*width*(height//3):54+4*width*(height*4//5):97]
    require(len(set(body)) >= 16, "Blank game frame")
    return sha256(body).hexdigest()


def check_text(data, dims, viewport, box, text, size):
    """Sample the projected mask in bottom-up BGRA, including the actual digits.

    The TL shader cancels the quad's half-pixel origin. GL_LINEAR blends the
    four adjacent texels. Allow *any* underlying scene color, but no missing
    strokes or additional ink between them. Ignore the rounded outer edge.
    """
    width, height = dims
    x, y, w, h = box
    a, b, mask = glyphs(text, size)
    require((w, h) == (a, b), "Wrong glyph extent")
    sx, sy = width/viewport[0], height/viewport[1]
    ink = 0
    for j in range(math.ceil((y+2)*sy), int((y+h-2)*sy)):
        v = (j+.5)/sy-y-.5
        iy = int(v)
        fy = v-iy
        for i in range(math.ceil((x+10)*sx), int((x+w-10)*sx)):
            u = (i+.5)/sx-x-.5
            ix = int(u)
            fx = u-ix
            k = iy*w+ix
            coverage = ((1-fy)*((1-fx)*mask[k]+fx*mask[k+1]) +
                        fy*((1-fx)*mask[k+w]+fx*mask[k+w+1]))/255
            alpha = .8+.2*coverage
            pos = 54+4*((height-1-j)*width+i)
            for value, base, gain in zip(data[pos:pos+3], (38, 22, 12), (93, 202, 243)):
                lo = (base+gain*coverage)*alpha
                require(lo-6 <= value <= lo+255*(1-alpha)+6,
                        f"Backbuffer differs from {text!r} at ({i},{j})")
            ink += coverage > .9
    require(ink >= 30, "Insufficient visible glyphs")
    return ink


def check_clear(data, dims):
    """Check the whole air band, including LOW, even when there was no HUD row."""
    width, height = dims
    ink = 0
    for j in range(height*21//100, height*30//100):
        start = 54+4*(height-1-j)*width
        for i in range(start, start+4*(width*38//100), 4):
            b, g, r = data[i:i+3]
            ink += r >= 245 and 214 <= g <= 230 and 122 <= b <= 138
    require(ink < 15, f"Unexpected status ink in air band ({ink} pixels)")

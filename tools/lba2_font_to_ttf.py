#!/usr/bin/env python3
"""Convert the LBA2 bitmap font (RESS.HQR entry 1) into a TrueType font.

Run it on YOUR OWN copy of LBA2; do not commit the generated font to a public repo.
  python lba2_font_to_ttf.py <path-to>/LBA2/RESS.HQR  LBA2Pixel.ttf            (blocky, exact bitmap)
  python lba2_font_to_ttf.py <path-to>/LBA2/RESS.HQR  LBA2Smooth.ttf --smooth  (rounded corners, same design)
Requires: pip install fonttools
Each bitmap pixel becomes a square in the outline, so the font stays crisp and blocky at any size.
"""
import struct, sys
import numpy as np
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

PX = 40            # font units per bitmap pixel (UPM 1000 -> 25 px cell)
BASELINE = 29      # bitmap row of the baseline (caps start at row 7 and are 22 rows tall)
TRACK = 2          # extra pixels of spacing after each glyph
PAD = 2            # transparent margin (in bitmap pixels) kept around every glyph on all four sides

def lz(src, size, method):
    out = bytearray(); i = 0
    while len(out) < size and i < len(src):
        flags = src[i]; i += 1
        for b in range(8):
            if len(out) >= size: break
            if flags >> b & 1:
                out.append(src[i]); i += 1
            else:
                w = src[i] | src[i + 1] << 8; i += 2
                off = (w >> 4) + 1; ln = (w & 15) + method + 1
                for _ in range(ln): out.append(out[-off])
    return bytes(out[:size])

def hqr_entry(path, index):
    d = open(path, 'rb').read()
    n = struct.unpack_from('<I', d, 0)[0] // 4
    o = struct.unpack_from('<I', d, 4 * index)[0]
    rs, cs, t = struct.unpack_from('<IIH', d, o)
    raw = d[o + 10:o + 10 + cs]
    return raw if t == 0 else lz(raw, rs, t)

def glyph_rows(f, o):
    w, h, xo, yo = f[o], f[o + 1], f[o + 2], f[o + 3]
    p = o + 4; rows = []
    for y in range(h):
        n = f[p]; p += 1; x = 0; draw = False; runs = []
        for _ in range(n):
            ln = f[p]; p += 1
            if draw: runs.append((x, x + ln))
            x += ln; draw = not draw
        rows.append(runs)
    return w, h, xo, yo, rows

def smooth_shapes(rows, w, yo, U=10, sigma=0.72, tol=0.16):
    """Trace a blurred+thresholded version of the bitmap into polygons (font units)."""
    import cv2
    from skimage import measure
    h = len(rows); P = 3
    bm = np.zeros((h + 2*P, w + 2*P), np.float32)
    for y, runs in enumerate(rows):
        for x0, x1 in runs: bm[y+P, x0+P:x1+P] = 1
    big = cv2.resize(bm, (bm.shape[1]*U, bm.shape[0]*U), interpolation=cv2.INTER_NEAREST)
    big = cv2.GaussianBlur(big, (0, 0), sigma*U)
    cons = [measure.approximate_polygon(c, tol*U/4) for c in measure.find_contours(np.pad(big, 1), 0.5)]
    cons = [c - 1 for c in cons if len(c) >= 4]
    polys = [[(c1/U - P, c0/U - P) for c0, c1 in c[:-1]] for c in cons]     # (x, y) in bitmap px, y down
    out = []
    for i, pl in enumerate(polys):
        depth = sum(cv2.pointPolygonTest(np.array(o, np.float32), (float(pl[0][0]), float(pl[0][1])), False) > 0
                    for j, o in enumerate(polys) if j != i)
        pts = [(int(round(x*PX)), int(round((BASELINE-(yo+y))*PX))) for x, y in pl]
        area = sum(pts[k][0]*pts[(k+1) % len(pts)][1] - pts[(k+1) % len(pts)][0]*pts[k][1] for k in range(len(pts)))
        want_cw = depth % 2 == 0                      # outer contours clockwise, holes counter-clockwise
        if (area < 0) != want_cw: pts.reverse()
        out.append(pts)
    return out

def main(hqr, out, smooth=False):
    f = hqr_entry(hqr, 1)
    offs = struct.unpack_from('<256I', f, 0)
    glyphs, adv, cmap, order = {}, {}, {}, ['.notdef']
    ext = {'top': 0, 'bot': 0}
    blank = glyph_rows(f, offs[196])[4]    # code 196 (A-umlaut) is an unused slot in this font
    def rect_glyph(rects):
        pen = TTGlyphPen(None)
        for x0, y0, x1, y1 in rects:   # clockwise contour (y up)
            pen.moveTo((x0, y0)); pen.lineTo((x0, y1)); pen.lineTo((x1, y1)); pen.lineTo((x1, y0)); pen.closePath()
        return pen.glyph()
    glyphs['.notdef'] = rect_glyph([(2*PX, 0, 14*PX, 22*PX)]); adv['.notdef'] = 16*PX
    for c in range(32, 256):
        o = offs[c]
        if o == 0 or o + 4 > len(f): continue
        w, h, xo, yo, rows = glyph_rows(f, o)
        if rows == blank or not any(rows):  # LBA2 marks unused codes with a small placeholder dot
            if c != 32: continue
            rows = []                        # space: empty outline, normal advance
        # merge identical runs on consecutive rows into taller rectangles
        rects, open_ = [], {}
        for y, runs in enumerate(rows + [[]]):
            cur = set(runs)
            for r in list(open_):
                if r not in cur:
                    y0 = open_.pop(r); rects.append((r, y0, y))
            for r in cur:
                open_.setdefault(r, y)
        shapes = [(x0*PX, (BASELINE-(yo+y1))*PX - 3, x1*PX, (BASELINE-(yo+y0))*PX + 3) for (x0, x1), y0, y1 in rects]
        uc = ord(bytes([c]).decode('cp850'))   # the game font is laid out in the DOS code page 850
        name = 'uni%04X' % uc
        if smooth and rows:
            pen = TTGlyphPen(None)
            for pts in smooth_shapes(rows, w, yo):
                pen.moveTo(pts[0]); [pen.lineTo(p) for p in pts[1:]]; pen.closePath()
            glyphs[name] = pen.glyph()
        else:
            if shapes:
                xs0 = min(r[0] for r in shapes); xs1 = max(r[2] for r in shapes)
                ys0 = min(r[1] for r in shapes); ys1 = max(r[3] for r in shapes)
                ext['top'] = max(ext['top'], ys1); ext['bot'] = min(ext['bot'], ys0)
                m = PAD * PX; q = 4        # two ~0.1 px specks at opposite corners: invisible, but they make the
                shapes = shapes + [(xs0-m, ys0-m, xs0-m+q, ys0-m+q), (xs1+m-q, ys1+m-q, xs1+m, ys1+m)]  # bitmap bigger
            glyphs[name] = rect_glyph(shapes)
        adv[name] = (w + (0 if c == 32 else TRACK)) * PX
        cmap[uc] = name; order.append(name)
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order); fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({n: (adv[n], glyphs[n].xMin if hasattr(glyphs[n], 'xMin') and glyphs[n].numberOfContours else 0) for n in order})
    asc = ext['top'] + (PAD + 1) * PX; dsc = -ext['bot'] + (PAD + 1) * PX
    fb.setupHorizontalHeader(ascent=asc, descent=-dsc)
    fb.setupNameTable({'familyName': 'LBA2 Pixel', 'styleName': 'Regular'})
    fb.setupOS2(sTypoAscender=asc, sTypoDescender=-dsc, usWinAscent=asc, usWinDescent=dsc)
    fb.setupPost()
    # A do-nothing hinting program. FreeType auto-hints fonts that have no instructions at all, which
    # snaps/flattens blocky shapes; having a (no-op) program makes it use the plain outline instead.
    from fontTools.ttLib import newTable
    from fontTools.ttLib.tables import ttProgram
    prep = newTable('prep'); prep.program = ttProgram.Program(); prep.program.fromBytecode(bytes([0xB0, 0x00, 0x21]))
    fb.font['prep'] = prep
    fb.save(out)
    print('wrote', out, len(cmap), 'glyphs')

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], '--smooth' in sys.argv)

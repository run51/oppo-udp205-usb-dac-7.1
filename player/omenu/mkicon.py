#!/usr/bin/env python3
# Renders the OPPO Music Home tile icon (tile.svg) to the PNG the player shows: 66 x 66 RGBA, white strokes on
# transparent, as OPPO's own Home icons (image_mediacenter.bin: 66 x 66 RGBA PNGs, white outlines: ~4.1 px for the Setup gear's
# outer line, ~2.3 px for its inner rings, the gear 62 x 63 px, measured on TV photos).
# Only what tile.svg uses: <circle>, <path> with M/m L/l H/h V/v Z/z, stroke width, round caps and joins, no fill.
# Coverage: exact distance to each stroke, 8 x 8 samples per pixel. Pixel data in stored deflate blocks (17.6 KB):
# deterministic, the same SVG gives the same bytes whatever the zlib (only its CRC-32 and Adler-32 are used).
#   python3 -I mkicon.py tile.svg out.png [size]
import math, re, struct, sys, zlib

def parse(svg):
    vb = [float(v) for v in re.search(r'viewBox="([^"]+)"', svg).group(1).split()]
    width = float(re.search(r'stroke-width="([0-9.]+)"', svg).group(1))
    shapes = []   # ('circle', cx, cy, r) or ('seg', x0, y0, x1, y1)
    for m in re.finditer(r'<circle\s+([^>]*)/>', svg):
        a = dict(re.findall(r'(\w+)="([^"]+)"', m.group(1)))
        shapes.append(('circle', float(a['cx']), float(a['cy']), float(a['r'])))
    for m in re.finditer(r'<path\s+[^>]*d="([^"]+)"', svg):
        toks = re.findall(r'[MmLlHhVvZz]|-?[0-9.]+', m.group(1))
        x = y = sx = sy = 0.0; cmd = None; i = 0
        while i < len(toks):
            t = toks[i]
            if t.isalpha(): cmd = t; i += 1
            if cmd in 'Zz':
                shapes.append(('seg', x, y, sx, sy)); x, y = sx, sy; continue
            if cmd in 'Mm':
                nx, ny = float(toks[i]), float(toks[i + 1]); i += 2
                if cmd == 'm': nx, ny = x + nx, y + ny
                x, y, sx, sy = nx, ny, nx, ny; cmd = 'L' if cmd == 'M' else 'l'; continue
            if cmd in 'Ll':
                nx, ny = float(toks[i]), float(toks[i + 1]); i += 2
                if cmd == 'l': nx, ny = x + nx, y + ny
            elif cmd in 'Hh':
                nx, ny = float(toks[i]), y; i += 1
                if cmd == 'h': nx = x + nx
            elif cmd in 'Vv':
                nx, ny = x, float(toks[i]); i += 1
                if cmd == 'v': ny = y + ny
            shapes.append(('seg', x, y, nx, ny)); x, y = nx, ny
    return vb, width, shapes

def dist(px, py, s):
    if s[0] == 'circle': return abs(math.hypot(px - s[1], py - s[2]) - s[3])
    _, x0, y0, x1, y1 = s
    dx, dy = x1 - x0, y1 - y0; L = dx * dx + dy * dy
    t = 0.0 if L == 0 else max(0.0, min(1.0, ((px - x0) * dx + (py - y0) * dy) / L))
    return math.hypot(px - (x0 + t * dx), py - (y0 + t * dy))

def render(svg, size):
    vb, width, shapes = parse(svg)
    sc = size / vb[2]; half = width / 2; N = 8
    rows = []
    for y in range(size):
        row = bytearray(b'\0')
        for x in range(size):
            hit = 0
            for j in range(N):
                for i in range(N):
                    px = vb[0] + (x + (i + 0.5) / N) / sc; py = vb[1] + (y + (j + 0.5) / N) / sc
                    if any(dist(px, py, s) <= half for s in shapes): hit += 1
            a = (hit * 255 + N * N // 2) // (N * N)
            row += bytes((255, 255, 255, a))
        rows.append(bytes(row))
    return rows

def stored(raw):   # a zlib stream of stored (uncompressed) deflate blocks: the same bytes with any zlib
    out = b'\x78\x01'
    for i in range(0, len(raw), 65535):
        blk = raw[i:i + 65535]
        out += bytes((1 if i + 65535 >= len(raw) else 0,)) + struct.pack('<HH', len(blk), len(blk) ^ 0xffff) + blk
    return out + struct.pack('>I', zlib.adler32(raw) & 0xffffffff)

def png(rows, size):
    def chunk(t, c): return struct.pack('>I', len(c)) + t + c + struct.pack('>I', zlib.crc32(t + c) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', stored(b''.join(rows))) + chunk(b'IEND', b''))

if __name__ == '__main__':
    size = int(sys.argv[3]) if len(sys.argv) > 3 else 66
    open(sys.argv[2], 'wb').write(png(render(open(sys.argv[1]).read(), size), size))

#!/usr/bin/env python3
# Images of the sample scene (scene.txt), for the host tests and a first look on the TV: a dark gradient background
# with the glass panels' places, and plain covers. python3 -I mksample.py (writes the PNGs next to it).
import os, struct, zlib
def png(path, w, h, px):
    raw = b''.join(b'\0' + b''.join(bytes(px(x, y)) for x in range(w)) for y in range(h))
    def ch(t, c): return struct.pack('>I', len(c)) + t + c + struct.pack('>I', zlib.crc32(t + c) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                           ch(b'IDAT', zlib.compress(raw, 9)) + ch(b'IEND', b''))
D = os.path.dirname(os.path.abspath(__file__))
def bg(x, y):
    g = 20 + y * 30 // 1080
    if 1340 <= x < 1880 and 160 <= y < 930 or 40 <= x < 1880 and 30 <= y < 130: g += 18   # the glass panels
    return (g, g, g + 12, 255)
png(os.path.join(D, 'bg-s1.png'), 1920, 1080, bg)
for i, c in enumerate([(200, 60, 60), (60, 160, 90), (60, 90, 200), (200, 160, 40), (140, 60, 180), (40, 170, 180)]):
    png(os.path.join(D, 'c-%d-172.png' % (i + 1)), 172, 172, lambda x, y, c=c: c + (255,) if 8 < x < 164 and 8 < y < 164 else (255, 255, 255, 255))
png(os.path.join(D, 'c-1-220.png'), 220, 220, lambda x, y: (200, 60, 60, 255))

#!/usr/bin/env python3
# Images of the sample scene (scene.txt), for the host tests and a first look on the TV: a dark gradient background
# with the glass panels' places, and plain covers. python3 -I mksample.py (writes the PNGs next to it). With Pillow,
# also the images of calibration-jpeg.txt and of the one-image scenes t*.txt: the background and a quartered cover as
# baseline JPEG (4:2:0, quality 90), the quartered cover as PNG, a PNG with alpha, a small background to scale up, and
# the colour test (red, green, blue, white at alpha 128) as PNG and JPEG, and the grey ramps of the banding test.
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

# calibration-jpeg.txt: a cover in four quarters (red, green, blue, yellow; white lines), a white disc with alpha
# (opaque centre, half-transparent ring, transparent corners)
def quad(x, y):
    if x in (0, 1, 85, 86, 170, 171) or y in (0, 1, 85, 86, 170, 171): return (255, 255, 255, 255)
    return [(200, 40, 40, 255), (40, 170, 70, 255), (40, 80, 210, 255), (220, 190, 30, 255)][(y >= 86) * 2 + (x >= 86)]
def disc(x, y):
    r2 = (x - 86) ** 2 + (y - 86) ** 2
    return (255, 255, 255, 255 if r2 < 50 * 50 else 128 if r2 < 80 * 80 else 0)
png(os.path.join(D, 'q-172.png'), 172, 172, quad)
# the PNG colour test (t03 / t04): pure red, green, blue quarters and a white one at alpha 128
def rgbw(x, y):
    return [(255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255), (255, 255, 255, 128)][(y >= 86) * 2 + (x >= 86)]
png(os.path.join(D, 'rgbw-172.png'), 172, 172, rgbw)
png(os.path.join(D, 'a-172.png'), 172, 172, disc)
try:
    from PIL import Image
except ImportError:
    Image = None
def jpeg(path, w, h, px):
    im = Image.new('RGB', (w, h)); im.putdata([px(x, y)[:3] for y in range(h) for x in range(w)])
    im.save(path, 'JPEG', quality=90, subsampling=2, progressive=False, optimize=False)
if Image:
    jpeg(os.path.join(D, 'bg-s1.jpg'), 1920, 1080, bg)
    jpeg(os.path.join(D, 'bg-small.jpg'), 480, 270, lambda x, y: bg(x * 4, y * 4))
    jpeg(os.path.join(D, 'q-172.jpg'), 172, 172, quad)
    jpeg(os.path.join(D, 'rgbw-172.jpg'), 172, 172, rgbw)
    # the banding test (t15 / t16): a grey ramp 0..255 over the width in the top half, 10..60 in the bottom half; the
    # JPEG at quality 95 without chroma subsampling, as the owner's test
    def ramp(x, y):
        v = (x * 255 * 2 + 1919) // (2 * 1919) if y < 540 else 10 + (x * 50 * 2 + 1919) // (2 * 1919)
        return (v, v, v, 255)
    png(os.path.join(D, 'ramp-1920.png'), 1920, 1080, ramp)
    im = Image.new('RGB', (1920, 1080)); im.putdata([ramp(x, y)[:3] for y in range(1080) for x in range(1920)])
    im.save(os.path.join(D, 'ramp-1920.jpg'), 'JPEG', quality=95, subsampling=0, progressive=False, optimize=False)
    jpeg(os.path.join(D, 'c-1-220.jpg'), 220, 220, lambda x, y: (200, 60, 60, 255))

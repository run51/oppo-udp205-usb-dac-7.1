"""The icon by the clock (oppodac/ui/tray.ico): OPPO's "O" as a white ring over a blue bar, on a black rounded square.
Drawn for each size Windows asks for the notification area (16 px at 100 %, 20 at 125 %, 24 at 150 %, 32 at 200 %…),
its strokes on whole pixels, rather than one picture shrunk.
    python installer/make_tray_icon.py        (needs Pillow; previews in installer/tray-preview.png)"""
import os

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "oppodac", "ui", "tray.ico")
SIZES = (16, 20, 24, 32, 40, 48, 64)
K = 8                                   # drawn 8 times larger, then reduced


def draw(n):
    s = n / 32.0
    big = Image.new("RGBA", (n * K, n * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(big)
    edge = 0 if n < 24 else 1                                 # (a margin only where there is room)
    d.rounded_rectangle([edge * K, edge * K, (n - edge) * K - 1, (n - edge) * K - 1], radius=round(7 * s * K),
                        fill=(11, 11, 14, 255))
    stroke = max(2, round(3.6 * s))
    outer = round(9.4 * s)                                    # ring, outer radius
    cx, cy = n / 2.0, round(13.8 * s * 2) / 2.0
    d.ellipse([(cx - outer) * K, (cy - outer) * K, (cx + outer) * K, (cy + outer) * K], fill=(255, 255, 255, 255))
    inner = outer - stroke
    d.ellipse([(cx - inner) * K, (cy - inner) * K, (cx + inner) * K, (cy + inner) * K], fill=(11, 11, 14, 255))
    bh = max(2, round(2.6 * s))
    by = min(n - edge - bh - max(1, round(2 * s)), round(cy + outer + max(1, round(2 * s))))
    bx = round(9 * s)
    d.rounded_rectangle([bx * K, by * K, (n - bx) * K - 1, (by + bh) * K - 1], radius=bh * K // 2, fill=(77, 163, 255, 255))
    return big.resize((n, n), Image.LANCZOS)


def main():
    imgs = [draw(n) for n in SIZES]
    imgs[-1].save(OUT, format="ICO", sizes=[(n, n) for n in SIZES], append_images=imgs[:-1])
    # previews: each size, then 6 times larger pixel by pixel, on Windows' dark and light taskbar
    w = sum(n * 6 + 12 for n in SIZES) + 12
    prev = Image.new("RGB", (w, 2 * (64 * 6 + 24)), (28, 28, 28))
    x = 12
    for n, im in zip(SIZES, imgs):
        for row, bg in enumerate(((28, 28, 28), (238, 238, 238))):
            tile = Image.new("RGB", (n, n), bg)
            tile.paste(im, (0, 0), im)
            y = 12 + row * (64 * 6 + 24)
            prev.paste(Image.new("RGB", (n * 6, n * 6), bg), (x, y))
            prev.paste(tile.resize((n * 6, n * 6), Image.NEAREST), (x, y))
        x += n * 6 + 12
    prev.save(os.path.join(HERE, "tray-preview.png"))
    print("written:", os.path.normpath(OUT), [im.size for im in imgs])


if __name__ == "__main__":
    main()

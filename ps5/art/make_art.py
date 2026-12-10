#!/usr/bin/env python3
"""GoldenEye 007 PS5 - home-screen art from a cover picture ("bring your own cover").

    make_art.py <cover image> <out dir>     icon0.png 512x512, pic1.png 1920x1080, pic0.png 3840x2160
    make_art.py --default <out .png>        draw the plain default cover (ps5/art/default-cover.png)

The cover is fitted whole into each size (nothing cut off) on a background
the colour of its own border, so a cover on black gets black bars that don't
show. Your own cover goes in ps5/art/local/cover.png (or .jpg), which git
ignores; without one, ps5/art/default-cover.png is used. Needs Pillow.
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SIZES = {"icon0.png": (512, 512), "pic1.png": (1920, 1080), "pic0.png": (3840, 2160)}
FONT_DIRS = ["/usr/share/fonts/truetype/dejavu", "/Library/Fonts", "/System/Library/Fonts/Supplemental"]


def border_colour(img):
    """The average colour of the picture's outermost pixels."""
    w, h = img.size
    px = img.load()
    edge = [px[x, 0] for x in range(w)] + [px[x, h - 1] for x in range(w)]
    edge += [px[0, y] for y in range(h)] + [px[w - 1, y] for y in range(h)]
    return tuple(sum(c[i] for c in edge) // len(edge) for i in range(3))


def fit(img, size, background):
    """img scaled to fit size whole, centred on background."""
    w, h = size
    scale = min(w / img.width, h / img.height)
    scaled = img.resize((max(1, round(img.width * scale)), max(1, round(img.height * scale))),
                        Image.LANCZOS)
    out = Image.new("RGB", size, background)
    out.paste(scaled, ((w - scaled.width) // 2, (h - scaled.height) // 2))
    return out


def make(cover, out_dir):
    img = Image.open(cover).convert("RGB")
    background = border_colour(img)
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, size in SIZES.items():
        fit(img, size, background).save(out_dir / name, optimize=True)
        print(f"{out_dir / name}: {size[0]}x{size[1]} from {cover}")


def font(name, size):
    for d in FONT_DIRS:
        p = Path(d) / name
        if p.exists():
            return ImageFont.truetype(str(p), size)
    sys.exit(f"font {name} not found (Ubuntu: fonts-dejavu-core)")


def draw_default(out):
    """A plain square: dark background, a thin gold ring, "GE" and "007"."""
    s = 1024
    img = Image.new("RGB", (s, s), (10, 10, 12))
    d = ImageDraw.Draw(img)
    gold, red = (201, 162, 39), (196, 30, 36)
    d.ellipse((112, 112, s - 112, s - 112), outline=gold, width=10)
    top = font("DejaVuSerif-Bold.ttf", 200)
    big = font("DejaVuSans-Bold.ttf", 300)
    for text, f, colour, y in (("GE", top, gold, 330), ("007", big, red, 600)):
        d.text((s // 2, y), text, font=f, fill=colour, anchor="mm")
    img.save(out, optimize=True)
    print(f"{out}: default cover {s}x{s}")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--default":
        draw_default(Path(sys.argv[2]))
    elif len(sys.argv) == 3:
        make(Path(sys.argv[1]), Path(sys.argv[2]))
    else:
        sys.exit(__doc__)

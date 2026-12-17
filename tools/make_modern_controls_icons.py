#!/usr/bin/env python3
"""Draws the Modern Controls button icons: 16x16 white-on-transparent images, which the game tints like its own
button glyphs. One set per controller family. Needs Pillow (a development tool only; the game uses the PNGs).

    python3 tools/make_modern_controls_icons.py

Writes mm/assets/custom/textures/modern_controls/<family>_<glyph>.ia8.png, packed into 2ship.o2r by the
Generate2ShipOtr target as textures/modern_controls/<family>_<glyph>.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

SIZE = 16
SCALE = 8  # drawn large, then scaled down, for smooth edges
OUT = os.path.join(os.path.dirname(__file__), "..", "mm", "assets", "custom", "textures", "modern_controls")
FONT_PATH = "/System/Library/Fonts/Helvetica.ttc"

FAMILIES = {
    # glyph: label on a round face button, or a PlayStation symbol
    "xbox": {"south": "A", "east": "B", "west": "X", "north": "Y", "lb": "LB", "rb": "RB", "lt": "LT", "rt": "RT"},
    "ps": {"south": "cross", "east": "circle", "west": "square", "north": "triangle", "lb": "L1", "rb": "R1",
           "lt": "L2", "rt": "R2"},
    "switch": {"south": "B", "east": "A", "west": "Y", "north": "X", "lb": "L", "rb": "R", "lt": "ZL", "rt": "ZR"},
}


def font(px):
    return ImageFont.truetype(FONT_PATH, px, index=1)  # Helvetica Bold


def cut_text(draw, text, box, px):
    """Writes text in transparent (cut out of the white shape), centred in box."""
    f = font(px)
    left, top, right, bottom = draw.textbbox((0, 0), text, font=f)
    x = (box[0] + box[2]) / 2 - (right - left) / 2 - left
    y = (box[1] + box[3]) / 2 - (bottom - top) / 2 - top
    draw.text((x, y), text, font=f, fill=(255, 0))


def face(label):
    s = SIZE * SCALE
    img = Image.new("LA", (s, s), (255, 0))
    d = ImageDraw.Draw(img)
    d.ellipse((2, 2, s - 3, s - 3), fill=(255, 255))
    inner = (s * 0.28, s * 0.28, s * 0.72, s * 0.72)
    w = SCALE * 1.6
    if label == "cross":
        d.line((inner[0], inner[1], inner[2], inner[3]), fill=(255, 0), width=int(w))
        d.line((inner[0], inner[3], inner[2], inner[1]), fill=(255, 0), width=int(w))
    elif label == "circle":
        d.ellipse(inner, outline=(255, 0), width=int(w))
    elif label == "square":
        d.rectangle(inner, outline=(255, 0), width=int(w))
    elif label == "triangle":
        cx = s / 2
        d.polygon([(cx, inner[1]), (inner[2], inner[3] - SCALE), (inner[0], inner[3] - SCALE)], outline=(255, 0),
                  width=int(w))
    else:
        cut_text(d, label, (0, 0, s, s), int(s * 0.62))
    return img


def shoulder(label):
    s = SIZE * SCALE
    img = Image.new("LA", (s, s), (255, 0))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((1, s * 0.18, s - 2, s * 0.82), radius=s * 0.2, fill=(255, 255))
    cut_text(d, label, (0, s * 0.18, s, s * 0.82), int(s * (0.5 if len(label) > 1 else 0.6)))
    return img


def dpad(direction):
    s = SIZE * SCALE
    img = Image.new("LA", (s, s), (255, 0))
    d = ImageDraw.Draw(img)
    arm = s * 0.34
    lo, hi = (s - arm) / 2, (s + arm) / 2
    d.rectangle((1, lo, s - 2, hi), fill=(255, 120))  # the cross, faint
    d.rectangle((lo, 1, hi, s - 2), fill=(255, 120))
    d.rectangle((s / 2, lo, s - 2, hi), fill=(255, 255))  # the right arm, solid, then turned
    return img.rotate({"dright": 0, "dup": 90, "dleft": 180, "ddown": 270}[direction])


def save(img, name):
    # The 2Ship exporter reads ia8 textures from RGBA PNGs.
    small = img.resize((SIZE, SIZE), Image.LANCZOS)
    lum, alpha = small.split()
    Image.merge("RGBA", (lum, lum, lum, alpha)).save(os.path.join(OUT, name))


def main():
    os.makedirs(OUT, exist_ok=True)
    count = 0
    for family, glyphs in FAMILIES.items():
        for glyph, label in glyphs.items():
            img = shoulder(label) if glyph in ("lb", "rb", "lt", "rt") else face(label)
            save(img, f"{family}_{glyph}.ia8.png")
            count += 1
        for direction in ("dright", "dup", "dleft", "ddown"):
            save(dpad(direction), f"{family}_{direction}.ia8.png")
            count += 1
    print(f"wrote {count} icons to {os.path.normpath(OUT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

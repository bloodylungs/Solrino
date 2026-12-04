"""Draft: the original Donor of the Month (magenta star over gold ribbon
tails), polished. Same layout, colours and glow, with ribbon tails that fold
and shade like real ribbon, a raised gold S, a crisper gold edge and one clean
shine.

    python scripts/solrino-badges/donor_of_the_month_v2.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, MASTER, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_emblem, sd_letter, sd_polygon, chrome, two_tone, LETTER_FIT, SHAPE)
from donor_of_the_month_options import lit_metal, sweep  # noqa: E402
import supporter_ruby  # noqa: E402


def donor_of_the_month_v2():
    scale = 0.76
    cy = -0.13
    outer = sd_emblem(scale, cy)
    cover = fill(outer)
    glow = np.exp(-np.maximum(outer, 0) / 0.09) * (outer > -0.001)
    down, size, thickness = LETTER_FIT[SHAPE]
    letter_d = sd_letter(scale, down * scale + cy, thickness * scale, size)
    letter = fill(letter_d)
    # Gold edge: a band just inside the star's outline
    edge = smooth(-0.05, -0.035, outer) * (outer < 0)

    # Same tails as the original, each split down the middle into two faces
    # so it reads as a folded ribbon
    left = sd_polygon([(-0.13, 0.2), (-0.46, 0.2), (-0.56, 0.93), (-0.36, 0.76), (-0.2, 0.93)]) - 0.012
    right = sd_polygon([(0.13, 0.2), (0.2, 0.93), (0.36, 0.76), (0.56, 0.93), (0.46, 0.2)]) - 0.012
    left_fold = X - (-0.31 - 0.07 * (Y - 0.2))
    right_fold = X - (0.31 + 0.07 * (Y - 0.2))
    gold_dark, gold, gold_light = rgb("#a86200"), rgb("#f2b200"), rgb("#fff0a0")
    pink, pink_light, pink_dark = rgb("#ec1f86"), rgb("#ffd9ec"), rgb("#54002e")
    white = rgb("#ffffff")
    frame_edge = smooth(1.0, 0.9, np.maximum(np.abs(X), np.abs(Y)))
    shown = np.maximum(smooth(0.2, 0.0, outer), smooth(0.05, 0.0, np.minimum(left, right))) * frame_edge

    # Facets are worked out for a star at the middle; move them to this star
    supporter_ruby.STAR_DOWN = (cy / scale)
    facets = shifted_facets(scale, cy)[..., None]
    depth = smooth(0.0, 0.62, np.hypot(X, Y - cy))[..., None]
    tips = [(math.cos(-math.pi / 2 + TAU * k / 5) * 0.9 * scale,
             math.sin(-math.pi / 2 + TAU * k / 5) * 0.9 * scale + cy) for k in (0, 1, 4)]

    def shine_band(f):
        return np.exp(-(((X + Y * 0.55) - (-2.4 + 4.8 * f)) / 0.11) ** 2)

    def tail(d, fold, outer_face_on_left):
        light_face = (fold < 0) if outer_face_on_left else (fold > 0)
        face = np.where(light_face, 1.0, 0.72)[..., None]
        color = mix(gold_dark, gold, smooth(0.15, 0.75, Y)[..., None]) * face
        # A thin highlight along the fold, and darker where it tucks behind the star
        crease = np.exp(-(fold / 0.012) ** 2)[..., None]
        color = color + (gold_light - color) * crease * 0.5
        color = color * (0.55 + 0.45 * smooth(0.18, 0.5, Y))[..., None]
        return color

    def satin(f):
        return np.exp(-(((X * 0.4 + Y) - (0.1 + 1.0 * ((f * 1.0) % 1.0))) / 0.06) ** 2)

    def run(f):
        phase = TAU * f
        pulse = 0.75 + 0.25 * math.sin(phase * 2)
        out = np.ones((MASTER, MASTER, 3), np.float32) * 0.012
        out = over(out, tail(left, left_fold, True), fill(left))
        out = over(out, tail(right, right_fold, False), fill(right))
        out = out + rgb("#ff3d9e") * (glow * pulse * 0.85)[..., None]
        # A cut magenta gem: ten facets, each lit at its own angle
        gem = mix(rgb("#8a0848"), pink, np.clip(facets * 1.5, 0, 1))
        gem = mix(gem, rgb("#ff8ac4"), np.clip(facets - 0.45, 0, 1) * 1.8)
        gem = gem * (1.1 - 0.2 * depth)
        gem = gem + (pink_light - gem) * (shine_band(f)[..., None] * 0.55)
        out = over(out, gem, cover)
        out = over(out, lit_metal(outer, 0.05, gold, gold_light, white), edge)
        # A soft dark shadow under the S lifts it off the star
        shadow = fill(sd_letter(scale, down * scale + cy + 0.025, thickness * scale, size) - 0.01)
        out = over(out, pink_dark * 0.7, shadow * 0.6)
        out = over(out, lit_metal(letter_d, 0.05, gold_dark, gold, gold_light), letter)
        tails_mask = fill(np.minimum(left, right))
        out = out + gold_light * (satin(f) * tails_mask * 0.45)[..., None]
        flash = np.clip(mb.glints(tips, f, size=0.15, span=0.2), 0, 1)
        out = out + white * flash[..., None]
        shine = sweep(f, 0.13) * 0
        out = out + white * (shine * np.maximum.reduce([cover * 0.35, letter * 0.5,
                                                         fill(np.minimum(left, right)) * 0.5]))[..., None]
        return out, np.maximum(shown, flash * frame_edge)

    return run


def shifted_facets(scale, cy):
    """facet_shading from supporter_ruby, for a star centred at cy."""
    from make_badges import PIXEL  # noqa: F401
    import make_badges
    angle = np.arctan2(Y - cy, X)
    out = np.zeros(X.shape, np.float32)
    tip_r, valley_r, height = 0.94 * scale, 0.56 * scale, 0.42 * scale
    for i in range(10):
        a0 = -math.pi / 2 + math.pi * i / 5
        a1 = -math.pi / 2 + math.pi * (i + 1) / 5
        r0 = tip_r if i % 2 == 0 else valley_r
        r1 = tip_r if (i + 1) % 2 == 0 else valley_r
        p0 = np.array([math.cos(a0) * r0, math.sin(a0) * r0, 0.0])
        p1 = np.array([math.cos(a1) * r1, math.sin(a1) * r1, 0.0])
        centre = np.array([0.0, 0.0, height])
        normal = np.cross(p0 - centre, p1 - centre)
        normal = normal / np.linalg.norm(normal)
        if normal[2] < 0:
            normal = -normal
        lit = float(np.clip(normal @ supporter_ruby.LIGHT, 0, 1))
        rel = (angle - a0) % TAU
        span = (a1 - a0) % TAU
        out = np.where(rel < span, lit, out)
    return out


def main(output):
    os.makedirs(output, exist_ok=True)
    frames = [mb.to_image(*donor_of_the_month_v2()(i / mb.FRAMES)) for i in range(mb.FRAMES)]
    old = Image.open(os.path.join(os.path.dirname(__file__), "..", "..", "resources",
                                  "solrino-badges", "donor_of_the_month", "4x.webp"))
    olds = []
    for i in range(mb.FRAMES):
        old.seek(i % old.n_frames)
        olds.append(old.convert("RGBA").resize((288, 288), Image.LANCZOS))
    bg = (24, 20, 22, 255)
    sheet = Image.new("RGBA", (2 * 300 + 220, 300), bg)
    sheet.alpha_composite(olds[12].resize((280, 280), Image.LANCZOS), (10, 10))
    sheet.alpha_composite(frames[12].resize((280, 280), Image.LANCZOS), (310, 10))
    for i, src in enumerate((olds[12], frames[12])):
        y = 20 + i * 140
        for size_px, ox in ((18, 0), (36, 26), (72, 70)):
            sheet.alpha_composite(src.resize((size_px, size_px), Image.LANCZOS), (620 + ox, y))
    sheet.save(os.path.join(output, "donor-of-the-month-compare.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (2 * 160 + 30, 170), bg)
        canvas.alpha_composite(olds[i].resize((150, 150), Image.LANCZOS), (10, 10))
        canvas.alpha_composite(frames[i].resize((150, 150), Image.LANCZOS), (180, 10))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, "donor-of-the-month-compare.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

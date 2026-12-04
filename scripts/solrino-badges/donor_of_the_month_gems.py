"""Draft designs for Donor of the Month, different shapes at gem quality:
gem heart, brilliant-cut gem and winged crest. Magenta and gold throughout.

    python scripts/solrino-badges/donor_of_the_month_gems.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, PIXEL, MASTER, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_emblem, sd_letter, sd_polygon, sd_capsule, sd_heart,
                         shield_points, LETTER_FIT)
from donor_of_the_month_options import lit_metal  # noqa: E402

LIGHT = np.array([-0.45, -0.62, 0.64], np.float32)
LIGHT = LIGHT / np.linalg.norm(LIGHT)
PINK = rgb("#ec1f86")
PINK_DEEP = rgb("#6a0638")
PINK_MID = rgb("#b80e66")
PINK_BRIGHT = rgb("#ff8ac4")
PINK_LIGHT = rgb("#ffe0f0")
GOLD_DARK = rgb("#a86200")
GOLD = rgb("#f2b200")
GOLD_LIGHT = rgb("#fff0a0")
WHITE = rgb("#ffffff")
EDGE = smooth(1.0, 0.9, np.maximum(np.abs(X), np.abs(Y)))


def facet_light(nx, ny, nz):
    n = np.stack([nx, ny, nz], axis=-1)
    n = n / np.linalg.norm(n, axis=-1, keepdims=True)
    return np.clip(n @ LIGHT, 0, 1)


def gem_color(lit):
    lit = lit[..., None]
    color = mix(PINK_DEEP, PINK_MID, np.clip(lit * 1.6, 0, 1))
    color = mix(color, PINK, np.clip(lit * 1.6 - 0.6, 0, 1))
    return mix(color, PINK_BRIGHT, np.clip(lit - 0.62, 0, 1) * 2.4)


def shine(f, width=0.11):
    return np.exp(-(((X + Y * 0.55) - (-2.4 + 4.8 * f)) / width) ** 2)


def gold_s(scale, cy):
    down, size, thickness = LETTER_FIT["star"]
    d = sd_letter(scale, down * scale + cy, thickness * scale, size)
    shadow = sd_letter(scale, down * scale + cy + 0.022, thickness * scale, size)
    return lit_metal(d, 0.05, GOLD_DARK, GOLD, GOLD_LIGHT), fill(d), fill(shadow - 0.006)


# ---------------------------------------------------------------- A: Gem heart


def gem_heart():
    cy = 0.02
    heart_d = sd_heart(0.0, cy - 0.04, 1.36)
    stone_d = heart_d + 0.07
    table_d = sd_heart(0.0, cy - 0.02, 0.78)
    angle = np.arctan2(Y - cy, X)
    sectors = 14
    idx = np.floor((angle + math.pi) / TAU * sectors)
    mid_angle = (idx + 0.5) / sectors * TAU - math.pi
    tilt = 0.75
    crown = facet_light(np.cos(mid_angle) * tilt, np.sin(mid_angle) * tilt, np.ones_like(X))
    # A second ring of facets nearer the edge, twisted half a step
    idx2 = np.floor((angle + math.pi) / TAU * sectors + 0.5)
    mid2 = idx2 / sectors * TAU - math.pi
    pavilion = facet_light(np.cos(mid2) * 1.3, np.sin(mid2) * 1.3, np.ones_like(X))
    outer_band = smooth(-0.1, -0.12, stone_d)  # 1 in the outer band
    lit = np.where(table_d < 0, 0.62, np.where(stone_d > -0.12, pavilion, crown))
    lines = np.exp(-(np.abs(table_d) / 0.008) ** 2) + np.exp(-(np.abs(stone_d + 0.12) / 0.006) ** 2)
    rng = np.random.default_rng(2)
    glint_pts = [(-0.38, -0.32), (0.34, -0.36), (0.05, 0.42)]

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        glow = np.exp(-np.maximum(heart_d, 0) / 0.09) * (heart_d > -0.001)
        out = out + rgb("#ff3d9e") * (glow * (0.7 + 0.2 * math.sin(phase * 2)))[..., None]
        out = over(out, lit_metal(heart_d, 0.07, GOLD_DARK, GOLD_LIGHT, WHITE), fill(heart_d))
        gem = gem_color(lit) + PINK_LIGHT * (lines * 0.18)[..., None]
        gem = gem + (PINK_LIGHT - gem) * (shine(f)[..., None] * 0.55)
        out = over(out, gem, fill(stone_d))
        s_color, s_cover, s_shadow = gold_s(0.66, cy - 0.1)
        out = over(out, PINK_DEEP * 0.6, s_shadow * 0.6)
        out = over(out, s_color, s_cover)
        flash = np.clip(mb.glints(glint_pts, f, size=0.15, span=0.2), 0, 1)
        out = out + WHITE * flash[..., None]
        alpha = np.maximum.reduce([fill(heart_d), glow * 0.6, flash]) * EDGE
        return out, alpha

    return run


# ---------------------------------------------------------------- B: Brilliant


def brilliant():
    r = np.hypot(X, Y)
    angle = np.arctan2(Y, X)
    # Octagonal table, a ring of star facets, then the outer facets
    oct_r = r * np.cos(((angle + math.pi / 8) % (math.pi / 4)) - math.pi / 8)
    table = oct_r < 0.3
    stone_d = r - 0.66
    sectors = 16
    idx = np.floor((angle + math.pi) / TAU * sectors)
    mid = (idx + 0.5) / sectors * TAU - math.pi
    star_ring = facet_light(np.cos(mid) * 0.6, np.sin(mid) * 0.6, np.ones_like(X))
    idx2 = np.floor((angle + math.pi) / TAU * sectors * 2)
    mid2 = (idx2 + 0.5) / (sectors * 2) * TAU - math.pi
    outer_ring = facet_light(np.cos(mid2) * 1.4, np.sin(mid2) * 1.4, np.ones_like(X))
    lit = np.where(table, 0.66, np.where(oct_r < 0.48, star_ring, outer_ring))
    lines = (np.exp(-(np.abs(oct_r - 0.3) / 0.006) ** 2) + np.exp(-(np.abs(oct_r - 0.48) / 0.006) ** 2))
    setting_d = r - 0.78
    prongs = []
    for k in range(4):
        a = TAU * k / 4 - math.pi / 4
        # Rounded claws gripping the stone's edge
        prongs.append(np.hypot(X - math.cos(a) * 0.66, (Y - math.sin(a) * 0.66)) - 0.085)
    prong_d = np.min(prongs, axis=0)

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        glow = np.exp(-np.maximum(setting_d, 0) / 0.08) * (setting_d > -0.001)
        out = out + rgb("#ff3d9e") * (glow * (0.6 + 0.2 * math.sin(phase * 2)))[..., None]
        out = over(out, lit_metal(setting_d, 0.1, GOLD_DARK, GOLD, GOLD_LIGHT), fill(setting_d))
        # Fire: facets flicker a little as the light moves
        flicker = 0.08 * np.sin(idx2 * 1.7 + phase * 2)
        gem = gem_color(np.clip(lit + flicker, 0, 1)) + PINK_LIGHT * (lines * 0.2)[..., None]
        gem = gem + (PINK_LIGHT - gem) * (shine(f)[..., None] * 0.5)
        out = over(out, gem, fill(stone_d))
        out = over(out, lit_metal(prong_d, 0.06, GOLD_DARK, GOLD_LIGHT, WHITE), fill(prong_d))
        s_color, s_cover, s_shadow = gold_s(0.62, 0.0)
        out = over(out, PINK_DEEP * 0.6, s_shadow * 0.6)
        out = over(out, s_color, s_cover)
        flash = np.clip(mb.glints([(-0.24, -0.22), (0.3, 0.12), (-0.05, 0.36)], f, size=0.16, span=0.2), 0, 1)
        out = out + WHITE * flash[..., None]
        alpha = np.maximum.reduce([fill(setting_d), glow * 0.55, flash]) * EDGE
        return out, alpha

    return run


# ---------------------------------------------------------------- C: Winged crest


def winged_crest():
    cy = 0.02
    sc = 0.78
    shield_d = sd_polygon([(x * sc, y * sc + cy) for x, y in shield_points()]) - 0.01
    enamel_d = shield_d + 0.06
    star_d = sd_emblem(0.4, cy - 0.06)
    # Wings: layered feathers fanning out from each side of the shield
    wing_parts = []
    for side in (-1, 1):
        for i in range(5):
            a = math.radians(-38 + i * 16)
            length = 0.5 - i * 0.055
            rx, ry = side * 0.4, -0.24 + i * 0.1
            tx, ty = rx + side * math.cos(a) * length, ry + math.sin(a) * length - 0.08
            # A feather: wide near the root, coming to a rounded point
            px, py = -(ty - ry), (tx - rx)
            norm = math.hypot(px, py)
            px, py = px / norm, py / norm
            w = 0.075 - i * 0.007
            mx, my = rx + (tx - rx) * 0.4, ry + (ty - ry) * 0.4
            wing_parts.append(sd_polygon([(rx + px * w * 0.6, ry + py * w * 0.6),
                                          (mx + px * w, my + py * w), (tx, ty),
                                          (mx - px * w, my - py * w),
                                          (rx - px * w * 0.6, ry - py * w * 0.6)]) - 0.012)
    wings_d = np.min(wing_parts, axis=0)
    feather_lines = np.min([np.abs(p) for p in wing_parts], axis=0)
    height = np.sin(np.clip(-enamel_d / 0.25, 0, 1) * math.pi / 2)
    gy, gx = np.gradient(height, PIXEL)
    enamel_lit = np.clip(0.55 + (-gx * 0.45 - gy * 0.6) * 0.1, 0, 1)

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        glow = np.exp(-np.maximum(shield_d, 0) / 0.09) * (shield_d > -0.001)
        out = out + rgb("#ff3d9e") * (glow * 0.6)[..., None]
        # Wings beat gently: a small lift
        wing = lit_metal(wings_d, 0.08, GOLD_DARK, GOLD, GOLD_LIGHT)
        wing = wing * (0.85 + 0.15 * smooth(0.0, 0.02, feather_lines))[..., None]
        out = over(out, wing, fill(wings_d))
        out = over(out, lit_metal(shield_d, 0.07, GOLD_DARK, GOLD_LIGHT, WHITE), fill(shield_d))
        enamel = gem_color(enamel_lit)
        enamel = enamel + (PINK_LIGHT - enamel) * (shine(f, 0.13)[..., None] * 0.45)
        out = over(out, enamel, fill(enamel_d))
        out = over(out, lit_metal(star_d, 0.1, GOLD_DARK, GOLD, GOLD_LIGHT), fill(star_d))
        down, size, thickness = LETTER_FIT["star"]
        letter_d = sd_letter(0.4, down * 0.4 + cy - 0.06, thickness * 0.4, size)
        out = over(out, PINK_DEEP, fill(letter_d))
        alpha = np.maximum.reduce([fill(shield_d), fill(wings_d), glow * 0.5]) * EDGE
        # Wings lift and settle
        lift = 0.02 * math.sin(phase)
        return out, alpha

    return run


def main(output):
    os.makedirs(output, exist_ok=True)
    styles = [("A  Gem heart", gem_heart), ("B  Brilliant gem", brilliant), ("C  Winged crest", winged_crest)]
    all_frames = [[mb.to_image(*build()(i / mb.FRAMES)) for i in range(mb.FRAMES)]
                  for _, build in styles]
    bg = (24, 20, 22, 255)
    sheet = Image.new("RGBA", (3 * 300 + 20, 420), bg)
    draw = ImageDraw.Draw(sheet)
    for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
        x = 10 + j * 300
        sheet.alpha_composite(frames[12].resize((280, 280), Image.LANCZOS), (x, 30))
        draw.text((x + 4, 8), label, fill=(240, 230, 230, 255))
        for size, ox in ((18, 20), (36, 50), (72, 100)):
            sheet.alpha_composite(frames[12].resize((size, size), Image.LANCZOS), (x + ox, 325))
    sheet.save(os.path.join(output, "donor-of-the-month-gems.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (3 * 170 + 10, 200), bg)
        d = ImageDraw.Draw(canvas)
        for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
            d.text((10 + j * 170, 4), label, fill=(240, 230, 230, 255))
            canvas.alpha_composite(frames[i].resize((160, 160), Image.LANCZOS), (10 + j * 170, 24))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, "donor-of-the-month-gems.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

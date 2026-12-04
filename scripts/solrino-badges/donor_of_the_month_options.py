"""Draft designs for the Donor of the Month badge, to pick from: medal,
rosette and trophy. All keep its magenta and gold.

    python scripts/solrino-badges/donor_of_the_month_options.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, PIXEL, MASTER, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_emblem, sd_letter, sd_polygon, sd_capsule, chrome, xx, yy,
                         LETTER_FIT)

PINK = rgb("#ec1f86")
PINK_LIGHT = rgb("#ffd9ec")
PINK_DARK = rgb("#54002e")
GOLD_DARK = rgb("#b56f00")
GOLD = rgb("#f5b800")
GOLD_LIGHT = rgb("#fff0a0")
CREAM = rgb("#fffbe8")
EDGE = smooth(1.0, 0.9, np.maximum(np.abs(X), np.abs(Y)))


def lit_metal(d, width, dark, mid, light):
    """A rounded shape lit from the top left."""
    height = np.sin(np.clip(-d / width, 0, 1) * math.pi / 2)
    gy, gx = np.gradient(height, PIXEL)
    lit = np.clip(0.55 + (-gx * 0.45 - gy * 0.6) * width * 0.6, 0, 1)
    out = mix(dark, mid, lit[..., None])
    return out + (light - out) * (smooth(0.62, 0.92, lit)[..., None] * 0.8)


def star_with_s(scale, cy, phase):
    """A magenta chrome star with a gold S on it: colour, coverage."""
    outer = sd_emblem(scale, cy)
    down, size, thickness = LETTER_FIT["star"]
    letter_d = sd_letter(scale, down * scale + cy, thickness * scale, size)
    color = chrome(outer, PINK, PINK_LIGHT, PINK_DARK, phase)
    rim = smooth(-0.05, -0.015, outer) * (outer < 0)
    color = color + (GOLD_LIGHT - color) * (rim[..., None] * 0.8)
    s_color = lit_metal(letter_d, 0.04, GOLD_DARK, GOLD, GOLD_LIGHT)
    color = over(color, s_color, fill(letter_d))
    return color, fill(outer), outer


def sweep(f, width=0.14):
    return np.exp(-(((X + Y * 0.55) - (-2.3 + 4.6 * f)) / width) ** 2)


def remap(out, alpha, angle, pivot):
    """Turns a finished frame about a point (for swinging)."""
    c, s = math.cos(angle), math.sin(angle)
    px, py = pivot
    sx = c * (X - px) + s * (Y - py) + px
    sy = -s * (X - px) + c * (Y - py) + py
    ix = np.clip(np.rint((sx + 1) / 2 * MASTER - 0.5), 0, MASTER - 1).astype(np.int32)
    iy = np.clip(np.rint((sy + 1) / 2 * MASTER - 0.5), 0, MASTER - 1).astype(np.int32)
    return out[iy, ix], alpha[iy, ix]


# ---------------------------------------------------------------- A: Medal


def medal():
    cy = 0.28
    disc_d = np.hypot(X, Y - cy) - 0.5
    inner_d = np.hypot(X, Y - cy) - 0.4
    # Neck ribbon: two straps meeting behind the medal
    left = sd_polygon([(-0.62, -0.98), (-0.34, -0.98), (0.06, cy - 0.2), (-0.16, cy - 0.12)])
    right = sd_polygon([(0.62, -0.98), (0.34, -0.98), (-0.06, cy - 0.2), (0.16, cy - 0.12)])
    stripe_l = np.abs(sd_polygon([(-0.52, -0.98), (-0.44, -0.98), (-0.04, cy - 0.16), (-0.08, cy - 0.15)])) < 0.0
    ring = lit_metal(disc_d, 0.08, GOLD_DARK, GOLD, GOLD_LIGHT)
    face = lit_metal(inner_d, 0.2, rgb("#c98a00"), rgb("#ffd34a"), GOLD_LIGHT)
    # Fine sunray lines on the medal face
    angle = np.arctan2(Y - cy, X)
    rays = smooth(0.85, 1.0, 0.5 + 0.5 * np.cos(angle * 36))
    face = face * (1 - rays[..., None] * 0.12)

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        strap = mix(PINK_DARK, PINK, smooth(-0.9, 0.0, Y)[..., None])
        strap_l = strap * (0.85 + 0.15 * smooth(-0.4, 0.2, -X)[..., None])
        out = over(out, strap_l, fill(left))
        out = over(out, strap * 0.8, fill(right))
        # Gold stripe down each strap
        for poly in ([(-0.5, -0.98), (-0.45, -0.98), (-0.03, cy - 0.17), (-0.07, cy - 0.15)],
                     [(0.5, -0.98), (0.45, -0.98), (0.03, cy - 0.17), (0.07, cy - 0.15)]):
            out = over(out, GOLD_LIGHT * 0.9, fill(sd_polygon(poly)))
        out = over(out, ring, fill(disc_d))
        out = over(out, face, fill(inner_d))
        star, star_cover, _ = star_with_s(0.4, cy, phase)
        out = over(out, star, star_cover)
        out = out + CREAM * (sweep(f) * fill(disc_d) * 0.5)[..., None]
        glow = np.exp(-np.maximum(disc_d, 0) / 0.08) * (disc_d > -0.001)
        out = out + GOLD * (glow * 0.4)[..., None]
        alpha = np.maximum.reduce([fill(disc_d), fill(left), fill(right), glow * 0.5]) * EDGE
        # Swings gently from the top
        return remap(out, alpha, 0.07 * math.sin(phase), (0.0, -1.0))

    return run


# ---------------------------------------------------------------- B: Rosette


def rosette():
    cy = -0.16
    r = np.hypot(X, Y - cy)
    angle = np.arctan2(Y - cy, X)
    pleat_outer = r - (0.66 + 0.06 * np.cos(angle * 22))
    pleat_inner = r - (0.5 + 0.035 * np.cos(angle * 22 + math.pi))
    center_d = r - 0.44
    left = sd_polygon([(-0.12, 0.2), (-0.44, 0.2), (-0.56, 0.95), (-0.36, 0.8), (-0.2, 0.95)]) - 0.012
    right = sd_polygon([(0.12, 0.2), (0.2, 0.95), (0.36, 0.8), (0.56, 0.95), (0.44, 0.2)]) - 0.012
    fold = 0.5 + 0.5 * np.cos(angle * 22)

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        tails = mix(PINK_DARK, PINK, smooth(0.2, 0.9, Y)[..., None])
        tails = tails + (PINK_LIGHT - tails) * (sweep(f)[..., None] * 0.4)
        out = over(out, tails, fill(left))
        out = over(out, tails * 0.85, fill(right))
        # Two rings of pleated ribbon, each fold lit on one side
        outer_ring = mix(PINK_DARK, PINK, fold[..., None])
        outer_ring = outer_ring + (PINK_LIGHT - outer_ring) * (smooth(0.8, 1.0, fold)[..., None] * 0.4)
        out = over(out, outer_ring, fill(pleat_outer))
        inner_ring = mix(GOLD_DARK, GOLD_LIGHT, (1 - fold)[..., None])
        out = over(out, inner_ring, fill(pleat_inner))
        center = lit_metal(center_d, 0.15, rgb("#2a0016"), rgb("#5a0a34"), rgb("#8a1a54"))
        out = over(out, center, fill(center_d))
        star, star_cover, outer = star_with_s(0.4, cy, phase)
        out = over(out, star, star_cover)
        glow = np.exp(-np.maximum(pleat_outer, 0) / 0.07) * (pleat_outer > -0.001)
        pulse = 0.7 + 0.3 * math.sin(phase * 2)
        out = out + rgb("#ff3d9e") * (glow * pulse * 0.5)[..., None]
        alpha = np.maximum.reduce([fill(pleat_outer), fill(left), fill(right), glow * 0.5]) * EDGE
        return out, alpha

    return run


# ---------------------------------------------------------------- C: Trophy


def trophy():
    # Bowl: wide at the top, rounding in to the stem
    bowl_pts = [(-0.52, -0.62), (0.52, -0.62)]
    for i in range(1, 16):
        t = i / 16
        a = t * math.pi
        bowl_pts.append((0.52 * math.cos(a * 0.5) * (1 - 0.15 * t), -0.62 + 0.62 * math.sin(a * 0.5) + 0.0))
    bowl_right = [(0.52, -0.62)] + [(0.52 - 0.4 * (i / 12) ** 1.6, -0.62 + 0.64 * math.sin(i / 12 * math.pi / 2)) for i in range(1, 13)]
    bowl = [(-0.52, -0.62)] + [(x, y) for x, y in bowl_right] + [(-x, y) for x, y in reversed(bowl_right[1:])]
    bowl_d = sd_polygon(bowl) - 0.01
    rim_d = sd_capsule((-0.54, -0.62), (0.54, -0.62), 0.045)
    stem_d = np.minimum(sd_polygon([(-0.08, 0.0), (0.08, 0.0), (0.06, 0.38), (-0.06, 0.38)]),
                        sd_capsule((-0.1, 0.06), (0.1, 0.06), 0.035))
    base_d = np.minimum(sd_polygon([(-0.3, 0.42), (0.3, 0.42), (0.36, 0.62), (-0.36, 0.62)]) - 0.02,
                        sd_capsule((-0.42, 0.7), (0.42, 0.7), 0.06))
    # Handles: half rings on each side
    handles = []
    for side in (-1, 1):
        cx = side * 0.55
        ring = np.abs(np.hypot(X - cx, Y + 0.38) - 0.17) - 0.04
        ring = np.maximum(ring, -(side * (X - cx)))
        handles.append(ring)
    handle_d = np.minimum(*handles)
    cup_d = np.minimum.reduce([bowl_d, rim_d, stem_d, base_d, handle_d])
    metal = lit_metal(cup_d, 0.12, GOLD_DARK, GOLD, GOLD_LIGHT)
    glints = [(-0.38, -0.5), (0.42, 0.62), (0.0, -0.64)]

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        glow = np.exp(-np.maximum(cup_d, 0) / 0.08) * (cup_d > -0.001)
        out = out + GOLD * (glow * 0.5)[..., None]
        body = metal + (CREAM - metal) * (sweep(f, 0.12)[..., None] * 0.6)
        out = over(out, body, fill(cup_d))
        star, star_cover, _ = star_with_s(0.36, -0.36, phase)
        out = over(out, star, star_cover)
        out = out + CREAM * np.clip(mb.glints(glints, f, size=0.16, span=0.22), 0, 1)[..., None]
        alpha = np.maximum(fill(cup_d), glow * 0.5) * EDGE
        alpha = np.maximum(alpha, np.clip(mb.glints(glints, f, size=0.16, span=0.22), 0, 1) * EDGE)
        return out, alpha

    return run


# ---------------------------------------------------------------- Simpler ones


def clean_star(scale, cy, f):
    """The magenta star, gold edge and gold S, with soft even shading."""
    outer = sd_emblem(scale, cy)
    down, size, thickness = LETTER_FIT["star"]
    letter_d = sd_letter(scale, down * scale + cy, thickness * scale, size)
    body = lit_metal(outer, 0.22, rgb("#9a0a52"), PINK, rgb("#ff7ab8"))
    edge = smooth(-0.045, -0.02, outer) * (outer < 0)
    body = over(body, lit_metal(outer, 0.05, GOLD_DARK, GOLD, GOLD_LIGHT), edge)
    body = over(body, lit_metal(letter_d, 0.04, GOLD_DARK, GOLD, GOLD_LIGHT), fill(letter_d))
    body = body + (CREAM - body) * (sweep(f, 0.16)[..., None] * 0.35)
    return body, fill(outer), outer


def simple_ribbon():
    cy = -0.12
    left = sd_polygon([(-0.12, 0.22), (-0.4, 0.22), (-0.48, 0.9), (-0.33, 0.78), (-0.18, 0.9)]) - 0.012
    right = sd_polygon([(0.12, 0.22), (0.18, 0.9), (0.33, 0.78), (0.48, 0.9), (0.4, 0.22)]) - 0.012

    def run(f):
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        tails = lit_metal(np.minimum(left, right), 0.12, GOLD_DARK, GOLD, GOLD_LIGHT)
        tails = tails * (0.7 + 0.3 * smooth(0.2, 0.6, Y))[..., None]
        out = over(out, tails, fill(np.minimum(left, right)))
        star, cover, outer = clean_star(0.78, cy, f)
        out = over(out, star, cover)
        alpha = np.maximum(cover, fill(np.minimum(left, right))) * EDGE
        return out, alpha

    return run


def simple_ring():
    ring_d = np.abs(np.hypot(X, Y) - 0.86) - 0.055

    def run(f):
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        ring = lit_metal(ring_d, 0.05, GOLD_DARK, GOLD, GOLD_LIGHT)
        ring = ring + (CREAM - ring) * (sweep(f, 0.16)[..., None] * 0.4)
        out = over(out, ring, fill(ring_d))
        star, cover, outer = clean_star(0.74, 0.0, f)
        out = over(out, star, cover)
        alpha = np.maximum(cover, fill(ring_d)) * EDGE
        return out, alpha

    return run


def simple_banner():
    cy = -0.1
    # A gentle arc of ribbon across the bottom of the star
    top = 0.38 + 0.12 * (X / 0.9) ** 2
    band_d = np.maximum(np.abs(Y - top - 0.1) - 0.1, np.abs(X) - 0.82)
    ends = []
    for side in (-1, 1):
        ends.append(sd_polygon([(side * 0.74, 0.5), (side * 0.98, 0.52), (side * 0.9, 0.66),
                                (side * 0.98, 0.8), (side * 0.74, 0.76)]))
    banner_d = np.minimum(band_d, np.minimum(*ends))

    def run(f):
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        star, cover, outer = clean_star(0.8, cy, f)
        out = over(out, star, cover)
        for e in ends:
            out = over(out, lit_metal(e, 0.08, GOLD_DARK, GOLD, GOLD_LIGHT) * 0.75, fill(e))
        band = lit_metal(band_d, 0.1, GOLD_DARK, GOLD, GOLD_LIGHT)
        band = band + (CREAM - band) * (sweep(f, 0.16)[..., None] * 0.35)
        out = over(out, band, fill(band_d))
        alpha = np.maximum(cover, fill(banner_d)) * EDGE
        return out, alpha

    return run


# ---------------------------------------------------------------- "Month" ideas


def sd_box(cx, cy, hw, hh, radius):
    qx = np.abs(X - cx) - hw + radius
    qy = np.abs(Y - cy) - hh + radius
    return (np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) +
            np.minimum(np.maximum(qx, qy), 0) - radius)


def gold_star_s(scale, cy, f):
    """A gold star with a magenta S."""
    outer = sd_emblem(scale, cy)
    down, size, thickness = LETTER_FIT["star"]
    letter_d = sd_letter(scale, down * scale + cy, thickness * scale, size)
    body = lit_metal(outer, 0.2, GOLD_DARK, GOLD, GOLD_LIGHT)
    body = over(body, lit_metal(letter_d, 0.04, rgb("#7a0040"), PINK, rgb("#ff8cc4")), fill(letter_d))
    body = body + (CREAM - body) * (sweep(f, 0.16)[..., None] * 0.4)
    return body, fill(outer)


def calendar():
    page_d = sd_box(0.0, 0.1, 0.76, 0.78, 0.12)
    header_d = np.maximum(page_d, Y - (-0.32))
    rings = [sd_capsule((x, -0.86), (x, -0.56), 0.055) for x in (-0.38, 0.38)]
    ring_d = np.minimum(*rings)
    holes = np.minimum(np.hypot(X + 0.38, Y + 0.5) - 0.05, np.hypot(X - 0.38, Y + 0.5) - 0.05)

    def run(f):
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        paper = lit_metal(page_d, 0.3, rgb("#d8c8d0"), rgb("#fff4f8"), rgb("#ffffff"))
        out = over(out, paper, fill(page_d))
        header = lit_metal(page_d, 0.3, rgb("#8a0a4c"), PINK, rgb("#ff7ab8"))
        out = over(out, header, fill(header_d))
        out = over(out, rgb("#3a0020"), fill(holes) * fill(header_d))
        out = over(out, lit_metal(ring_d, 0.05, GOLD_DARK, GOLD, GOLD_LIGHT), fill(ring_d))
        star, cover = gold_star_s(0.5, 0.2, f)
        out = over(out, star, cover)
        alpha = np.maximum(fill(page_d), fill(ring_d)) * EDGE
        return out, alpha

    return run


def crescent():
    moon_d = np.maximum(np.hypot(X + 0.1, Y) - 0.86, -(np.hypot(X - 0.22, Y - 0.08) - 0.74))

    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        glow = np.exp(-np.maximum(moon_d, 0) / 0.1) * (moon_d > -0.001)
        out = out + GOLD * (glow * (0.3 + 0.1 * math.sin(phase)))[..., None]
        moon = lit_metal(moon_d, 0.12, GOLD_DARK, GOLD, GOLD_LIGHT)
        moon = moon + (CREAM - moon) * (sweep(f, 0.16)[..., None] * 0.35)
        out = over(out, moon, fill(moon_d))
        star, cover, _ = clean_star(0.56, 0.06, f)
        # The star bobs a little in the moon's curve
        out = over(out, star, cover)
        alpha = np.maximum.reduce([fill(moon_d), cover, glow * 0.4]) * EDGE
        return out, alpha

    return run


def moon_orbit():
    def run(f):
        phase = TAU * f
        out = np.zeros((MASTER, MASTER, 3), np.float32)
        star, cover, outer = clean_star(0.66, 0.02, f)
        a = phase - math.pi / 2
        mx, my = 0.78 * math.cos(a), 0.34 * math.sin(a) + 0.05
        moon_d = np.hypot(X - mx, Y - my) - 0.17
        # The moon's lit side changes as it goes round: a shadow disc slides across
        shadow_d = np.hypot(X - mx - 0.2 * math.cos(phase), Y - my) - 0.17
        moon = lit_metal(moon_d, 0.08, GOLD_DARK, GOLD, GOLD_LIGHT)
        moon = mix(moon, moon * 0.45, fill(shadow_d)[..., None])
        behind = math.sin(a) < 0
        if behind:
            out = over(out, moon, fill(moon_d))
            out = over(out, star, cover)
        else:
            out = over(out, star, cover)
            out = over(out, moon, fill(moon_d))
        path = np.exp(-((np.hypot(X / 0.78, (Y - 0.05) / 0.34) - 1) / 0.02) ** 2) * 0.55
        out = out + GOLD_LIGHT * (path * (1 - cover))[..., None]
        alpha = np.maximum.reduce([cover, fill(moon_d), path]) * EDGE
        return out, alpha

    return run


def main(output):
    os.makedirs(output, exist_ok=True)
    month = len(sys.argv) > 2 and sys.argv[2] == "month"
    simple = len(sys.argv) > 2 and sys.argv[2] == "simple"
    styles = ([("A  Clean ribbon", simple_ribbon), ("B  Ring", simple_ring), ("C  Banner", simple_banner)]
              if simple else [("A  Medal", medal), ("B  Rosette", rosette), ("C  Trophy", trophy)])
    if month:
        styles = [("A  Calendar", calendar), ("B  Crescent moon", crescent), ("C  Moon orbit", moon_orbit)]
    tag = "-month" if month else ("-simple" if simple else "")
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
    sheet.save(os.path.join(output, f"donor-of-the-month-options{tag}.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (3 * 170 + 10, 200), bg)
        d = ImageDraw.Draw(canvas)
        for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
            d.text((10 + j * 170, 4), label, fill=(240, 230, 230, 255))
            canvas.alpha_composite(frames[i].resize((160, 160), Image.LANCZOS), (10 + j * 170, 24))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, f"donor-of-the-month-options{tag}.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

"""Draft redesign of the basic (red) Supporter badge: a faceted ruby star.

Same frame, star and S as the other supporter tiers, so it still reads as the
first step of the set, but with real depth: the star is cut into ten lit facets
like a gem, the frame is a rounded, polished rim, a soft red glow sits behind
the star, a shine sweeps across now and then, and a glint flashes on a tip.

    python scripts/solrino-badges/supporter_ruby.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, PIXEL, rgb, mix, smooth, fill, over,  # noqa: E402
                         backing, sd_cut_corners, sd_emblem, sd_letter,
                         LETTER_FIT, STAR_DOWN, PLATE_FILL, glints)

LIGHT = np.array([-0.45, -0.62, 0.64], np.float32)
LIGHT = LIGHT / np.linalg.norm(LIGHT)


def facet_shading(scale):
    """How brightly each of the star's ten facets catches the light (0..1)."""
    angle = np.arctan2(Y - STAR_DOWN * scale, X)
    out = np.zeros(X.shape, np.float32)
    tip_r, valley_r, height = 0.94 * scale, 0.56 * scale, 0.42 * scale
    for i in range(10):
        a0 = -math.pi / 2 + math.pi * i / 5
        a1 = -math.pi / 2 + math.pi * (i + 1) / 5
        p0 = np.array([math.cos(a0) * (tip_r if i % 2 == 0 else valley_r),
                       math.sin(a0) * (tip_r if i % 2 == 0 else valley_r), 0.0])
        p1 = np.array([math.cos(a1) * (tip_r if (i + 1) % 2 == 0 else valley_r),
                       math.sin(a1) * (tip_r if (i + 1) % 2 == 0 else valley_r), 0.0])
        centre = np.array([0.0, 0.0, height])
        normal = np.cross(p0 - centre, p1 - centre)
        normal = normal / np.linalg.norm(normal)
        if normal[2] < 0:
            normal = -normal
        lit = float(np.clip(normal @ LIGHT, 0, 1))
        # Pixels whose angle falls between this facet's two edges
        rel = (angle - a0) % TAU
        span = (a1 - a0) % TAU
        out = np.where(rel < span, lit, out)
    return out


def ring_light(d, width):
    """Lighting on a rounded tube whose cross-section is the band d < 0."""
    height = np.sin(np.clip(-d / width, 0, 1) * math.pi / 2)
    gy, gx = np.gradient(height, PIXEL)
    n = np.dstack([-gx * width, -gy * width, np.ones_like(gx)])
    n = n / np.linalg.norm(n, axis=2, keepdims=True)
    diffuse = np.clip(n @ LIGHT, 0, 1)
    spec = np.clip(n @ (LIGHT + np.array([0, 0, 1], np.float32)) /
                   np.linalg.norm(LIGHT + np.array([0, 0, 1], np.float32)), 0, 1) ** 24
    return diffuse, spec


def supporter_ruby(style="crystal"):
    scale = 0.84
    star_d = sd_emblem(scale, 0.0)
    down, size, thickness = LETTER_FIT["star"]
    letter_d = sd_letter(scale, down * scale, thickness * scale, size)
    star = fill(np.maximum(star_d, -letter_d))
    # A thin bright bevel around the edge of the star and inside the S cut
    body = np.maximum(star_d, -letter_d)
    bevel = smooth(-0.05, -0.012, body) * (body < 0)

    outer = sd_cut_corners(0.97, 0.3, 0.05)
    ring_d = np.maximum(outer, -(outer + 0.14))
    ring = fill(ring_d)
    ring_diffuse, ring_spec = ring_light(ring_d, 0.07)

    facets = facet_shading(scale)[..., None]
    # Deeper towards the tips, brighter towards the middle, like light inside a gem
    depth = smooth(0.0, 0.7, np.hypot(X, Y - STAR_DOWN * scale))[..., None]

    deep = rgb("#4a0010")
    ruby = rgb("#d0102c")
    bright = rgb("#ff5a64")
    blush = rgb("#ffd6d2")
    tint = rgb("#e0162f")

    glow_behind = np.exp(-np.maximum(star_d, 0) / 0.16) * (star_d > -0.001)

    tips = [(math.cos(-math.pi / 2 + TAU * k / 5) * 0.94 * scale,
             math.sin(-math.pi / 2 + TAU * k / 5) * 0.94 * scale + STAR_DOWN * scale)
            for k in (0, 2, 4)]

    # Background: deep red in the middle fading to near black at the edges
    r = np.hypot(X, Y - STAR_DOWN * scale)
    angle = np.arctan2(Y - STAR_DOWN * scale, X)
    vignette = np.exp(-(r / 0.62) ** 2)[..., None]
    base_bg = mix(rgb("#0a0204"), rgb("#3a0610"), vignette)
    rng = np.random.default_rng(7)
    # Embers: x position, starting height, size, wobble offset
    embers = [(rng.uniform(-0.75, 0.75), rng.uniform(0, 1), rng.uniform(0.018, 0.034),
               rng.uniform(0, TAU)) for _ in range(14)]

    def background(f):
        phase = TAU * f
        out = base_bg.copy()
        # Soft light rays turning slowly behind the star (one full turn of the
        # 10-ray pattern is a tenth of a circle, so it loops cleanly)
        rays = 0.5 + 0.5 * np.cos(10 * angle - phase)
        rays = smooth(0.55, 1.0, rays) * np.exp(-(r / 0.85) ** 2) * smooth(0.12, 0.35, r)
        out = out + rgb("#ff2a3e") * (rays * 0.22)[..., None]
        # Embers drifting upwards, fading in and out
        for x0, y0, size, wob in embers:
            t = (y0 + f) % 1.0
            ey = 0.95 - 1.9 * t
            ex = x0 + 0.05 * math.sin(phase + wob)
            fade = math.sin(math.pi * t) ** 1.5
            glow = np.exp(-((X - ex) ** 2 + (Y - ey) ** 2) / (size ** 2))
            out = out + rgb("#ff8a66") * (glow * 1.3 * fade)[..., None]
        return out

    def run(f):
        phase = TAU * f
        out = BACKGROUNDS[style](f) if style in BACKGROUNDS else background(f)
        # Soft red light spilling from behind the star, breathing slowly
        breathe = 0.75 + 0.25 * math.sin(phase)
        out = out + tint * (glow_behind * 0.55 * breathe)[..., None]

        # Frame: polished crimson tube
        frame_color = mix(rgb("#8a0a1e"), rgb("#f0283c"), ring_diffuse[..., None] ** 0.7)
        frame_color = frame_color + (blush - frame_color) * (ring_spec[..., None] * 0.9)
        out = over(out, frame_color, ring)

        # The S is cut out of the star: keep it dark so it stays easy to read
        out = over(out, rgb("#12020a"), fill(star_d))

        # Star: ten facets, each its own shade of ruby
        star_color = mix(rgb("#a00c24"), ruby, np.clip(facets * 1.5, 0, 1))
        star_color = mix(star_color, bright, np.clip(facets - 0.45, 0, 1) * 1.8)
        star_color = star_color * (1.12 - 0.18 * depth)
        star_color = star_color + (blush - star_color) * (bevel[..., None] * 0.7)
        # A shine sweeping across the gem, once per loop
        sweep = np.exp(-(((X + Y * 0.55) - (-2.4 + 4.8 * ((f * 1.0) % 1.0))) / 0.11) ** 2)
        star_color = star_color + (blush - star_color) * (sweep[..., None] * 0.6)
        out = over(out, star_color, star)

        # A glint flashing on a tip now and then
        flash = glints(tips, f, size=0.16, span=0.18)
        out = out + blush * np.clip(flash, 0, 1)[..., None]
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- Backgrounds

_R = np.hypot(X, Y)
_EDGE_DARK = np.exp(-(_R / 0.75) ** 2)[..., None]


def _crystal():
    """Dark red low-poly gem facets that catch a slowly turning light."""
    rng = np.random.default_rng(11)
    points = rng.uniform(-1.1, 1.1, size=(26, 2)).astype(np.float32)
    d = np.stack([(X - px) ** 2 + (Y - py) ** 2 for px, py in points])
    order = np.argsort(d, axis=0)
    nearest = order[0]
    d_sorted = np.take_along_axis(d, order[:2], axis=0)
    edge = np.exp(-((np.sqrt(d_sorted[1]) - np.sqrt(d_sorted[0])) / 0.018) ** 2)
    # Each facet tilts a random way
    tilts = rng.uniform(0, TAU, size=len(points))
    slopes = rng.uniform(0.3, 1.0, size=len(points))
    tilt = tilts[nearest]
    slope = slopes[nearest]
    dark, mid, light = rgb("#0c0206"), rgb("#3c0812"), rgb("#8c1426")

    def bg(f):
        light_angle = TAU * f
        lit = 0.5 + 0.5 * np.cos(tilt - light_angle) * slope
        lit = lit[..., None]
        out = mix(dark, mid, lit)
        out = mix(out, light, smooth(0.75, 1.0, lit) * 0.8)
        out = out * (0.45 + 0.75 * _EDGE_DARK)
        out = out + rgb("#ff3a4c") * (edge * 0.12)[..., None]
        return out

    return bg


def _silk():
    """Dark red satin with soft folds rippling through it."""
    dark, mid, sheen = rgb("#0e0207"), rgb("#4a0a18"), rgb("#c0283c")

    def bg(f):
        phase = TAU * f
        h = (np.sin(X * 2.2 + Y * 1.1 + phase) * 0.55 +
             np.sin(X * -1.3 + Y * 2.6 + phase + 1.7) * 0.35 +
             np.sin((X + Y) * 3.7 - phase * 2) * 0.12)
        gy, gx = np.gradient(h, PIXEL)
        facing = np.clip(0.5 + (gx * -0.45 + gy * -0.6) * 0.32, 0, 1)
        bands = smooth(0.62, 0.95, facing)[..., None]
        out = mix(dark, mid, facing[..., None])
        out = out + (sheen - out) * bands * 0.8
        return out * (0.55 + 0.6 * _EDGE_DARK)

    return bg


def _hex():
    """A fine honeycomb with a glow pulsing outward from the star."""
    size = 0.11
    # Distance to the nearest hex edge, from axial hex coordinates
    qx = X / (size * math.sqrt(3))
    qy = Y / (size * 1.5)
    # Two offset rectangular grids; pick the nearer centre
    ax = np.round(qx)
    ay = np.round(qy / 2) * 2
    bx = np.round(qx - 0.5) + 0.5
    by = np.round((qy - 1) / 2) * 2 + 1
    da = (qx - ax) ** 2 * 3 + (qy - ay) ** 2 * 2.25
    db = (qx - bx) ** 2 * 3 + (qy - by) ** 2 * 2.25
    cx = np.where(da < db, ax, bx) * size * math.sqrt(3)
    cy = np.where(da < db, ay, by) * size * 1.5
    lx, ly = np.abs(X - cx), np.abs(Y - cy)
    hex_d = np.maximum(lx * 0.866 + ly * 0.5, ly) - size * 0.866
    line = np.exp(-(hex_d / 0.012) ** 2)
    cell_r = np.hypot(cx, cy)
    dark, cell = rgb("#0b0205"), rgb("#2a0610")

    def bg(f):
        out = mix(dark, cell, _EDGE_DARK) + np.zeros((1, 1, 3), np.float32)
        pulse = np.zeros(X.shape, np.float32)
        for k in (0.0, 0.5):
            front = ((f + k) % 1.0) * 1.6
            pulse = pulse + np.exp(-((cell_r - front) / 0.12) ** 2) * (1 - (f + k) % 1.0)
        out = out + rgb("#ff2a3e") * (line * (0.18 + 0.7 * pulse))[..., None]
        out = out + rgb("#ff2a3e") * (pulse * 0.08)[..., None]
        return out

    return bg


BACKGROUNDS = {}


def _build_backgrounds():
    BACKGROUNDS.update({"crystal": _crystal(), "silk": _silk(), "hex": _hex()})


def options(output):
    """A sheet of the background options, labelled A, B, C."""
    from PIL import ImageDraw
    _build_backgrounds()
    os.makedirs(output, exist_ok=True)
    styles = [("A  Crystal", "crystal"), ("B  Silk", "silk"), ("C  Hex grid", "hex")]
    all_frames = [[mb.to_image(*supporter_ruby(style)(i / mb.FRAMES)) for i in range(mb.FRAMES)]
                  for _, style in styles]
    bg = (24, 20, 22, 255)
    sheet = Image.new("RGBA", (3 * 300 + 20, 420), bg)
    draw = ImageDraw.Draw(sheet)
    for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
        x = 10 + j * 300
        sheet.alpha_composite(frames[12].resize((280, 280), Image.LANCZOS), (x, 30))
        draw.text((x + 4, 8), label, fill=(240, 230, 230, 255))
        for size, ox in ((18, 20), (36, 50), (72, 100)):
            sheet.alpha_composite(frames[12].resize((size, size), Image.LANCZOS), (x + ox, 325))
    sheet.save(os.path.join(output, "supporter-backgrounds.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (3 * 170 + 10, 200), bg)
        d = ImageDraw.Draw(canvas)
        for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
            d.text((10 + j * 170, 4), label, fill=(240, 230, 230, 255))
            canvas.alpha_composite(frames[i].resize((160, 160), Image.LANCZOS), (10 + j * 170, 24))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, "supporter-backgrounds.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


def main(output):
    os.makedirs(output, exist_ok=True)
    frames = [mb.to_image(*supporter_ruby()(i / mb.FRAMES)) for i in range(mb.FRAMES)]
    old = Image.open(os.path.join(os.path.dirname(__file__), "..", "..",
                                  "resources", "solrino-badges", "supporter", "4x.webp"))
    olds = []
    for i in range(mb.FRAMES):
        old.seek(i % old.n_frames)
        olds.append(old.convert("RGBA").resize((288, 288), Image.LANCZOS))

    bg = (24, 20, 22, 255)
    # Still sheet: old vs new at big size, then real chat sizes
    sheet = Image.new("RGBA", (2 * 300 + 220, 300), bg)
    sheet.alpha_composite(olds[12].resize((280, 280), Image.LANCZOS), (10, 10))
    sheet.alpha_composite(frames[12].resize((280, 280), Image.LANCZOS), (310, 10))
    x = 620
    for i, src in enumerate((olds[12], frames[12])):
        y = 20 + i * 140
        for size, ox in ((18, 0), (36, 26), (72, 70)):
            sheet.alpha_composite(src.resize((size, size), Image.LANCZOS), (x + ox, y))
    sheet.save(os.path.join(output, "supporter-compare.png"))

    # Moving old vs new
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (2 * 160 + 30, 170), bg)
        canvas.alpha_composite(olds[i].resize((150, 150), Image.LANCZOS), (10, 10))
        canvas.alpha_composite(frames[i].resize((150, 150), Image.LANCZOS), (180, 10))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, "supporter-compare.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[2] == "options":
        options(sys.argv[1])
    else:
        _build_backgrounds()
        main(sys.argv[1])

"""Draft designs for the Supporter++ (gold) badge, to pick from: molten gold,
engraved gold and sunburst. Same frame shape, star and S as the rest of the
supporter set.

    python scripts/solrino-badges/supporter_plus_plus_options.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, PIXEL, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_capsule, STAR_DOWN, PLATE_FILL, caustics)
from supporter_plus_options import (STAR_D, LETTER_D, BODY_D, STAR, RING,  # noqa: E402
                                    RING_DIFFUSE, RING_SPEC, MIDDLE, SCALE)

GOLD_DARK = rgb("#7a4a00")
GOLD = rgb("#f0a800")
GOLD_LIGHT = rgb("#ffe27a")
CREAM = rgb("#fff8dc")
R = np.hypot(X, Y - STAR_DOWN * SCALE)
ANGLE = np.arctan2(Y - STAR_DOWN * SCALE, X)
RIM = smooth(-0.05, -0.01, BODY_D) * (BODY_D < 0)
HEIGHT = np.sin(np.clip(-BODY_D / 0.14, 0, 1) * math.pi / 2)
GY, GX = np.gradient(HEIGHT, PIXEL)


def gold_frame(out):
    color = mix(rgb("#6a3c00"), rgb("#ffc93a"), RING_DIFFUSE[..., None] ** 0.7)
    color = color + (CREAM - color) * (RING_SPEC[..., None] * 0.95)
    return over(out, color, RING)


def dark_s(out):
    return over(out, rgb("#0c0700"), fill(STAR_D))


# ---------------------------------------------------------------- A: Molten


def molten():
    rng = np.random.default_rng(4)
    points = rng.uniform(-1.1, 1.1, size=(18, 2)).astype(np.float32)
    d = np.sort(np.stack([np.hypot(X - px, Y - py) for px, py in points]), axis=0)
    cracks = np.exp(-((d[1] - d[0]) / 0.02) ** 2)

    def run(f):
        phase = TAU * f
        out = mix(rgb("#080301"), rgb("#2a1202"), MIDDLE)
        pulse = 0.6 + 0.4 * math.sin(phase)
        out = out + rgb("#ff7a10") * (cracks * 0.55 * pulse * MIDDLE[..., 0])[..., None]
        out = dark_s(out)
        # Liquid metal: flowing bands of bright and deep gold
        flow = (np.sin(X * 3 + 1.6 * np.sin(Y * 2.4 + phase) + phase) +
                np.sin(Y * 3.6 - 1.4 * np.sin(X * 2.2 - phase) - phase)) * 0.5
        lit = 0.5 + 0.5 * np.sin(flow * 3.2 + (GX * 0.01 - GY * 0.012) + phase)
        body = mix(rgb("#a85a00"), GOLD, smooth(0.1, 0.7, lit)[..., None])
        body = body + (CREAM - body) * (smooth(0.8, 0.98, lit)[..., None] * 0.85)
        # Hot glow in the middle
        body = body + rgb("#ff9a20") * (np.exp(-(R / 0.4) ** 2) * 0.25)[..., None]
        body = body + (CREAM - body) * (RIM[..., None] * 0.5)
        out = over(out, body, STAR)
        out = gold_frame(out)
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- B: Engraved


def engraved():
    rng = np.random.default_rng(8)
    # Fine engraved lines following the star's shape, plus scrolls in each arm
    lines = 0.5 + 0.5 * np.cos(BODY_D * 160)
    lines = smooth(0.82, 1.0, lines) * (BODY_D < -0.07) * (R > 0.0)
    dust = [(rng.uniform(-0.85, 0.85), rng.uniform(0, 1), rng.uniform(0.008, 0.016),
             rng.uniform(0, TAU)) for _ in range(30)]
    glint_points = [(-0.3, -0.42), (0.52, -0.12), (0.1, 0.55), (-0.55, 0.05)]

    def run(f):
        phase = TAU * f
        out = mix(rgb("#090600"), rgb("#2a1c04"), MIDDLE)
        for x0, y0, size, wob in dust:
            t = (y0 - f) % 1.0
            dy = -0.95 + 1.9 * t
            dx = x0 + 0.04 * math.sin(phase + wob)
            twinkle = 0.5 + 0.5 * math.sin(phase * 3 + wob * 3)
            glow = np.exp(-((X - dx) ** 2 + (Y - dy) ** 2) / size ** 2)
            out = out + GOLD_LIGHT * (glow * 0.8 * twinkle * math.sin(math.pi * t))[..., None]
        out = dark_s(out)
        # Polished metal lit from the top left
        lit = np.clip(0.55 + (-GX * 0.45 - GY * 0.6) * 0.07, 0, 1)
        body = mix(GOLD_DARK, GOLD, lit[..., None])
        body = body + (GOLD_LIGHT - body) * (smooth(0.62, 0.9, lit)[..., None] * 0.8)
        body = body * (1 - lines[..., None] * 0.22)
        sweep = np.exp(-(((X + Y * 0.55) - (-2.3 + 4.6 * f)) / 0.13) ** 2)
        body = body + (CREAM - body) * (sweep[..., None] * 0.7)
        body = body + (CREAM - body) * (RIM[..., None] * 0.6)
        out = over(out, body, STAR)
        out = out + CREAM * np.clip(mb.glints(glint_points, f, size=0.16, span=0.2), 0, 1)[..., None]
        out = gold_frame(out)
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- C: Sunburst


def sunburst():
    def run(f):
        phase = TAU * f
        # 16 rays; a sixteenth of a turn per loop, so it loops cleanly
        rays = 0.5 + 0.5 * np.cos(16 * ANGLE - phase)
        rays = smooth(0.3, 0.9, rays)
        sky = mix(rgb("#3a1a00"), rgb("#a85c00"), np.exp(-(R / 0.6) ** 2)[..., None])
        out = mix(sky * 0.55, sky + rgb("#ffb020") * 0.25, rays[..., None] * MIDDLE)
        out = out + rgb("#ffd060") * (np.exp(-(R / 0.35) ** 2) * 0.3)[..., None]
        out = dark_s(out)
        lit = np.clip(0.55 + (-GX * 0.45 - GY * 0.6) * 0.07, 0, 1)
        body = mix(rgb("#c07800"), rgb("#ffcc30"), lit[..., None])
        body = body + (CREAM - body) * (smooth(0.62, 0.92, lit)[..., None] * 0.75)
        body = body + (CREAM - body) * (RIM[..., None] * 0.65)
        shine = 0.92 + 0.08 * math.sin(phase * 2)
        out = over(out, body * shine, STAR)
        out = gold_frame(out)
        return out, PLATE_FILL

    return run


def main(output):
    os.makedirs(output, exist_ok=True)
    styles = [("A  Molten gold", molten), ("B  Engraved gold", engraved), ("C  Sunburst", sunburst)]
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
    sheet.save(os.path.join(output, "supporter-plus-plus-options.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (3 * 170 + 10, 200), bg)
        d = ImageDraw.Draw(canvas)
        for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
            d.text((10 + j * 170, 4), label, fill=(240, 230, 230, 255))
            canvas.alpha_composite(frames[i].resize((160, 160), Image.LANCZOS), (10 + j * 170, 24))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, "supporter-plus-plus-options.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

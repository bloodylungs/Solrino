"""Draft redesign of the Supporter+ (teal) badge: a glass star of glowing water.

Same frame, star and S as the rest of the supporter set. Where the red
Supporter is a cut gem, this one is liquid: a glass star half full of glowing
teal water that sloshes gently, a polished teal frame, and an underwater
background with rippling light and rising bubbles.

    python scripts/solrino-badges/supporter_plus_aqua.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_cut_corners, sd_emblem, sd_letter, caustics,
                         LETTER_FIT, STAR_DOWN, PLATE_FILL)
from supporter_ruby import ring_light  # noqa: E402


def supporter_plus_aqua():
    scale = 0.84
    star_d = sd_emblem(scale, 0.0)
    down, size, thickness = LETTER_FIT["star"]
    letter_d = sd_letter(scale, down * scale, thickness * scale, size)
    body_d = np.maximum(star_d, -letter_d)
    star = fill(body_d)
    rim = smooth(-0.06, -0.012, body_d) * (body_d < 0)
    # Glossy streak across the upper left of the glass
    streak = (np.exp(-(((X * 0.9 - Y) - 0.05 + 0.55) / 0.06) ** 2) *
              smooth(0.1, -0.5, X))

    outer = sd_cut_corners(0.97, 0.3, 0.05)
    ring_d = np.maximum(outer, -(outer + 0.14))
    ring = fill(ring_d)
    ring_diffuse, ring_spec = ring_light(ring_d, 0.07)

    r = np.hypot(X, Y)
    near_middle = np.exp(-(r / 0.75) ** 2)[..., None]
    glow_behind = np.exp(-np.maximum(star_d, 0) / 0.16) * (star_d > -0.001)

    abyss = rgb("#011418")
    sea = rgb("#04434a")
    teal = rgb("#12d6c4")
    deep_teal = rgb("#007a78")
    foam = rgb("#d8fff8")
    glass = rgb("#1b8f8c")

    rng = np.random.default_rng(5)
    bubbles = [(rng.uniform(-0.8, 0.8), rng.uniform(0, 1), rng.uniform(0.025, 0.05),
                rng.uniform(0, TAU)) for _ in range(10)]

    def background(f):
        phase = TAU * f
        out = mix(abyss, sea, near_middle)
        out = out + rgb("#3ff5e0") * (caustics(phase) * 0.16 * near_middle[..., 0])[..., None]
        for x0, y0, size_b, wob in bubbles:
            t = (y0 + f) % 1.0
            by = 0.95 - 1.9 * t
            bx = x0 + 0.04 * math.sin(phase * 2 + wob)
            dist = np.hypot(X - bx, Y - by)
            ringb = np.exp(-((dist - size_b) / 0.008) ** 2)
            fade = math.sin(math.pi * t)
            out = out + foam * (ringb * 0.55 * fade)[..., None]
        return out

    def run(f):
        phase = TAU * f
        out = background(f)
        out = out + teal * (glow_behind * 0.35)[..., None]

        # Frame: polished teal
        frame_color = mix(rgb("#004c4e"), rgb("#2ee6d2"), ring_diffuse[..., None] ** 0.7)
        frame_color = frame_color + (foam - frame_color) * (ring_spec[..., None] * 0.9)
        out = over(out, frame_color, ring)

        # Keep the S dark so it stays easy to read
        out = over(out, rgb("#01090b"), fill(star_d))

        # The water line sloshes from side to side
        level = (-0.14 + 0.045 * math.sin(phase) +
                 0.03 * np.sin(X * 4.5 - phase * 2) +
                 0.06 * math.sin(phase) * X)
        surface = Y - level
        water = smooth(-0.01, 0.01, surface)[..., None]
        # Water: brighter near the surface, deeper towards the bottom
        depth = np.clip((Y - level) / 0.8, 0, 1)[..., None]
        water_color = mix(teal, deep_teal, depth)
        water_color = water_color + rgb("#5ff7e6") * (caustics(phase * 1.0 + 1.3) * 0.35)[..., None] * (1 - depth)
        foam_line = np.exp(-(surface / 0.018) ** 2)[..., None]
        # Empty glass above the water: tinted, see-through
        empty = mix(glass, out, 0.2)
        star_color = mix(empty, water_color, water)
        star_color = star_color + (foam - star_color) * foam_line * 0.7
        star_color = star_color + (foam - star_color) * (rim[..., None] * 0.65)
        star_color = star_color + (foam - star_color) * (streak[..., None] * 0.75)
        out = over(out, star_color, star)
        return out, PLATE_FILL

    return run


def main(output):
    os.makedirs(output, exist_ok=True)
    frames = [mb.to_image(*supporter_plus_aqua()(i / mb.FRAMES)) for i in range(mb.FRAMES)]
    old = Image.open(os.path.join(os.path.dirname(__file__), "..", "..",
                                  "resources", "solrino-badges", "supporter_plus", "4x.webp"))
    olds = []
    for i in range(mb.FRAMES):
        old.seek(i % old.n_frames)
        olds.append(old.convert("RGBA").resize((288, 288), Image.LANCZOS))

    bg = (24, 20, 22, 255)
    sheet = Image.new("RGBA", (2 * 300 + 220, 300), bg)
    sheet.alpha_composite(olds[12].resize((280, 280), Image.LANCZOS), (10, 10))
    sheet.alpha_composite(frames[12].resize((280, 280), Image.LANCZOS), (310, 10))
    x = 620
    for i, src in enumerate((olds[12], frames[12])):
        y = 20 + i * 140
        for size, ox in ((18, 0), (36, 26), (72, 70)):
            sheet.alpha_composite(src.resize((size, size), Image.LANCZOS), (x + ox, y))
    sheet.save(os.path.join(output, "supporter-plus-compare.png"))

    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (2 * 160 + 30, 170), bg)
        canvas.alpha_composite(olds[i].resize((150, 150), Image.LANCZOS), (10, 10))
        canvas.alpha_composite(frames[i].resize((150, 150), Image.LANCZOS), (180, 10))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, "supporter-plus-compare.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

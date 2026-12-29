"""The square Valentine's 2027 badge: the badge's own star with its beating
heart, inside the Developer badge's cut-corner frame. Behind it, pink and red
flow into each other while hearts float up.

    python scripts/solrino-badges/square_valentines.py <output folder>
"""
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

from make_badges import (FRAMES, FRAME_MS, FREE_SCALE, MASTER, PLATE_FILL, SIZES, TAU, X, Y, fill,
                         frame_ring, mix, over, rgb, sd_emblem, sd_heart, smooth, to_image, two_tone,
                         valentines_2027)
from square_founder_donor import Image, moved

NAME = "valentines_2027_square"
# Across, where it starts, how big, how far it sways, its tilt, and how many
# times it goes up in one loop. The small ones are further back and slower
HEARTS = [
    (-0.30, 0.22, 0.15, 0.05, -0.3, 1), (0.33, 0.70, 0.15, -0.05, 0.25, 1),
    (-0.62, 0.05, 0.27, 0.05, -0.22, 1), (-0.52, 0.38, 0.21, -0.05, 0.28, 1), (-0.63, 0.70, 0.25, 0.04, 0.12, 1),
    (0.62, 0.20, 0.27, -0.05, 0.24, 1), (0.52, 0.53, 0.21, 0.05, -0.2, 1), (0.63, 0.86, 0.25, -0.04, -0.1, 1),
    (0.0, 0.46, 0.22, 0.06, 0.15, 1), (0.05, 0.96, 0.20, -0.06, -0.18, 1),
]
# The star is a little smaller than on its own, so there's room for the hearts
STAR = 0.84


def build():
    art = valentines_2027(hearts=False)
    ring = fill(frame_ring())
    red, crimson = rgb("#e30b2c"), rgb("#7d0220")
    pink, blush = rgb("#ff2f8c"), rgb("#ffe3ee")
    dark, light = rgb("#d81e68"), rgb("#ffd9e8")

    def run(f):
        phase = TAU * f
        # Two slow swirls folded into each other
        a = X * 1.5 + 0.9 * np.sin(Y * 1.9 + phase) + 0.35 * np.sin(phase)
        b = Y * 1.6 + 0.9 * np.sin(X * 1.7 - phase)
        flow = 0.5 + 0.5 * np.sin(a * 1.5 + b * 1.3 + 0.8 * np.sin(a - b + phase))
        fold = 0.5 + 0.5 * np.sin(b * 1.8 - a * 1.1 - phase)
        out = mix(red, pink, smooth(0.25, 0.75, flow)[..., None])
        out = mix(out, crimson, (smooth(0.62, 1.0, fold) * 0.72)[..., None])

        for x, start, size, sway, tilt, laps in HEARTS:
            up = (start + laps * f) % 1.0
            cy = 1.3 - up * 2.6
            cx = x + sway * math.sin(TAU * (f + start))
            heart = sd_heart(cx, cy, size, tilt + 0.16 * math.sin(phase + start * 9))
            near = size > 0.18
            out = over(out, crimson, fill(heart - 0.03) * (0.6 if near else 0.3))
            out = over(out, blush if near else mix(pink, blush, 0.55), fill(heart) * (1.0 if near else 0.85))

        out = over(out, two_tone(phase, dark, light, stretch=0.8), ring)
        # The star swells with each beat, the same way as in the original
        beat = 0.0
        for at, power in ((0.08, 1.0), (0.17, 0.6), (0.58, 1.0), (0.67, 0.6)):
            beat = max(beat, power * math.exp(-((f - at) / 0.035) ** 2))
        star = sd_emblem(FREE_SCALE * STAR * (1 + 0.03 * beat), 0.0)
        out = over(out, rgb("#38000f"), fill(star - 0.035) * 0.9)
        out = over(out, moved(art(f)[0], STAR, 0.0), fill(star))
        return out, PLATE_FILL

    return run


_run = None


def frame(i):
    global _run
    _run = _run or build()
    return to_image(*_run(i / FRAMES))


def save(images, path, size, quality):
    small = [x.resize((size, size), Image.LANCZOS) for x in images]
    small[0].save(path, save_all=True, append_images=small[1:], duration=FRAME_MS, loop=0,
                  quality=quality, method=4, alpha_quality=95)


def main(output):
    os.makedirs(os.path.join(output, NAME), exist_ok=True)
    with ProcessPoolExecutor(6) as pool:
        images = list(pool.map(frame, range(FRAMES), chunksize=5))
    for label, size in SIZES.items():
        save(images, os.path.join(output, NAME, label + ".webp"), size, 88)
    # The website's sizes
    for label, size in (("small", 72), ("page", 144), ("hd", 288)):
        save(images, os.path.join(output, NAME, label + ".webp"), size, 88)


if __name__ == "__main__":
    main(sys.argv[1])

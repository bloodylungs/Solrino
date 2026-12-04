"""Draft designs for the Supporter+ (teal) badge, to pick from: neon, frost and
circuit. Same frame shape, star and S as the rest of the supporter set.

    python scripts/solrino-badges/supporter_plus_options.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, PIXEL, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_cut_corners, sd_emblem, sd_letter, sd_capsule, sparkle,
                         LETTER_FIT, STAR_DOWN, PLATE_FILL)
from supporter_ruby import ring_light  # noqa: E402

SCALE = 0.84
STAR_D = sd_emblem(SCALE, 0.0)
_down, _size, _thick = LETTER_FIT["star"]
LETTER_D = sd_letter(SCALE, _down * SCALE, _thick * SCALE, _size)
BODY_D = np.maximum(STAR_D, -LETTER_D)
STAR = fill(BODY_D)
OUTER = sd_cut_corners(0.97, 0.3, 0.05)
RING_D = np.maximum(OUTER, -(OUTER + 0.14))
RING = fill(RING_D)
RING_DIFFUSE, RING_SPEC = ring_light(RING_D, 0.07)
R = np.hypot(X, Y)
MIDDLE = np.exp(-(R / 0.75) ** 2)[..., None]
ANGLE = np.arctan2(Y - STAR_DOWN * SCALE, X)

TEAL = rgb("#12d6c4")
BRIGHT = rgb("#8ffff0")
WHITE = rgb("#e8fffb")


def polished_frame(out, dark, light):
    color = mix(dark, light, RING_DIFFUSE[..., None] ** 0.7)
    color = color + (WHITE - color) * (RING_SPEC[..., None] * 0.9)
    return over(out, color, RING)


def star_outline_param():
    """For each pixel, how far round the star's outline it is (0..1)."""
    return ((ANGLE + math.pi / 2) % TAU) / TAU


# ---------------------------------------------------------------- A: Neon


def neon():
    tube = np.exp(-(np.abs(STAR_D + 0.03) / 0.028) ** 2)
    tube_core = np.exp(-(np.abs(STAR_D + 0.03) / 0.011) ** 2)
    letter_tube = np.exp(-(np.abs(LETTER_D) / 0.026) ** 2)
    letter_core = np.exp(-(np.abs(LETTER_D) / 0.01) ** 2)
    halo = np.exp(-np.abs(STAR_D + 0.03) / 0.12)
    grid = (np.exp(-((((X + 1) % 0.2) - 0.1) / 0.006) ** 2) +
            np.exp(-((((Y + 1) % 0.2) - 0.1) / 0.006) ** 2))
    around = star_outline_param()

    def run(f):
        phase = TAU * f
        out = mix(rgb("#010c0e"), rgb("#03282a"), MIDDLE)
        out = out + TEAL * (grid * 0.08 * MIDDLE[..., 0])[..., None]
        flicker = 0.92 + 0.08 * math.sin(phase * 3) * math.sin(phase * 7)
        out = out + TEAL * (halo * 0.35 * flicker)[..., None]
        # Faint glass inside the star
        out = over(out, rgb("#042e30"), fill(STAR_D) * 0.6)
        out = out + TEAL * ((tube + letter_tube) * 0.9 * flicker)[..., None]
        out = out + WHITE * ((tube_core + letter_core) * 0.8)[..., None]
        # Two sparks running round the outline
        for k in (0.0, 0.5):
            pos = (f + k) % 1.0
            gap = np.abs(((around - pos + 0.5) % 1.0) - 0.5)
            spark = np.exp(-(gap / 0.025) ** 2) * tube
            out = out + WHITE * (spark * 1.4)[..., None]
        out = polished_frame(out, rgb("#004c4e"), rgb("#2ee6d2"))
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- B: Frost


def frost():
    rng = np.random.default_rng(3)
    # Frost: branching lines growing in from the star's edge
    frost_d = np.full(X.shape, 1e9, np.float32)
    for k in range(5):
        a = -math.pi / 2 + TAU * k / 5
        tip = (math.cos(a) * 0.94 * SCALE, math.sin(a) * 0.94 * SCALE + STAR_DOWN * SCALE)
        base = (tip[0] * 0.45, tip[1] * 0.45)
        frost_d = np.minimum(frost_d, sd_capsule(base, tip, 0.004))
        for j in range(1, 4):
            t = j / 4
            px = base[0] + (tip[0] - base[0]) * t
            py = base[1] + (tip[1] - base[1]) * t
            for side in (-1, 1):
                b = a + side * 0.7
                length = 0.12 * (1 - t * 0.5)
                frost_d = np.minimum(frost_d, sd_capsule(
                    (px, py), (px + math.cos(b) * length, py + math.sin(b) * length), 0.003))
    etch = np.exp(-(frost_d / 0.012) ** 2) * (BODY_D < 0)
    # Frosted texture: fine noise
    noise = rng.random(X.shape).astype(np.float32)
    height = np.sin(np.clip(-BODY_D / 0.12, 0, 1) * math.pi / 2)
    gy, gx = np.gradient(height, PIXEL)
    lit = np.clip(0.55 + (-gx * 0.45 - gy * 0.6) * 0.06, 0, 1)
    glints = [(-0.32, -0.38), (0.4, -0.12), (-0.08, 0.5), (0.18, -0.55)]
    ice = rgb("#7ff0e6")
    deep = rgb("#0a7a7a")

    def run(f):
        phase = TAU * f
        out = mix(rgb("#020f14"), rgb("#0a3640"), MIDDLE)
        # Cold mist drifting sideways
        mist = (0.5 + 0.5 * np.sin(X * 2.5 + np.sin(Y * 3 + phase) - phase)) * \
               (0.5 + 0.5 * np.sin(Y * 3.3 - phase + 1.2))
        out = out + rgb("#9ff5ec") * (mist * 0.1 * MIDDLE[..., 0])[..., None]
        out = over(out, rgb("#020b0d"), fill(STAR_D))
        star = mix(deep, ice, lit[..., None])
        star = star * (0.92 + 0.08 * noise[..., None])
        star = star + (WHITE - star) * (etch[..., None] * 0.7)
        rim = smooth(-0.05, -0.01, BODY_D) * (BODY_D < 0)
        star = star + (WHITE - star) * (rim[..., None] * 0.6)
        out = over(out, star, STAR)
        out = out + WHITE * np.clip(mb.glints(glints, f, size=0.14, span=0.2), 0, 1)[..., None]
        out = polished_frame(out, rgb("#05505a"), rgb("#8ff0ea"))
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- C: Circuit


def circuit():
    rng = np.random.default_rng(9)
    # Traces: right-angled paths from the star out to the frame
    trace_d = np.full(X.shape, 1e9, np.float32)
    pads = []
    paths = []
    for k in range(10):
        a = TAU * k / 10 + 0.3
        sx, sy = math.cos(a) * 0.5, math.sin(a) * 0.5
        ex, ey = math.cos(a) * 0.8, math.sin(a) * 0.8
        mid = (ex, sy) if k % 2 else (sx, ey)
        for p, q in (((sx, sy), mid), (mid, (ex, ey))):
            trace_d = np.minimum(trace_d, sd_capsule(p, q, 0.006))
        pads.append((ex, ey))
        paths.append([(sx, sy), mid, (ex, ey)])
    pad_d = np.min([np.hypot(X - px, Y - py) - 0.025 for px, py in pads], axis=0)
    traces = fill(trace_d)
    pad_ring = np.exp(-(pad_d / 0.008) ** 2)
    # Star surface: a chip, with fine lines etched into it
    inner_lines = np.exp(-(np.abs(BODY_D + 0.09) / 0.006) ** 2) * (BODY_D < 0)
    rim = smooth(-0.04, -0.01, BODY_D) * (BODY_D < 0)

    def point_on(path, t):
        lengths = [math.dist(a, b) for a, b in zip(path, path[1:])]
        total = sum(lengths)
        d = t * total
        for (a, b), length in zip(zip(path, path[1:]), lengths):
            if d <= length:
                u = d / length
                return a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u
            d -= length
        return path[-1]

    def run(f):
        out = mix(rgb("#010a0c"), rgb("#05282a"), MIDDLE)
        out = out + TEAL * (traces * 0.35 + pad_ring * 0.5)[..., None]
        # Pulses racing out along each trace
        for i, path in enumerate(paths):
            t = (f * 2 + i * 0.37) % 1.0
            px, py = point_on(path, t)
            pulse = np.exp(-((X - px) ** 2 + (Y - py) ** 2) / 0.0012)
            out = out + WHITE * (pulse * 1.2)[..., None]
        out = over(out, rgb("#010809"), fill(STAR_D))
        star = mix(rgb("#008a84"), TEAL, smooth(0.6, -0.4, Y)[..., None])
        star = star + (BRIGHT - star) * (inner_lines[..., None] * 0.7)
        star = star + (WHITE - star) * (rim[..., None] * 0.55)
        # Power pulses through the chip
        beat = 0.5 + 0.5 * math.sin(TAU * f * 2)
        star = star * (0.9 + 0.15 * beat)
        out = over(out, star, STAR)
        out = polished_frame(out, rgb("#004c4e"), rgb("#2ee6d2"))
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- D: Galaxy


def galaxy():
    rng = np.random.default_rng(21)
    stars = []
    for _ in range(26):
        x, y = rng.uniform(-0.75, 0.75, 2)
        stars.append((np.exp(-(np.hypot(X - x, Y - y) / rng.uniform(0.01, 0.02)) ** 2),
                      rng.uniform(0, TAU), int(rng.integers(1, 4))))
    rim = smooth(-0.05, -0.01, BODY_D) * (BODY_D < 0)
    outline = np.exp(-(np.abs(STAR_D) / 0.03) ** 2)

    def run(f):
        phase = TAU * f
        out = mix(rgb("#01080c"), rgb("#04222a"), MIDDLE)
        # Space inside the star: swirling teal and violet clouds
        wx = X + 0.25 * np.sin(Y * 3.1 + phase) + 0.08 * np.sin(Y * 8 - phase)
        wy = Y + 0.25 * np.sin(X * 2.7 - phase) + 0.08 * np.sin(X * 7 + phase * 2)
        a = 0.5 + 0.5 * np.sin(wx * 3.4 + wy * 1.7 + 1 + np.sin(wy * 5 + phase))
        b = 0.5 + 0.5 * np.sin(wy * 4.1 - wx * 2.3 + 2 + np.sin(wx * 6 - phase))
        space = rgb("#021a22") + TEAL * (a ** 2 * 0.75)[..., None] + rgb("#6a3cff") * (b ** 3 * 0.35)[..., None]
        for glow, offset, speed in stars:
            twinkle = 0.4 + 0.6 * (0.5 + 0.5 * math.sin(phase * speed + offset))
            space = space + WHITE * (glow * twinkle)[..., None]
        space = space + (WHITE - space) * (rim[..., None] * 0.6)
        out = out + TEAL * (outline * 0.5)[..., None]
        out = over(out, rgb("#010608"), fill(STAR_D))
        out = over(out, space, STAR)
        out = polished_frame(out, rgb("#004c4e"), rgb("#2ee6d2"))
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- E: Hologram


def hologram():
    height = np.sin(np.clip(-BODY_D / 0.14, 0, 1) * math.pi / 2)
    gy, gx = np.gradient(height, PIXEL)
    rim = smooth(-0.05, -0.01, BODY_D) * (BODY_D < 0)
    palette = [rgb("#0fd8c6"), rgb("#3fb8ff"), rgb("#9a6bff"), rgb("#ff7ad9"), rgb("#0fd8c6")]

    def foil(t):
        t = (t % 1.0) * 4
        i = np.floor(t).astype(int)
        u = (t - i)[..., None]
        cols = np.stack(palette)
        return cols[i] + (cols[np.minimum(i + 1, 4)] - cols[i]) * u

    def run(f):
        phase = TAU * f
        out = mix(rgb("#020a10"), rgb("#082a36"), MIDDLE)
        # Diagonal pinstripes, like card holo backing
        stripes = 0.5 + 0.5 * np.sin((X - Y) * 40)
        out = out + rgb("#3fb8ff") * (stripes * 0.04 * MIDDLE[..., 0])[..., None]
        out = over(out, rgb("#010608"), fill(STAR_D))
        # The foil colour depends on the surface tilt and moves with the light
        t = (X * 0.35 + Y * 0.45) + (gx * 0.01 - gy * 0.012) + f
        body = foil(t) * 0.85
        sheen = np.exp(-(((X + Y * 0.55) - (-2.3 + 4.6 * f)) / 0.16) ** 2)
        body = body + (WHITE - body) * (sheen[..., None] * 0.6)
        body = body + (WHITE - body) * (rim[..., None] * 0.55)
        # Fine glitter
        glitter = (np.sin(X * 157 + Y * 91) * np.sin(X * 113 - Y * 173)) > 0.92
        body = body + WHITE * (glitter * (0.5 + 0.5 * math.sin(phase * 3)) * 0.4)[..., None]
        out = over(out, body, STAR)
        frame_t = foil((X * 0.3 - Y * 0.3) * 0.6 + f)
        color = mix(frame_t * 0.45, frame_t, RING_DIFFUSE[..., None] ** 0.7)
        color = color + (WHITE - color) * (RING_SPEC[..., None] * 0.9)
        out = over(out, color, RING)
        return out, PLATE_FILL

    return run


# ---------------------------------------------------------------- F: Energy core


def energy_core():
    rim = smooth(-0.05, -0.01, BODY_D) * (BODY_D < 0)
    r = np.hypot(X, Y - STAR_DOWN * SCALE)

    def orbit(phase, tilt, radius):
        # An ellipse turned by tilt; returns distance to it and whether the
        # point is on the front half (drawn over the star)
        c, s_ = math.cos(tilt), math.sin(tilt)
        u = X * c + (Y - STAR_DOWN * SCALE) * s_
        v = -X * s_ + (Y - STAR_DOWN * SCALE) * c
        d = np.abs(np.hypot(u / radius, v / (radius * 0.3)) - 1) * radius * 0.3
        front = v > 0
        ang = np.arctan2(v / 0.3, u)
        return d, front, ang

    o1 = orbit(0, 0.5, 0.78)
    o2 = orbit(0, -0.5, 0.78)

    def run(f):
        phase = TAU * f
        out = mix(rgb("#010a0c"), rgb("#05262a"), MIDDLE)
        out = out + TEAL * (np.exp(-(r / 0.5) ** 2) * 0.25)[..., None]
        rings = []
        for (d, front, ang), offset in ((o1, 0.0), (o2, math.pi)):
            line = np.exp(-(d / 0.012) ** 2)
            spark = np.exp(-((((ang - phase - offset) + math.pi) % TAU - math.pi) / 0.25) ** 2)
            rings.append((line, front, spark))
        # Back halves of the rings go behind the star
        for line, front, spark in rings:
            out = out + TEAL * (line * (~front) * 0.5)[..., None]
        out = over(out, rgb("#010608"), fill(STAR_D))
        # Plasma: swirling bright energy, hottest in the middle
        swirl = np.arctan2(Y - STAR_DOWN * SCALE, X) * 3 + r * 9 - phase * 2
        plasma = 0.5 + 0.5 * np.sin(swirl + 1.5 * np.sin(r * 6 - phase))
        heat = np.exp(-(r / 0.45) ** 2)
        body = mix(rgb("#00706c"), TEAL, plasma[..., None] * 0.8)
        body = body + (BRIGHT - body) * (heat[..., None] * (0.55 + 0.15 * math.sin(phase * 2)))
        body = body + (WHITE - body) * (rim[..., None] * 0.6)
        out = over(out, body, STAR)
        for line, front, spark in rings:
            out = out + TEAL * (line * front * 0.8)[..., None]
            out = out + WHITE * (line * spark * 1.2)[..., None]
        out = polished_frame(out, rgb("#004c4e"), rgb("#2ee6d2"))
        return out, PLATE_FILL

    return run


def main(output):
    os.makedirs(output, exist_ok=True)
    second = len(sys.argv) > 2 and sys.argv[2] == "more"
    styles = ([("D  Galaxy", galaxy), ("E  Hologram", hologram), ("F  Energy core", energy_core)]
              if second else [("A  Neon", neon), ("B  Frost", frost), ("C  Circuit", circuit)])
    tag = "-more" if second else ""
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
    sheet.save(os.path.join(output, f"supporter-plus-options{tag}.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (3 * 170 + 10, 200), bg)
        d = ImageDraw.Draw(canvas)
        for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
            d.text((10 + j * 170, 4), label, fill=(240, 230, 230, 255))
            canvas.alpha_composite(frames[i].resize((160, 160), Image.LANCZOS), (10 + j * 170, 24))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, f"supporter-plus-options{tag}.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

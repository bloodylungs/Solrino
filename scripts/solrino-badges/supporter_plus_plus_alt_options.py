"""Draft designs for the Supporter++ Alt badge (a gold star with no frame), to
pick from: spinning coin, jeweled and golden flame.

    python scripts/solrino-badges/supporter_plus_plus_alt_options.py <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(__file__))
import make_badges as mb  # noqa: E402
from make_badges import (X, Y, TAU, PIXEL, MASTER, rgb, mix, smooth, fill, over,  # noqa: E402
                         sd_emblem, sd_letter, star_points, xx, yy,
                         LETTER_FIT, STAR_DOWN, FREE_SCALE)

SCALE = FREE_SCALE
STAR_D = sd_emblem(SCALE, 0.0)
_down, _size, _thick = LETTER_FIT["star"]
LETTER_D = sd_letter(SCALE, _down * SCALE, _thick * SCALE, _size)
BODY_D = np.maximum(STAR_D, -LETTER_D)
STAR = fill(BODY_D)
RIM = smooth(-0.05, -0.01, BODY_D) * (BODY_D < 0)
HEIGHT = np.sin(np.clip(-BODY_D / 0.14, 0, 1) * math.pi / 2)
GY, GX = np.gradient(HEIGHT, PIXEL)
LIT = np.clip(0.55 + (-GX * 0.45 - GY * 0.6) * 0.07, 0, 1)
GLOW = np.exp(-np.maximum(STAR_D, 0) / 0.08) * (STAR_D > -0.001)
EDGE = smooth(1.0, 0.9, np.maximum(np.abs(X), np.abs(Y)))
R = np.hypot(X, Y - STAR_DOWN * SCALE)

GOLD_DARK = rgb("#c07a00")
GOLD = rgb("#ffc21a")
GOLD_LIGHT = rgb("#ffe27a")
CREAM = rgb("#fff8dc")
S_DARK = rgb("#120a00")


def polished_gold(lit=LIT):
    body = mix(GOLD_DARK, GOLD, lit[..., None])
    body = body + (GOLD_LIGHT - body) * (smooth(0.62, 0.9, lit)[..., None] * 0.8)
    return body + (CREAM - body) * (RIM[..., None] * 0.6)


def star_with_glow(body, glow_color, glow_amount):
    """The star on nothing: a soft glow around it, and see-through elsewhere."""
    out = glow_color * np.ones((MASTER, MASTER, 1), np.float32)
    out = over(out, S_DARK, fill(STAR_D))
    out = over(out, body, STAR)
    alpha = np.maximum(fill(STAR_D), GLOW * glow_amount) * EDGE
    return out, alpha


# ---------------------------------------------------------------- A: Coin


def coin():
    body = polished_gold()

    def run(f):
        phase = TAU * f
        # Faces forward, rocking gently, then spins round once near the end
        if f < 0.7:
            turn = 0.25 * math.sin(TAU * f / 0.7)
        else:
            u = (f - 0.7) / 0.3
            turn = TAU * (u * u * (3 - 2 * u))
        squash = math.cos(turn)
        width = max(abs(squash), 0.06)
        # Light catches the face as it turns towards us
        catch = 0.55 + 0.45 * math.cos(turn - 0.6)
        lit_body = body * (0.65 + 0.5 * catch)
        sheen = np.exp(-((X / width * 0.9 + Y * 0.3 - math.sin(turn) * 1.2) / 0.18) ** 2)
        lit_body = lit_body + (CREAM - lit_body) * (sheen[..., None] * 0.6 * catch)
        out, alpha = star_with_glow(lit_body, GOLD, 0.5)
        # Squash sideways about the middle
        sx = np.clip(np.rint(((X / width) + 1) / 2 * MASTER - 0.5), 0, MASTER - 1).astype(np.int32)
        inside = np.abs(X / width) < 1
        sy = yy.astype(np.int32)
        out = out[sy, sx]
        alpha = alpha[sy, sx] * inside
        # A darker edge band shows the coin's thickness while it's side-on
        return out, alpha

    return run


# ---------------------------------------------------------------- B: Jeweled


def jeweled():
    pts = star_points()
    gems = []
    for i, (x, y) in enumerate(pts):
        if i % 2:
            continue
        # One gem in each point of the star
        gems.append((x * SCALE * 0.66, (y - STAR_DOWN) * SCALE * 0.66 + STAR_DOWN * SCALE))
    gem_masks = []
    for gx, gy in gems:
        d = np.hypot(X - gx, Y - gy) - 0.065
        facet = 0.5 + 0.5 * np.cos(np.arctan2(Y - gy, X - gx) * 6)
        gem_masks.append((fill(d), facet, np.exp(-np.maximum(d, 0) / 0.03)))
    body = polished_gold()
    halo = np.exp(-np.maximum(STAR_D, 0) / 0.14) * (STAR_D > -0.001)

    def run(f):
        phase = TAU * f
        out, alpha = star_with_glow(body, GOLD_LIGHT, 0.0)
        alpha = np.maximum(alpha, halo * (0.55 + 0.15 * math.sin(phase)) * EDGE)
        out = np.where((STAR_D > 0)[..., None], GOLD_LIGHT * 0.9, out)
        for i, (cover, facet, glow) in enumerate(gem_masks):
            t = (f * 2 + i / len(gem_masks)) % 1.0
            sparkle_on = math.sin(math.pi * t / 0.3) if t < 0.3 else 0.0
            gem = mix(rgb("#9ad8ff"), rgb("#ffffff"), facet[..., None] * 0.7)
            gem = gem * (0.75 + 0.25 * sparkle_on)
            out = over(out, rgb("#5a3400"), np.clip(cover * 1.0 + 0, 0, 1) * smooth(0.0, 1.0, cover))
            out = over(out, gem, cover)
            out = out + CREAM * (glow * sparkle_on * 0.8)[..., None]
        out = out + CREAM * np.clip(mb.sparkle(*gems[int(f * 5) % 5], 0.12 * math.sin(math.pi * ((f * 5) % 1))) ** 2 * 1.5, 0, 1)[..., None]
        return out, alpha

    return run


# ---------------------------------------------------------------- C: Flame


def flame():
    body = polished_gold()

    def run(f):
        phase = TAU * f
        # Flames rise from the outline: a moving noise pushes the edge outward
        rise = Y + f * 2.0
        n = (np.sin(X * 9 + 2.0 * np.sin(rise * 6 + phase) + phase) * 0.5 +
             np.sin(X * 17 - rise * 11 + phase * 2) * 0.3 +
             np.sin(X * 5 + rise * 4) * 0.2)
        n = 0.5 + 0.5 * n
        up = smooth(0.6, -0.6, Y)
        reach = (0.06 + 0.26 * n * (0.35 + 0.65 * up))
        flame_d = STAR_D - reach
        flame_cover = smooth(0.02, -0.02, flame_d) * (STAR_D > -0.02)
        heat = np.clip(1 - np.maximum(STAR_D, 0) / np.maximum(reach, 1e-3), 0, 1)
        flame_color = mix(rgb("#ff5a00"), rgb("#ffe070"), heat[..., None] ** 1.5)
        out = flame_color.copy()
        out = over(out, S_DARK, fill(STAR_D))
        flicker = 0.93 + 0.07 * math.sin(phase * 5)
        out = over(out, body * flicker, STAR)
        alpha = np.maximum(fill(STAR_D), flame_cover * (0.35 + 0.65 * heat)) * EDGE
        # A few sparks rising above
        for i in range(5):
            t = (f * 1.5 + i / 5) % 1.0
            sx = math.sin(i * 2.3) * 0.4 + 0.05 * math.sin(phase + i)
            sy = -0.55 - 0.4 * t
            spark = np.exp(-((X - sx) ** 2 + (Y - sy) ** 2) / 0.0005) * (1 - t)
            out = out + GOLD_LIGHT * spark[..., None]
            alpha = np.maximum(alpha, spark * EDGE)
        return out, alpha

    return run


# ---------------------------------------------------------------- D: Comet


def comet():
    body = polished_gold()

    def run(f):
        phase = TAU * f
        out, alpha = star_with_glow(body, GOLD, 0.45)
        # The comet circles on a tilted ellipse round the star
        trail = np.zeros(X.shape, np.float32)
        head_x = head_y = 0.0
        for k in range(28):
            back = k * 0.012
            a = phase - back * TAU
            cx = 0.86 * math.cos(a)
            cy = 0.3 * math.sin(a) + STAR_DOWN * SCALE - 0.05
            size = 0.05 * (1 - k / 28) + 0.008
            weight = (1 - k / 28) ** 1.6
            trail = np.maximum(trail, np.exp(-((X - cx) ** 2 + (Y - cy) ** 2) / size ** 2) * weight)
            if k == 0:
                head_x, head_y = cx, cy
        # The comet passes behind the star on the far side of its orbit
        behind = math.sin(phase) < 0
        if behind:
            trail = trail * (1 - fill(STAR_D))
        out = out + CREAM * (trail * 1.2)[..., None]
        flash = np.clip(mb.sparkle(head_x, head_y, 0.14) ** 2 * 1.4, 0, 1)
        if behind:
            flash = flash * (1 - fill(STAR_D))
        out = out + CREAM * flash[..., None]
        alpha = np.maximum(alpha, np.clip(trail + flash, 0, 1) * EDGE)
        return out, alpha

    return run


# ---------------------------------------------------------------- E: Honey


def honey():
    honey_dark, honey_mid, honey_light = rgb("#9a5200"), rgb("#f0a000"), rgb("#ffe08a")
    pts = star_points()
    bottoms = [pts[4], pts[6]]

    def run(f):
        phase = TAU * f
        # Slow syrupy shine flowing down
        flow = np.sin(X * 2.2 + 1.2 * np.sin(Y * 2 - phase) + 0.6) + np.sin(Y * 2.8 - phase)
        lit = np.clip(LIT * 0.8 + 0.2 * (0.5 + 0.25 * flow), 0, 1)
        body = mix(honey_dark, honey_mid, lit[..., None])
        body = body + (honey_light - body) * (smooth(0.62, 0.9, lit)[..., None] * 0.85)
        body = body + (CREAM - body) * (RIM[..., None] * 0.55)
        out, alpha = star_with_glow(body, honey_mid, 0.4)
        # Drops slide off the two bottom points and fall
        for i, (px, py) in enumerate(bottoms):
            t = (f + i * 0.5) % 1.0
            tip_x = px * SCALE * 0.96
            tip_y = (py - STAR_DOWN) * SCALE * 0.96 + STAR_DOWN * SCALE
            if t < 0.6:
                # Swelling at the tip
                grow = t / 0.6
                dy = tip_y + 0.02 + 0.05 * grow
                radius = 0.02 + 0.03 * grow
            else:
                fall = (t - 0.6) / 0.4
                dy = tip_y + 0.07 + 0.35 * fall * fall
                radius = 0.05 * (1 - 0.4 * fall)
            drop_d = np.hypot(X - tip_x, (Y - dy) * 0.85) - radius
            neck = mb.sd_capsule((tip_x, tip_y), (tip_x, dy), radius * 0.45) if t < 0.6 else np.full(X.shape, 9.0, np.float32)
            d = np.minimum(drop_d, neck)
            cover = fill(d)
            drop = mix(honey_mid, honey_light, smooth(0.04, -0.04, X - tip_x + (Y - dy))[..., None])
            out = over(out, drop, cover)
            alpha = np.maximum(alpha, cover * EDGE)
        return out, alpha

    return run


# ---------------------------------------------------------------- F: Stripes


def stripes():
    base = polished_gold()

    def run(f):
        phase = TAU * f
        band = np.sin((X * 1.5 + Y * 2.3) * 3.0 - phase * 2)
        bright = smooth(0.35, 0.6, band)[..., None]
        body = base + (CREAM - base) * bright * 0.55
        # Glitter: tiny flecks that wink
        fleck = ((np.sin(X * 173 + Y * 97) * np.sin(X * 131 - Y * 181)) > 0.94) * (BODY_D < -0.02)
        wink = 0.5 + 0.5 * np.sin(X * 40 + Y * 31 + phase * 3)
        body = body + CREAM * (fleck * wink * 0.6)[..., None]
        out, alpha = star_with_glow(body, GOLD, 0.45)
        return out, alpha

    return run


def main(output):
    os.makedirs(output, exist_ok=True)
    second = len(sys.argv) > 2 and sys.argv[2] == "more"
    styles = ([("D  Comet", comet), ("E  Honey", honey), ("F  Gold stripes", stripes)] if second
              else [("A  Spinning coin", coin), ("B  Jeweled", jeweled), ("C  Golden flame", flame)])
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
    sheet.save(os.path.join(output, f"supporter-plus-plus-alt-options{tag}.png"))
    moving = []
    for i in range(mb.FRAMES):
        canvas = Image.new("RGBA", (3 * 170 + 10, 200), bg)
        d = ImageDraw.Draw(canvas)
        for j, ((label, _), frames) in enumerate(zip(styles, all_frames)):
            d.text((10 + j * 170, 4), label, fill=(240, 230, 230, 255))
            canvas.alpha_composite(frames[i].resize((160, 160), Image.LANCZOS), (10 + j * 170, 24))
        moving.append(canvas.convert("RGB"))
    moving[0].save(os.path.join(output, f"supporter-plus-plus-alt-options{tag}.gif"), save_all=True,
                   append_images=moving[1:], duration=mb.FRAME_MS, loop=0)


if __name__ == "__main__":
    main(sys.argv[1])

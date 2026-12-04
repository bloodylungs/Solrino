"""December 2026 redesign of the supporter, donor and tester badges, in the
Developer badge's style: a bold two-tone frame, a solid two-tone star with
the S cut out of it, on black with bright animated bands behind it.

Each badge gets its own colours and its own band pattern (contours, ripples,
rays, waves, diamonds, spirals...), so they read as one family but none look
alike. A few carry an extra piece: studs for the supporter tier, a crown for
#1 Donor, a "1" for First Donor, and α / β in place of the S for the testers.

make_badges.py loads this at the end, so these replace the older looks.
"""
import math

import numpy as np

from make_badges import (MASTER, TAU, X, Y, PLATE_FILL, fill, frame_ring, mark, over,
                         rgb, sd_capsule, sd_emblem, sd_polygon, smooth, sparkle, two_tone)

BLACK = np.zeros(3, np.float32)
WHITE = rgb("#ffffff")
R = np.hypot(X, Y)
ANGLE = np.arctan2(Y, X)


# ---------------------------------------------------------------- Band patterns
# Each returns a field t. The bands are its contour lines, and every whole
# step of t is the next colour. Over one loop each pattern moves by a whole
# number of palette lengths, so the animation joins up seamlessly.


def contours(f, n):
    phase = TAU * f
    field = (np.sin(X * 2.2 + 1.3 * np.sin(Y * 1.7 + phase) + phase) +
             np.sin(Y * 2.6 - 1.1 * np.sin(X * 2.0 - phase) - phase) * 0.8 +
             np.sin((X + Y) * 1.4 + phase) * 0.5)
    return field * 2.2


def ripples(f, n):
    return R * 6.0 - f * n


def rays(f, n):
    return (ANGLE / TAU) * 12 + f * n


def waves(f, n):
    return Y * 4.0 + 0.45 * np.sin(X * 3.2 + TAU * f) - f * n


def diagonals(f, n):
    return (X + Y) * 3.2 - f * n


def diamonds(f, n):
    return (np.abs(X) + np.abs(Y)) * 4.5 - f * n


def spiral(f, n):
    return (ANGLE / TAU) * 3 + R * 4.0 - f * n


def zigzag(f, n):
    return Y * 4.0 + 0.6 * np.abs(((X * 2.5 + f) % 1.0) - 0.5) * 2 - f * n


def grid(f, n):
    # Squares that ripple outward
    return np.maximum(np.abs(X), np.abs(Y)) * 6.0 - f * n


def bands(t, palette, star_clear, strength=1.0):
    stripe = np.abs(((t % 1.0) - 0.5)) * 2
    band = smooth(0.62, 0.3, stripe)
    which = np.floor(t) % len(palette)
    color = np.zeros((MASTER, MASTER, 3), np.float32)
    for i, c in enumerate(palette):
        color = color + c * (which == i)[..., None]
    glow = smooth(0.95, 0.4, stripe) * 0.25
    out = np.ones((MASTER, MASTER, 3), np.float32) * 0.01
    return out + color * (np.clip(band + glow, 0, 1) * (0.25 + 0.75 * star_clear) * strength)[..., None]


# ---------------------------------------------------------------- Extras


STUD_X = {1: [0.0], 2: [-0.13, 0.13], 3: [-0.22, 0.0, 0.22]}


def sd_studs(count):
    d = np.full(X.shape, 1e9, np.float32)
    for x in STUD_X.get(count, []):
        d = np.minimum(d, np.hypot(X - x, Y - 0.905) - 0.045)
    return d


def sd_polyline(points, radius):
    d = np.full(X.shape, 1e9, np.float32)
    for a, b in zip(points, points[1:]):
        d = np.minimum(d, sd_capsule(a, b, radius))
    return d


def sd_alpha():
    """The Greek α, sized to sit inside the star where the S goes."""
    s = 0.7
    pts = []
    for i in range(37):
        a = math.radians(-35 + 290 * i / 36)
        pts.append((0.28 * s * math.cos(a) - 0.06 * s, 0.3 * s * math.sin(a) + 0.03))
    pts += [(0.18 * s, 0.03), (0.3 * s, 0.32 * s + 0.03), (0.38 * s, 0.36 * s + 0.03)]
    return sd_polyline(pts, 0.1 * s)


def sd_beta():
    """The Greek β, sized to sit inside the star where the S goes."""
    s = 0.62
    oy = 0.03
    stem = sd_capsule((-0.16 * s, -0.4 * s + oy), (-0.16 * s, 0.56 * s + oy), 0.09 * s)
    pts = [(-0.16 * s, -0.4 * s + oy)]
    for i in range(21):
        a = math.radians(-180 + 270 * i / 20)
        pts.append((0.01 * s + 0.17 * s * math.cos(a), -0.24 * s + 0.17 * s * math.sin(a) + oy))
    for i in range(21):
        a = math.radians(-90 + 270 * i / 20)
        pts.append((0.02 * s + 0.21 * s * math.cos(a), 0.15 * s + 0.21 * s * math.sin(a) + oy))
    return np.minimum(stem, sd_polyline(pts, 0.085 * s))


def sd_crown():
    return sd_polygon([(-0.3, -0.6), (-0.36, -0.93), (-0.15, -0.76), (0.0, -0.98),
                       (0.15, -0.76), (0.36, -0.93), (0.3, -0.6)]) - 0.012


def sd_one():
    """A bold "1" on the bottom of the frame."""
    return np.minimum(sd_capsule((0.0, 0.8), (0.0, 0.98), 0.045),
                      sd_capsule((0.0, 0.8), (-0.07, 0.86), 0.04))


# ---------------------------------------------------------------- Frame shapes
# Every badge gets its own outline, so they don't all look alike.

from make_badges import sd_cut_corners, sd_letter, shield_points, LETTER_FIT


def shape_circle():
    return R - 0.97


def shape_hexagon():
    pts = [(0.99 * math.cos(math.radians(60 * i + 30)), 0.99 * math.sin(math.radians(60 * i + 30)))
           for i in range(6)]
    return sd_polygon(pts) - 0.03


def shape_diamond():
    return (np.abs(X) + np.abs(Y)) / math.sqrt(2) - 0.68


def shape_shield():
    return sd_polygon([(x * 1.38, (y - 0.06) * 1.12) for x, y in shield_points()]) - 0.02


def shape_cut():
    return sd_cut_corners(0.97, 0.3, 0.05)


def shape_octagon():
    return sd_cut_corners(0.97, 0.42, 0.06)


SHAPES = {"circle": shape_circle, "hexagon": shape_hexagon, "diamond": shape_diamond,
          "shield": shape_shield, "cut": shape_cut, "octagon": shape_octagon}


# ---------------------------------------------------------------- Symbols
# The thing in the middle. Most have the S cut out of them.


def letter_s(scale, cy):
    _, size, thickness = LETTER_FIT["star"]
    return sd_letter(scale, cy, thickness * scale, size)


def sym_heart(k):
    from make_badges import sd_heart
    return sd_heart(0.0, 0.12 * k, 0.95 * k), letter_s(0.72 * k, -0.02 * k)


def sym_star(k):
    return sd_emblem(0.78 * k, 0.0), letter_s(0.78 * k, 0.03 * 0.78 * k)


def sym_coin(k):
    d = R - 0.56 * k
    return d, letter_s(0.82 * k, 0.0)


def sym_gem(k):
    d = sd_polygon([(-0.3 * k, -0.48 * k), (0.3 * k, -0.48 * k), (0.62 * k, -0.14 * k),
                    (0.0, 0.62 * k), (-0.62 * k, -0.14 * k)]) - 0.02
    return d, letter_s(0.6 * k, -0.06 * k)


def sym_crown(k):
    d = sd_polygon([(-0.58 * k, 0.42 * k), (-0.66 * k, -0.42 * k), (-0.3 * k, -0.08 * k),
                    (0.0, -0.58 * k), (0.3 * k, -0.08 * k), (0.66 * k, -0.42 * k),
                    (0.58 * k, 0.42 * k)]) - 0.02
    return d, letter_s(0.58 * k, 0.14 * k)


def sym_trophy(k):
    cup = sd_polygon([(-0.44 * k, -0.52 * k), (0.44 * k, -0.52 * k), (0.36 * k, -0.08 * k),
                      (0.14 * k, 0.12 * k), (-0.14 * k, 0.12 * k), (-0.36 * k, -0.08 * k)]) - 0.03 * k
    stem = sd_capsule((0.0, 0.1 * k), (0.0, 0.4 * k), 0.07 * k)
    base = sd_capsule((-0.3 * k, 0.48 * k), (0.3 * k, 0.48 * k), 0.08 * k)
    handles = np.minimum(np.abs(np.hypot(X + 0.44 * k, Y + 0.3 * k) - 0.17 * k) - 0.045 * k,
                         np.abs(np.hypot(X - 0.44 * k, Y + 0.3 * k) - 0.17 * k) - 0.045 * k)
    handles = np.maximum(handles, -(np.abs(X) - 0.44 * k))
    d = np.minimum(np.minimum(cup, stem), np.minimum(base, handles))
    return d, letter_s(0.5 * k, -0.24 * k)


def sym_calendar(k):
    body = sd_cut_corners(0.5 * k, 0.08 * k, 0.06 * k)
    body = np.maximum(body, -(Y - 0.0) - 10)
    rings = np.minimum(sd_capsule((-0.24 * k, -0.62 * k), (-0.24 * k, -0.42 * k), 0.06 * k),
                       sd_capsule((0.24 * k, -0.62 * k), (0.24 * k, -0.42 * k), 0.06 * k))
    d = np.minimum(np.maximum(body, -(np.abs(Y + 0.32 * k) - 0.025 * k)), rings)
    return d, letter_s(0.58 * k, 0.1 * k)


def sym_sun(k):
    """A round sun with ten pointed rays around it."""
    disc = R - 0.4 * k
    # Each ray narrows to a point: allowed angle shrinks the farther out it goes
    spoke = np.abs(((ANGLE / TAU * 10) % 1.0) - 0.5) * 2      # 0 on a ray's centre line
    reach = (R - 0.4 * k) / (0.3 * k)                          # 0 at the disc, 1 at the tip
    rays = np.maximum((spoke - (1 - reach) * 0.55) * 0.25 * k, np.maximum(R - 0.7 * k, 0.34 * k - R))
    return np.minimum(disc, rays), letter_s(0.62 * k, 0.0)


def sym_flask(k):
    body = sd_polygon([(-0.16 * k, -0.62 * k), (0.16 * k, -0.62 * k), (0.16 * k, -0.22 * k),
                       (0.56 * k, 0.5 * k), (-0.56 * k, 0.5 * k), (-0.16 * k, -0.22 * k)]) - 0.06 * k
    return body, None


def sym_one(k):
    """A big bold 1, for #1 Donor."""
    d = np.minimum(sd_capsule((0.04 * k, -0.52 * k), (0.04 * k, 0.5 * k), 0.13 * k),
                   sd_capsule((0.04 * k, -0.52 * k), (-0.22 * k, -0.3 * k), 0.11 * k))
    d = np.minimum(d, sd_capsule((-0.24 * k, 0.52 * k), (0.32 * k, 0.52 * k), 0.09 * k))
    return d, None


SYMBOLS = {"heart": sym_heart, "star": sym_star, "coin": sym_coin, "gem": sym_gem,
           "crown": sym_crown, "trophy": sym_trophy, "calendar": sym_calendar, "sun": sym_sun,
           "flask": sym_flask, "one": sym_one}


# ---------------------------------------------------------------- The style


def badge(shape, symbol, frame, fill_colors, palette, pattern, letter=None, crown=False,
          glints=(), size=1.0):
    """The Developer badge's style with this badge's own outline and symbol:
    a bold two-tone frame, bright animated bands inside it, and a solid
    two-tone symbol with the S (or a Greek letter) cut out of it."""
    outer = SHAPES[shape]()
    plate = fill(outer)
    ring = fill(np.maximum(outer, -(outer + 0.13)))
    sym_d, cut = SYMBOLS[symbol](size)
    if letter is not None:
        cut = letter
    solid = fill(sym_d if cut is None else np.maximum(sym_d, -cut))
    outline = fill(sym_d - 0.035) * (1 - fill(sym_d))
    clear = smooth(-0.02, 0.12, sym_d)
    crown_d = sd_crown()
    n = len(palette)

    def run(f):
        phase = TAU * f
        out = bands(pattern(f, n), palette, clear)
        out = over(out, two_tone(phase, frame[0], frame[1], stretch=0.8), ring)
        out = over(out, BLACK, outline * 0.85)
        out = over(out, two_tone(phase, fill_colors[0], fill_colors[1], 1.3), solid)
        if crown:
            out = over(out, BLACK, fill(crown_d - 0.035) * 0.9)
            out = over(out, two_tone(phase, rgb("#b07800"), rgb("#fff3a8"), 0.4, stretch=1.6),
                       fill(crown_d))
        for i, (x, y) in enumerate(glints):
            t = (f + i / len(glints)) % 1.0
            s = 0.26 * math.sin(math.pi * t / 0.24) if t < 0.24 else 0.0
            out = out + WHITE * (sparkle(x, y, s) ** 2 * 1.5)[..., None]
        return np.clip(out, 0, 1), plate

    return run


def c(*values):
    return [rgb(v) for v in values]


def pair(a, b):
    return rgb(a), rgb(b)


# ---------------------------------------------------------------- Supporters


def supporter():
    """Red heart in a round frame, over winding red bands."""
    return badge("circle", "heart", pair("#a3001c", "#ff8a8a"), pair("#c8102e", "#ffb0b0"),
                 c("#ff2a3d", "#ff6b8a", "#c8001e", "#ff9a5c"), contours)


def supporter_plus():
    """Teal heart on a shield, over ripples."""
    return badge("shield", "heart", pair("#007a74", "#8affef"), pair("#00a39a", "#b4fff4"),
                 c("#00e0c8", "#2ab0ff", "#00ffa0", "#7af7ff"), ripples, size=0.85)


def supporter_plus_alt():
    """Aqua coin in a hexagon, over waves."""
    return badge("hexagon", "coin", pair("#00708a", "#9ceeff"), pair("#0096b8", "#c4f6ff"),
                 c("#00c8ff", "#00ffd5", "#3a7dff", "#a0f0ff"), waves)


def supporter_plus_plus():
    """Gold gem in a diamond, over turning rays."""
    return badge("diamond", "gem", pair("#9a6400", "#ffe680"), pair("#d49500", "#fff2b0"),
                 c("#ffc400", "#ff8a00", "#fff07a", "#ffa94d"), rays, size=0.95)


def supporter_plus_plus_alt():
    """Orange star in a round frame, over zigzags."""
    return badge("circle", "star", pair("#a34a00", "#ffc27a"), pair("#e06a00", "#ffd2a0"),
                 c("#ff7a00", "#ffbb00", "#ff4a2a", "#ffe066"), zigzag)


def supporter_plus_plus_plus():
    """Ice-white gem in an octagon, over pulsing diamonds, with glints."""
    return badge("octagon", "gem", pair("#6b7a99", "#ffffff"), pair("#9fb0d0", "#ffffff"),
                 c("#c8d8ff", "#7fa8ff", "#ffffff", "#a8f0ff"), diamonds,
                 glints=[(-0.6, -0.6), (0.6, -0.6), (0.6, 0.6)])


def supporter_plus_plus_plus_alt():
    """Rainbow star in a diamond, over a rainbow spiral, with glints."""
    return badge("diamond", "star", pair("#7a6bb0", "#ffffff"), pair("#b8a8ff", "#fff0ff"),
                 c("#ff3d6e", "#ffb800", "#4dff7a", "#2ac8ff", "#a05cff"), spiral, size=0.8,
                 glints=[(0.0, -0.82), (0.0, 0.82)])


# ---------------------------------------------------------------- Donors


def top_donor():
    """Purple crown in the Developer frame, over sliding stripes."""
    return badge("cut", "crown", pair("#9a6a00", "#ffe58a"), pair("#7a2ad6", "#e2c2ff"),
                 c("#9b3dff", "#ffcc33", "#c27aff", "#5a1ab8"), diagonals,
                 glints=[(-0.66, -0.66), (0.66, 0.66)])


def top_donor_alt():
    """Pink coin on a shield, over squares rippling out."""
    return badge("shield", "coin", pair("#a3005a", "#ffa8d6"), pair("#e0157a", "#ffc2e2"),
                 c("#ff2a8a", "#ff7ac4", "#c4007a", "#ffb0e0"), grid, size=0.85)


def number_one_donor():
    """A big gold 1 wearing a crown, in a round frame, over gold rays."""
    return badge("circle", "one", pair("#8a5a00", "#fff0a0"), pair("#c48a00", "#fff4c0"),
                 c("#ffd000", "#3a2a00", "#ffae00", "#5a4000"), rays, crown=True, size=0.9,
                 glints=[(0.0, -0.98), (0.7, 0.6)])


def donor_of_the_year():
    """Red-and-gold trophy in an octagon, over a spiral."""
    return badge("octagon", "trophy", pair("#9a6a00", "#ffe58a"), pair("#c4001e", "#ff9a9a"),
                 c("#ffcc33", "#ff2a3d", "#ff8a00", "#c4001e"), spiral, size=1.1,
                 glints=[(-0.6, -0.6), (0.6, -0.6)])


def donor_of_the_month():
    """Blue calendar in the Developer frame, over waves."""
    return badge("cut", "calendar", pair("#5a6478", "#f2f5ff"), pair("#1f5aff", "#a8c4ff"),
                 c("#2a6bff", "#00c8ff", "#8aa8ff", "#1a3ab8"), waves, size=1.05)


def first_donor():
    """A rising sun in a hexagon, over sunrise ripples."""
    return badge("hexagon", "sun", pair("#a34a00", "#ffd27a"), pair("#e0a000", "#fff2a8"),
                 c("#ff8a00", "#ffd000", "#ff4a2a", "#fff07a"), ripples)


# ---------------------------------------------------------------- Testers


def alpha_tester():
    """Orange flask with α, in a hexagon, over winding bands."""
    return badge("hexagon", "flask", pair("#a34400", "#ffb070"), pair("#ff7a1a", "#ffd0a0"),
                 c("#ff6a00", "#ffb000", "#ff3a00", "#ffd060"), contours, letter=sd_alpha_small())


def beta_tester():
    """Cyan flask with β, in a diamond, over diamonds."""
    return badge("diamond", "flask", pair("#006a8a", "#9cf0ff"), pair("#14b8e0", "#c8f6ff"),
                 c("#00c8ff", "#2a7dff", "#00ffd5", "#8ae8ff"), diamonds, letter=sd_beta_small(),
                 size=0.9)


def sd_alpha_small():
    """α placed in the round part of the flask."""
    s, oy = 0.42, 0.2
    pts = []
    for i in range(37):
        a = math.radians(-35 + 290 * i / 36)
        pts.append((0.28 * s * math.cos(a) - 0.06 * s, 0.3 * s * math.sin(a) + oy))
    pts += [(0.18 * s, oy), (0.3 * s, 0.32 * s + oy), (0.38 * s, 0.36 * s + oy)]
    return sd_polyline(pts, 0.11 * s)


def sd_beta_small():
    """β placed in the round part of the flask."""
    s, oy = 0.36, 0.16
    stem = sd_capsule((-0.16 * s, -0.4 * s + oy), (-0.16 * s, 0.56 * s + oy), 0.1 * s)
    pts = [(-0.16 * s, -0.4 * s + oy)]
    for i in range(21):
        a = math.radians(-180 + 270 * i / 20)
        pts.append((0.01 * s + 0.17 * s * math.cos(a), -0.24 * s + 0.17 * s * math.sin(a) + oy))
    for i in range(21):
        a = math.radians(-90 + 270 * i / 20)
        pts.append((0.02 * s + 0.21 * s * math.cos(a), 0.15 * s + 0.21 * s * math.sin(a) + oy))
    return np.minimum(stem, sd_polyline(pts, 0.095 * s))


REDESIGNED = {
    "supporter": supporter,
    "supporter_plus": supporter_plus,
    "supporter_plus_alt": supporter_plus_alt,
    "supporter_plus_plus": supporter_plus_plus,
    "supporter_plus_plus_alt": supporter_plus_plus_alt,
    "supporter_plus_plus_plus": supporter_plus_plus_plus,
    "supporter_plus_plus_plus_alt": supporter_plus_plus_plus_alt,
    "top_donor": top_donor,
    "top_donor_alt": top_donor_alt,
    "number_one_donor": number_one_donor,
    "donor_of_the_year": donor_of_the_year,
    "donor_of_the_month": donor_of_the_month,
    "first_donor": first_donor,
    "alpha_tester": alpha_tester,
    "beta_tester": beta_tester,
}

"""The Solrino logo wearing a Santa hat, for the winter season.

Draws at 1024px and shrinks down, so edges stay smooth. Writes:
  icon-christmas.png (256px), and icon-christmas.ico (16 to 256px)

    python scripts/solrino-badges/christmas_icon.py <logo.png> <output folder>
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageFilter

N = 1024
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)


def fill(d, soft=1.5):
    return np.clip(0.5 - d / soft, 0, 1)


def sd_polygon(points):
    # Curves joined end to end repeat their meeting point; drop the repeats
    unique = [p for i, p in enumerate(points) if i == 0 or math.dist(p, points[i - 1]) > 1e-3]
    if math.dist(unique[0], unique[-1]) < 1e-3:
        unique.pop()
    pts = np.array(unique, np.float32)
    best = np.full(xx.shape, 1e9, np.float32)
    inside = np.zeros(xx.shape, bool)
    for i in range(len(pts)):
        ax, ay = pts[i]
        bx, by = pts[i - 1]
        ex, ey = bx - ax, by - ay
        wx, wy = xx - ax, yy - ay
        t = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1)
        dx, dy = wx - ex * t, wy - ey * t
        best = np.minimum(best, dx * dx + dy * dy)
        crosses = (ay > yy) != (by > yy)
        inside ^= crosses & (xx < ex * (yy - ay) / (ey if ey != 0 else 1e-6) + ax)
    d = np.sqrt(best)
    return np.where(inside, -d, d)


def bezier(p0, p1, p2, steps=40):
    return [((1 - t) ** 2 * p0[0] + 2 * t * (1 - t) * p1[0] + t * t * p2[0],
             (1 - t) ** 2 * p0[1] + 2 * t * (1 - t) * p1[1] + t * t * p2[1])
            for t in (i / steps for i in range(steps + 1))]


def rotate(points, angle, centre):
    c, s = math.cos(angle), math.sin(angle)
    cx, cy = centre
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in points]


def over(under, color, coverage):
    return under + (color - under) * coverage[..., None]


def hat_layer():
    """The hat as colour and coverage, at 1024px."""
    # Drawn around the middle of the band, then tipped back a little and set
    # on the top of the C (which peaks in the middle of the logo)
    tilt = math.radians(-13)
    centre = (548, 282)
    size = 0.9

    def place(points):
        c, s_ = math.cos(tilt), math.sin(tilt)
        return [(centre[0] + size * (x * c - y * s_), centre[1] + size * (x * s_ + y * c)) for x, y in points]

    # The cone rises from the band and folds over backwards (to the left),
    # so the pom-pom hangs off the back of the head
    base = [(-205, 30), (215, 30)]
    right = bezier((215, 30), (190, -150), (10, -225))
    over_top = bezier((10, -225), (-190, -290), (-300, -70))
    under = bezier((-300, -70), (-250, -130), (-185, -95))
    left = bezier((-185, -95), (-200, -35), (-205, 30))
    cone_d = sd_polygon(place(base + right + over_top + under + left))
    arc = place(bezier((-232, 52), (0, -24), (232, 40), steps=24))
    band_d = np.full(xx.shape, 1e9, np.float32)
    for (ax, ay), (bx, by) in zip(arc, arc[1:]):
        ex, ey = bx - ax, by - ay
        wx, wy = xx - ax, yy - ay
        t = np.clip((wx * ex + wy * ey) / (ex * ex + ey * ey), 0, 1)
        band_d = np.minimum(band_d, np.hypot(wx - ex * t, wy - ey * t) - 43)
    pom = place([(-305, -48)])[0]
    pom_d = np.hypot(xx - pom[0], yy - pom[1]) - 54

    color = np.zeros((N, N, 3), np.float32)
    # Cone: bright red, lit from the top left, darker in the fold
    red_dark, red, red_light = np.array([.55, .02, .05]), np.array([.93, .07, .1]), np.array([1, .45, .45])
    light = np.clip(0.62 + (-(xx - 520) * 0.55 - (yy - 170) * 0.8) / 420, 0, 1)
    cone_color = red_dark + (red - red_dark) * np.clip(light * 1.6, 0, 1)[..., None]
    cone_color = cone_color + (red_light - cone_color) * (np.clip(light - 0.72, 0, 1) * 2.2)[..., None]
    crease = place([(-200, -120)])[0]
    fold = np.exp(-((np.hypot(xx - crease[0], yy - crease[1]) - 60) / 28) ** 2) * 0.35
    cone_color = cone_color * (1 - fold[..., None])
    color = over(color, cone_color, fill(cone_d))
    # Fur: soft white with a little texture and shading underneath
    rng = np.random.default_rng(3)
    noise = Image.fromarray((rng.random((N // 8, N // 8)) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)
    noise = np.asarray(noise, np.float32) / 255
    fine = Image.fromarray((rng.random((N // 3, N // 3)) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)
    fine = np.asarray(fine, np.float32) / 255
    # Fluffy edges: the outline wobbles a little
    band_d = band_d + (fine - 0.5) * 14 + (noise - 0.5) * 10
    pom_d = pom_d + (fine - 0.5) * 12

    def fur(d, cy_light):
        # Rounded: brightest on top, a cool grey shadow underneath
        shade = np.clip(0.62 + (-(yy - cy_light)) / 130, 0, 1)
        dark, light = np.array([.8, .82, .88]), np.array([1, 1, 1])
        base = dark + (light - dark) * shade[..., None]
        return base * (0.95 + 0.05 * fine[..., None])
    color = over(color, fur(band_d, 245), fill(band_d))
    color = over(color, fur(pom_d, pom[1] - 20), fill(pom_d))
    coverage = np.maximum.reduce([fill(cone_d), fill(band_d), fill(pom_d)])
    # A soft dark edge so the hat reads against the red logo
    outline = np.clip(np.minimum.reduce([cone_d, band_d, pom_d]), -1e9, 1e9)
    edge = np.exp(-((outline + 3) / 5) ** 2) * coverage
    color = color * (1 - 0.45 * edge[..., None])
    return color, coverage


def make(logo_path, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    logo = Image.open(logo_path).convert("RGBA").resize((N, N), Image.LANCZOS)
    # Make room for the hat: the logo shrinks a little and moves down and right
    scale = 0.78
    small = logo.resize((int(N * scale), int(N * scale)), Image.LANCZOS)
    canvas = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    canvas.alpha_composite(small, (N - small.width - 10, N - small.height - 6))
    base = np.asarray(canvas, np.float32) / 255
    rgb, alpha = base[..., :3], base[..., 3]

    hat, cover = hat_layer()
    # A soft shadow under the hat onto the logo
    shadow = Image.fromarray((cover * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(14))
    shadow = np.roll(np.asarray(shadow, np.float32) / 255, (14, 6), axis=(0, 1))
    rgb = rgb * (1 - 0.4 * (shadow * alpha)[..., None])
    rgb = rgb * alpha[..., None]
    out_rgb = hat * cover[..., None] + rgb * (1 - cover[..., None])
    out_a = cover + alpha * (1 - cover)
    safe = np.maximum(out_a, 1e-6)[..., None]
    image = np.dstack([np.clip(out_rgb / safe, 0, 1), out_a])
    big = Image.fromarray((image * 255 + 0.5).astype(np.uint8), "RGBA")

    big.resize((256, 256), Image.LANCZOS).save(os.path.join(out_dir, "icon-christmas.png"))
    big.resize((256, 256), Image.LANCZOS).save(
        os.path.join(out_dir, "icon-christmas.ico"),
        sizes=[(16, 16), (20, 20), (24, 24), (32, 32), (40, 40), (48, 48), (64, 64), (128, 128), (256, 256)])
    big.save(os.path.join(out_dir, "icon-christmas-1024.png"))


if __name__ == "__main__":
    make(sys.argv[1], sys.argv[2])

"""Square versions of the Founder and #1 Donor badges: the badges' own stars as
make_badges.py draws them (Founder's in gold instead of crimson), inside the Developer badge's cut-corner
frame and over its bright bands that flow and wind like contour lines. Each has
its own colours and its own winding pattern.

    python scripts/solrino-badges/square_founder_donor.py <output folder>
"""
import os
import sys

import numpy as np
from PIL import Image

from make_badges import (FRAMES, FRAME_MS, FREE_SCALE, MASTER, PLATE_FILL, SIZES, TAU, X, Y, fill,
                         founder, frame_ring, number_one_donor, over, rgb, sd_emblem, sd_polygon,
                         smooth, to_image, two_tone)

BLACK = np.zeros(3, np.float32)


def moved(picture, scale, down):
    """The picture made smaller around the middle, then moved down."""
    if scale == 1 and down == 0:
        return picture
    half = MASTER / 2
    shift = half - half / scale
    place = (1 / scale, 0, shift, 0, 1 / scale, shift - down * half / scale)
    image = Image.fromarray((np.clip(picture, 0, 1) * 255 + 0.5).astype(np.uint8))
    image = image.transform((MASTER, MASTER), Image.AFFINE, place, Image.BICUBIC)
    return np.asarray(image, np.float32) / 255


def squared(original, pieces, field, palette, frame, scale=1, down=0):
    """The original badge's art in Developer's frame. pieces are the outlines
    of its star and anything on top of it, already scaled and moved."""
    art = original()
    ring = fill(frame_ring())
    edge = np.minimum.reduce(pieces)
    clear = smooth(-0.02, 0.12, edge)
    colors = np.array([rgb(c) for c in palette], np.float32)
    frame_dark, frame_light = map(rgb, frame)

    def run(f):
        phase = TAU * f
        t = field(phase) * 2.2
        stripe = np.abs((t % 1.0) - 0.5) * 2
        band = smooth(0.62, 0.3, stripe) + smooth(0.95, 0.4, stripe) * 0.25
        color = colors[np.floor(t).astype(int) % len(colors)]
        out = 0.01 + color * (np.clip(band, 0, 1) * (0.25 + 0.75 * clear))[..., None]
        out = over(out, two_tone(phase, frame_dark, frame_light, stretch=0.8), ring)
        picture = moved(art(f)[0], scale, down)
        for piece in pieces:
            # Each piece stands off what's behind it, like Developer's star
            out = over(out, BLACK, fill(piece - 0.035) * 0.85)
            out = over(out, picture, fill(piece))
        return out, PLATE_FILL

    return run


def founder_field(phase):
    return (np.sin(Y * 2.3 + 1.4 * np.sin(X * 1.8 - phase) + phase) +
            np.sin(X * 2.5 + 1.2 * np.sin(Y * 2.1 + phase) - phase) * 0.8 +
            np.sin((X - Y) * 1.5 - phase) * 0.5)


def donor_field(phase):
    return (np.sin(X * 2.6 - 1.2 * np.sin(Y * 2.2 + phase) - phase) +
            np.sin(Y * 2.1 + 1.5 * np.sin(X * 1.6 + phase) + phase) * 0.9 +
            np.sin((X + Y) * 1.7 - phase) * 0.4)


def founder_square():
    # The same star in gold, so it stands out from the crimson bands
    return squared(lambda: founder(("#f0a800", "#7a4300", "#fff3b8")), [sd_emblem(FREE_SCALE * 0.94, 0.0)], founder_field,
                   ["#d4143c", "#ff8fa6", "#8a0c2a", "#ff4a5c"], ("#c27a00", "#fff1b0"))


def number_one_donor_square():
    # Made a little smaller so the crown fits inside the frame
    scale, down = 0.9, 0.07
    star = sd_emblem(0.74 * scale, 0.17 * scale + down)
    crown = sd_polygon([(x * scale, y * scale + down) for x, y in
                        [(-0.4, -0.5), (-0.46, -0.86), (-0.2, -0.68), (0.0, -0.97), (0.2, -0.68),
                         (0.46, -0.86), (0.4, -0.5)]]) - 0.012 * scale
    return squared(number_one_donor, [star, crown], donor_field,
                   ["#8a3dff", "#d63cff", "#5a35f0", "#ffb800"], ("#c98200", "#fff0a0"),
                   scale, down)


BADGES = {"founder_square": founder_square, "number_one_donor_square": number_one_donor_square}


def main(output):
    here = os.path.dirname(os.path.abspath(__file__))
    current = os.path.join(here, "..", "..", "resources", "solrino-badges")
    made = {}
    for name, build in BADGES.items():
        run = build()
        frames = [to_image(*run(i / FRAMES)) for i in range(FRAMES)]
        os.makedirs(os.path.join(output, name), exist_ok=True)
        for label, size in SIZES.items():
            small = [x.resize((size, size), Image.LANCZOS) for x in frames]
            small[0].save(os.path.join(output, name, label + ".webp"), save_all=True,
                          append_images=small[1:], duration=FRAME_MS, loop=0, quality=88,
                          method=4, alpha_quality=95)
        made[name] = frames

    # Developer and the two originals beside the new ones: large, then chat sizes
    row = []
    for name in ("developer", "founder", "founder_square", "number_one_donor",
                 "number_one_donor_square"):
        if name in made:
            row.append(made[name])
        else:
            image = Image.open(os.path.join(current, name, "4x.webp"))
            frames = []
            for i in range(FRAMES):
                image.seek(i)
                frames.append(image.convert("RGBA"))
            row.append(frames)
    sheet = []
    for i in range(FRAMES):
        canvas = Image.new("RGBA", (len(row) * 160, 220), (24, 24, 27, 255))
        for col, frames in enumerate(row):
            x = col * 160
            for size, dx, dy in ((144, 8, 8), (36, 36, 168), (18, 96, 177)):
                canvas.alpha_composite(frames[i].resize((size, size), Image.LANCZOS),
                                       (x + dx, dy))
        sheet.append(canvas.convert("RGB"))
    sheet[0].save(os.path.join(output, "preview.webp"), save_all=True, append_images=sheet[1:],
                  duration=FRAME_MS, loop=0, quality=92, method=4)


if __name__ == "__main__":
    main(sys.argv[1])

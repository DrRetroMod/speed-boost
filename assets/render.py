#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render settings-speed-boost.png, the Settings pane icon: a speedometer
(a dial open at the bottom, tick marks, a needle near the top of its range)
on a 78 x 121 gray coverage mask in the style of the stock Settings icons,
lit from the top and mirrored in a fading reflection below. Drawing uses
ImageMagick's `magick`.

    python3 assets/render.py
    python3 assets/render.py --check
"""

import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
from settings_icon import ART_CENTRE, icon, main, supersampled  # noqa: E402

OUT = HERE / "settings-speed-boost.png"
CX, CY = ART_CENTRE[0], ART_CENTRE[1] + 4  # the dial's centre
R, RING = 24, 5  # the dial's radius (centre of the ring) and thickness
START, END = 140, 400  # the dial's sweep, degrees clockwise from +x, y down
TICKS = 5  # tick marks inside the ring, evenly over the sweep
TICK_IN, TICK_W = 6, 3  # how far ticks reach in from the ring, their width
NEEDLE_ANGLE, NEEDLE_LEN, NEEDLE_W = 320, 19, 4  # up and to the right
HUB_R = 5
ART_TOP = CY - R - RING / 2
ART_BOTTOM = CY + R * math.sin(math.radians(START)) + RING / 2


def point(angle, radius, k):
    a = math.radians(angle)
    return (CX + radius * math.cos(a)) * k, (CY + radius * math.sin(a)) * k


def shapes(k):
    """magick -draw arguments for the speedometer, white on black."""
    args = [
        "-fill",
        "none",
        "-stroke",
        "white",
        "-strokewidth",
        str(RING * k),
        "-draw",
        f"arc {(CX - R) * k},{(CY - R) * k} {(CX + R) * k},{(CY + R) * k} {START},{END}",
        "-strokewidth",
        str(TICK_W * k),
    ]
    inner = R - RING / 2
    for i in range(TICKS):
        angle = START + (END - START) * i / (TICKS - 1)
        x0, y0 = point(angle, inner, k)
        x1, y1 = point(angle, inner - TICK_IN, k)
        args += ["-draw", f"line {x0},{y0} {x1},{y1}"]
    nx, ny = point(NEEDLE_ANGLE, NEEDLE_LEN, k)
    args += [
        "-stroke",
        "white",
        "-strokewidth",
        str(NEEDLE_W * k),
        "-draw",
        f"line {CX * k},{CY * k} {nx},{ny}",
        "-stroke",
        "none",
        "-fill",
        "white",
        "-draw",
        f"circle {CX * k},{CY * k} {(CX + HUB_R) * k},{CY * k}",
        # A round tip on the needle.
        "-draw",
        f"circle {nx},{ny} {nx + NEEDLE_W / 2 * k},{ny}",
    ]
    return args


def render(out, work):
    icon(out, work, supersampled(work, shapes), round(ART_TOP), round(ART_BOTTOM))


if __name__ == "__main__":
    main(__doc__, {OUT: render})

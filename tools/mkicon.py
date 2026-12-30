#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the app's icons: a grey computer with its slanted function keys under
# a monitor with a green desktop.
# Run from the repository root: python3 tools/mkicon.py
from PIL import Image, ImageDraw


def icon(size, scale=16):
    n = size * scale
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    def box(x0, y0, x1, y1, fill, r=0.0):
        d.rounded_rectangle([n * x0, n * y0, n * x1, n * y1], radius=n * r, fill=fill)

    # the monitor: its case, its glass, the desktop with a menu bar and a window
    box(0.16, 0.03, 0.84, 0.60, (0xB4, 0xB2, 0xA8, 255), 0.04)
    box(0.21, 0.08, 0.79, 0.54, (0x18, 0x18, 0x1C, 255), 0.03)
    box(0.24, 0.11, 0.76, 0.51, (0x20, 0xC0, 0x30, 255))
    box(0.24, 0.11, 0.76, 0.17, (0xFF, 0xFF, 0xFF, 255))
    box(0.42, 0.24, 0.70, 0.45, (0x18, 0x18, 0x1C, 255))
    box(0.44, 0.29, 0.68, 0.43, (0xFF, 0xFF, 0xFF, 255))
    # the computer: the case, darker at the front, with a dark field of keys
    d.polygon([(n * 0.10, n * 0.64), (n * 0.90, n * 0.64), (n * 0.98, n * 0.93), (n * 0.02, n * 0.93)],
              fill=(0xC4, 0xC2, 0xB8, 255))
    d.polygon([(n * 0.02, n * 0.93), (n * 0.98, n * 0.93), (n * 0.97, n * 0.97), (n * 0.03, n * 0.97)],
              fill=(0x88, 0x86, 0x7E, 255))
    d.polygon([(n * 0.13, n * 0.76), (n * 0.87, n * 0.76), (n * 0.91, n * 0.90), (n * 0.09, n * 0.90)],
              fill=(0x58, 0x58, 0x54, 255))
    # ten slanted function keys
    for i in range(10):
        x = 0.14 + 0.073 * i
        d.polygon([(n * (x + 0.012), n * 0.67), (n * (x + 0.062), n * 0.67), (n * (x + 0.050), n * 0.725),
                   (n * x, n * 0.725)], fill=(0x40, 0x68, 0xC8, 255))
    return img.resize((size, size), Image.LANCZOS)


for s in (16, 32, 64):
    icon(s).save(f"metadata/icon{s}.png")

#!/usr/bin/env python3
#
# File: generate_texture.py
#
# License: GPL-3.0-or-later
#

"""Regenerate the one shared RGB565 texture. Requires Pillow only at generation time."""

from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
source = root / "assets" / "avatar_gold_text_black_background.webp"
destination = root / "main" / "kct_guition_cube_texture.c"
with Image.open(source) as image:
    image = image.convert("RGB").resize((128, 128), Image.Resampling.LANCZOS)
    samples = image.tobytes()
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3
              for r, g, b in zip(samples[::3], samples[1::3], samples[2::3])]

with destination.open("w", encoding="utf-8", newline="\n") as output:
    output.write("""///
/// @file kct_guition_cube_texture.c
///
/// @brief Shared RGB565 Kathenas logo texture, generated from the supplied WebP.
///
/// Developer: Philip Wyett <development.group@kathenas.org>, All rights reserved.
///
/// License: GPL-3.0-or-later (code); original artwork retained as supplied.
///

#include "kct_guition_cube.h"

const uint16_t kct_guition_cube_texture[KCT_CUBE_TEXTURE_PIXELS] =
{
""")
    for start in range(0, len(colors), 12):
        output.write("    " + ", ".join(f"0x{c:04x}u" for c in colors[start:start + 12]) + ",\n")
    output.write("};\n\n// End of file.\n")

# End of file.

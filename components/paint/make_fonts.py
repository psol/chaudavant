#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Prépare les polices de l'écran, en noir et blanc pur.

    python3 make_fonts.py <dossier de Inter-*.otf> <DM Sans variable>

Inter 4.1 : https://github.com/rsms/inter/releases, dossier extras/otf.
DM Sans : paquet npm @fontsource-variable/dm-sans, dm-sans-latin-wght-normal.woff2.

Demande Pillow avec raqm. Le résultat est commité : ce script ne sert qu'à changer une taille ou à ajouter un
caractère.
"""
import pathlib
import sys

from PIL import Image, ImageDraw, ImageFont, features

OUT = pathlib.Path(__file__).resolve().parent / "third_party"
DIGITS = "0123456789:"
# L'ASCII, les lettres et signes de Latin-1, puis ce qui manque au français.
TEXT = "".join(map(chr, [*range(0x20, 0x7f), *range(0xa0, 0x100)])) + "ŒœŸ–—‘’“”…€"
INTER = [("small", "SemiBold", 22, TEXT), ("medium", "SemiBold", 28, TEXT), ("title", "Bold", 40, TEXT),
         ("button", "Bold", 22, TEXT), ("notice", "Medium", 22, TEXT),
         ("arc_name", "Medium", 78, TEXT), ("arc_chosen", "Bold", 78, TEXT),
         ("arc_time", "SemiBold", 66, DIGITS)]
# L'heure, dans le style du nom du logo : une graisse par caractère, voir specs/screen_design.md.
CLOCK_SIZE, CLOCK_WEIGHTS = 74, (250, 350, 480, 600, 1000)
NOTICE = """// {name}, dessinée en noir et blanc par make_fonts.py.
// {copyright}
// SPDX-License-Identifier: OFL-1.1
#include "font.h"
"""


def draw(name, font, characters):
    """Rend les tableaux d'une police, et sa valeur font_t."""
    data, glyphs = b"", ""
    for c in sorted(set(characters)):
        left, top, right, bottom = font.getbbox(c, features=["tnum"])
        left, width, height = min(left, 0), max(right, 1) - min(left, 0), max(bottom - top, 1)
        image = Image.new("L", (width, height))
        ImageDraw.Draw(image).text((-left, -top), c, font=font, fill=255, features=["tnum"])
        advance = round(font.getlength(c, features=["tnum"]))
        glyphs += f"    {{0x{ord(c):04x}, {len(data)}, {width}, {height}, {left}, {top}, {advance}}},\n"
        data += image.point(lambda v: 255 if v >= 128 else 0).convert("1").tobytes()
    rows = "".join("    " + "".join(f"0x{b:02x}," for b in data[i:i + 18]) + "\n" for i in range(0, len(data), 18))
    cap = font.getbbox("H")
    return (f"\nstatic const uint8_t {name}_bits[] = {{\n{rows}}};\n"
            f"static const glyph_t {name}_glyphs[] = {{\n{glyphs}}};\n",
            f"{{{name}_glyphs, {name}_bits, {len(set(characters))}, {cap[1]}, {cap[3] - cap[1]}}}")


def make_inter(folder):
    out = NOTICE.format(name="Inter",
                        copyright="Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter)")
    for name, weight, size, characters in INTER:
        tables, value = draw(name, ImageFont.truetype(str(folder / f"Inter-{weight}.otf"), size), characters)
        out += f"{tables}const font_t font_{name} = {value};\n"
    (OUT / "inter" / "font_inter.c").write_text(out)


def make_clock(path):
    out, values = NOTICE.format(
        name="DM Sans",
        copyright="Copyright 2014 The DM Sans Project Authors (https://github.com/googlefonts/dm-fonts)"), ""
    for weight in CLOCK_WEIGHTS:
        font = ImageFont.truetype(path, CLOCK_SIZE)
        font.set_variation_by_axes([weight])
        tables, value = draw(f"clock_{weight}", font, DIGITS)
        out += tables
        values += f"    {value},\n"
    out += f"\nconst font_t font_clock[CLOCK_FONTS] = {{\n{values}}};\n"
    (OUT / "dm_sans" / "font_dm_sans.c").write_text(out)


if not features.check("raqm"):
    sys.exit("Pillow sans raqm : les chiffres n'auraient pas tous la même largeur.")
make_inter(pathlib.Path(sys.argv[1]))
make_clock(sys.argv[2])

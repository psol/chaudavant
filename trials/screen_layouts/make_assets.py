#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Prépare la police et le chat pour l'écran, en noir et blanc pur.

    python3 make_assets.py <dossier de Inter-*.otf> <DM Sans variable> <chromium>

DM Sans vient de https://github.com/googlefonts/dm-fonts, ou du paquet npm
@fontsource-variable/dm-sans (dm-sans-latin-wght-normal.woff2).

Demande Pillow avec raqm, et Chromium pour dessiner les SVG. Le résultat est
commité : ce script ne sert qu'à changer une taille ou à ajouter un caractère.
"""
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
LOGOS = HERE.parent.parent / "assets" / "logo"
TEXT = ("".join(map(chr, range(32, 127))) + "·–’…«»°àâçèéêëîïôùûÀÇÈÉÊ")
NAMES = "TigreGlacierObjectifLongMusiqueBalai"
# Les polices « arc » sont trois fois trop grandes : paint_text_arc les tourne et les réduit à l'écran.
# Pour l'essai, elles n'ont que les lettres des plages.
FONTS = [("small", "SemiBold", 22, TEXT), ("medium", "SemiBold", 28, TEXT),
         ("notice", "Medium", 22, TEXT), ("button", "Bold", 22, TEXT),
         ("large", "Bold", 40, TEXT), ("huge", "Bold", 72, "0123456789:"),
         ("arc_name", "Medium", 78, NAMES), ("arc_chosen", "Bold", 78, NAMES),
         ("arc_time", "SemiBold", 66, "0123456789:")]
# L'heure, dans le style du nom du logo : une graisse par caractère. Les hampes font environ 4, 6, 7, 9
# et 13 pixels. Le pas grandit vers la fin : entre deux traits épais, un petit écart ne se voit pas.
CLOCK_SIZE, CLOCK_WEIGHTS = 74, (250, 350, 480, 600, 1000)
STATES = {"ALERT": "alert", "MAIN": "main"}
CAT = (200, 166)
FONT_NOTICE = """// Inter, dessinée en noir et blanc par make_assets.py.
// Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter)
// SPDX-License-Identifier: OFL-1.1
"""
CLOCK_NOTICE = """// DM Sans, dessinée en noir et blanc par make_assets.py.
// Copyright 2014 The DM Sans Project Authors (https://github.com/googlefonts/dm-fonts)
// SPDX-License-Identifier: OFL-1.1
"""
LOGO_NOTICE = """// Copyright 2026, Benoît Marchal
// chaudavant logo. Not covered by the MPL: please create your own.
// See https://chaudavant.com/#logo
"""


def pack(image):
    """Un bit par pixel, chaque ligne complétée à l'octet. 1 : noir."""
    return image.point(lambda v: 255 if v >= 128 else 0).convert("1").tobytes()


def rows(data):
    return "".join("    " + "".join(f"0x{b:02x}," for b in data[i:i + 18]) + "\n"
                   for i in range(0, len(data), 18))


def draw_font(name, font, characters):
    """Rend les tableaux d'une police, et sa valeur font_t."""
    data, glyphs = b"", ""
    for c in sorted(set(characters)):
        left, top, right, bottom = font.getbbox(c, features=["tnum"])
        left, width, height = min(left, 0), max(right, 1) - min(left, 0), max(bottom - top, 1)
        image = Image.new("L", (width, height))
        ImageDraw.Draw(image).text((-left, -top), c, font=font, fill=255, features=["tnum"])
        advance = round(font.getlength(c, features=["tnum"]))
        glyphs += (f"    {{0x{ord(c):04x}, {len(data)}, {width}, {height}, {left}, {top}, "
                   f"{advance}}},\n")
        data += pack(image)
    cap = font.getbbox("H")
    return (f"\nstatic const uint8_t {name}_bits[] = {{\n{rows(data)}}};\n"
            f"static const glyph_t {name}_glyphs[] = {{\n{glyphs}}};\n",
            f"{{{name}_glyphs, {name}_bits, {len(set(characters))}, {cap[1]}, "
            f"{cap[3] - cap[1]}}}")


def make_font(folder):
    out = FONT_NOTICE + '#include "font.h"\n'
    for name, weight, size, characters in FONTS:
        font = ImageFont.truetype(str(folder / f"Inter-{weight}.otf"), size)
        tables, value = draw_font(name, font, characters)
        out += f"{tables}const font_t font_{name} = {value};\n"
    (HERE / "third_party" / "inter" / "font_inter.c").write_text(out)


def make_clock(path):
    out, values = CLOCK_NOTICE + '#include "font.h"\n', ""
    for weight in CLOCK_WEIGHTS:
        font = ImageFont.truetype(path, CLOCK_SIZE)
        font.set_variation_by_axes([weight])
        tables, value = draw_font(f"clock_{weight}", font, "0123456789:")
        out += tables
        values += f"    {value},\n"
    out += f"\nconst font_t font_clock[CLOCK_FONTS] = {{\n{values}}};\n"
    (HERE / "third_party" / "dm_sans" / "font_dm_sans.c").write_text(out)


def make_logo(chromium):
    out = LOGO_NOTICE + '#include "cat.h"\n\n'
    out += "const uint8_t cat_bits[CAT_COUNT][CAT_HEIGHT * CAT_WIDTH / 8] = {\n"
    with tempfile.TemporaryDirectory() as folder:
        page, picture = pathlib.Path(folder, "cat.html"), pathlib.Path(folder, "cat.png")
        for state, name in STATES.items():
            svg = (LOGOS / f"chaudavant-{name}.svg").read_text()
            page.write_text(f"<style>*{{margin:0}}svg{{display:block;width:{CAT[0]}px;"
                            f"height:{CAT[1]}px}}</style>{svg}")
            subprocess.run([chromium, "--headless", "--no-sandbox", "--hide-scrollbars",
                            "--force-device-scale-factor=4", f"--window-size={CAT[0]},{CAT[1]}",
                            f"--screenshot={picture}", page.as_uri()],
                           check=True, capture_output=True)
            image = Image.open(picture).convert("L")
            image = image.resize(CAT, Image.LANCZOS).point(lambda v: 255 - v)
            out += f"  [CAT_{state}] = {{\n{rows(pack(image))}  }},\n"
    (HERE / "main" / "cat.c").write_text(out + "};\n")


make_font(pathlib.Path(sys.argv[1]))
make_clock(sys.argv[2])
make_logo(sys.argv[3])

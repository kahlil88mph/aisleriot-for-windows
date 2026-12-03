#!/usr/bin/env python3
"""Turn GNOME AisleRiot's SVG card themes (cards/*.svg) into picture styles.

Each theme becomes a folder of PNG card pictures that the game lists in
View > Card Style, in the same format as the player's own picture styles:
AC.png ... KS.png, joker_black.png, joker_red.png, back.png, plus
"About this style.txt" with the theme's copyright and licence.

The cards are cut out the way AisleRiot does it (src/lib/ar-card-theme-svg.c):
the SVG's natural size is a grid of 13 columns by 5 rows, one row per suit
(clubs, diamonds, hearts, spades) and a fifth row holding the black joker, the
red joker and the back. Each card is its own element ("#club_1", "#heart_king",
"#back", ...), drawn alone and clipped to its cell, so nothing from the
neighbouring cards shows.

The game stretches every picture to its 5:7 card shape. AisleRiot's themes are
mostly narrower than that, so each card is centred on a transparent 5:7 picture
instead of being stretched.

Needs librsvg and PyCairo with GObject introspection: on Arch,
python-gobject, python-cairo and librsvg; in MSYS2, mingw-w64-x86_64-python-gobject,
mingw-w64-x86_64-python-cairo and mingw-w64-x86_64-librsvg.

Usage: tools/make_card_styles.py [cards-dir] [output-dir] [--width N]
       (defaults: cards, "build/Card Styles", 200 pixels wide)
"""

import argparse
import math
import os
import shutil
import subprocess
import sys

import cairo
import gi

gi.require_version("Rsvg", "2.0")
from gi.repository import Rsvg  # noqa: E402

# Theme file -> the style's name in the Card Style menu.
THEMES = {
    "adler": "Adler",
    "anglo": "Anglo",
    "anglo_poker": "Anglo Poker",
    "atlasnye": "Atlasnye",
    "atlasnye_skat": "Atlasnye Skat",
    "Атласные": "Атласные",
    "clubkarte": "Clubkarte",
    "guyenne-classic": "Guyenne Classic",
    "l-&-h": "L & H",
    "minimum": "Minimum",
    "minimum_dark": "Minimum Dark",
    "mittelalter": "Mittelalter",
    "neoclassical": "Neoclassical",
    "neoclassical_4_color": "Neoclassical 4 Color",
    "ornamental": "Ornamental",
    "paris": "Paris",
    "pixelangelo": "Pixelangelo",
    "pixelangelo_compact": "Pixelangelo Compact",
    "plastic": "Plastic",
    "simplistic": "Simplistic",
    "swiss-XVII": "Swiss XVII",
    "tango_nuevo": "Tango Nuevo",
    "tarot": "Tarot",
    "tigullio": "Tigullio",
    "tragy": "Tragy",
    "XSkat": "XSkat",
}

# Themes that share a README with the theme they are a variant of.
README_OF = {"minimum_dark": "minimum", "neoclassical_4_color": "neoclassical"}

SUITS = [("club", "C"), ("diamond", "D"), ("heart", "H"), ("spade", "S")]
RANKS = [("1", "A")] + [(str(r), str(r)) for r in range(2, 11)] + [("jack", "J"), ("queen", "Q"), ("king", "K")]
EXTRAS = [("joker_black", "joker_black"), ("joker_red", "joker_red"), ("back", "back")]

CARD_SHAPE = 5 / 7  # the game's card width / height


def cards_of(theme):
    """(svg node, output name, grid column, grid row) for every card."""
    for row, (suit, s) in enumerate(SUITS):
        for col, (rank, r) in enumerate(RANKS):
            yield f"#{suit}_{rank}", r + s, col, row
    for col, (node, name) in enumerate(EXTRAS):
        yield f"#{node}", name, col, 4


def render_theme(svg_path, out_dir, width):
    handle = Rsvg.Handle.new_from_file(svg_path)
    dim = handle.get_dimensions()  # natural size, as AisleRiot's ArSvg uses
    cell_w, cell_h = int(dim.width) / 13, int(dim.height) / 5
    # The card's picture inside a transparent 5:7 frame `width` pixels wide.
    frame_w, frame_h = width, round(width / CARD_SHAPE)
    scale = min(frame_w / cell_w, frame_h / cell_h)
    card_w, card_h = cell_w * scale, cell_h * scale
    left, top = (frame_w - card_w) / 2, (frame_h - card_h) / 2

    os.makedirs(out_dir, exist_ok=True)
    for node, name, col, row in cards_of(svg_path):
        if not handle.has_sub(node):
            sys.exit(f"{svg_path}: no {node}")
        surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, frame_w, frame_h)
        cr = cairo.Context(surface)
        cr.rectangle(math.floor(left), math.floor(top), math.ceil(card_w), math.ceil(card_h))
        cr.clip()
        cr.translate(left, top)
        cr.scale(scale, scale)
        cr.translate(-col * cell_w, -row * cell_h)
        handle.render_cairo_sub(cr, node)
        surface.flush()
        surface.write_to_png(os.path.join(out_dir, name + ".png"))
    return card_w / card_h


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("cards", nargs="?", default="cards")
    ap.add_argument("out", nargs="?", default=os.path.join("build", "Card Styles"))
    ap.add_argument("--width", type=int, default=200, help="card picture width in pixels")
    args = ap.parse_args()
    # Some titles aren't in the Windows console's code page.
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    oxipng = shutil.which("oxipng")
    for theme, title in THEMES.items():
        svg = os.path.join(args.cards, theme + ".svg")
        out = os.path.join(args.out, title)
        if os.path.isdir(out):
            shutil.rmtree(out)
        shape = render_theme(svg, out, args.width)
        readme = os.path.join(args.cards, "README." + README_OF.get(theme, theme))
        with open(readme, encoding="utf-8") as f:
            notes = f.read().strip()
        with open(os.path.join(out, "About this style.txt"), "w", encoding="utf-8-sig", newline="\r\n") as f:
            f.write(f"{title}\n{'=' * len(title)}\n\n"
                    f"The \"{theme}\" card theme from GNOME AisleRiot, as card pictures.\n"
                    "The SVG source and the licence texts named below are in the cards\n"
                    "folder of AisleRiot Solitaire for Windows' source code, and at\n"
                    "https://gitlab.gnome.org/GNOME/aisleriot/-/tree/master/cards\n\n"
                    f"{notes}\n")
        if oxipng:  # lossless; makes the installer smaller
            pngs = [os.path.join(out, n) for n in os.listdir(out) if n.endswith(".png")]
            subprocess.run([oxipng, "-q", "-o", "2", "--strip", "safe", *pngs], check=True)
        print(f"{title:22} card shape {shape:.3f}")


if __name__ == "__main__":
    main()

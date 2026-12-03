#!/usr/bin/env python3
"""Collect the toolbar and menu icons for the GNOME icon themes into res/icons.

AisleRiot takes its toolbar and menu icons from the desktop's icon theme by
their freedesktop names (src/ar-stock.c), plus its own "cards-deal" icon. This
copies the same icons, for this port's two GNOME themes:

  gnome    the full-colour GNOME icons (adwaita-icon-theme-legacy), with
           AisleRiot's own cards-deal and application icons
  adwaita  GNOME's current monochrome ("symbolic") icons (adwaita-icon-theme),
           drawn from their SVGs

Each icon is saved at 16, 24, 32 and 48 pixels as res/icons/THEME/NAME-SIZE.png,
and res/icons.rc lists them for the program (resource 2000 + theme * 100 +
icon * 4 + size, in the order of ICONS below, which matches main.cpp).

Needs MSYS2's adwaita-icon-theme and adwaita-icon-theme-legacy (in the ucrt64
or mingw64 tree), AisleRiot's source for its own icons, and librsvg with
PyCairo as for make_card_styles.py.

Usage: tools/make_icons.py ICON-THEMES-DIR AISLERIOT-SOURCE
       e.g. tools/make_icons.py /c/msys64/ucrt64/share/icons ../src
"""

import os
import shutil
import sys

import cairo
import gi

gi.require_version("Rsvg", "2.0")
from gi.repository import Rsvg  # noqa: E402

SIZES = [16, 24, 32, 48]

# Our icon, its full-colour name and its symbolic name. None: AisleRiot's own.
ICONS = [
    ("new", "document-new", "document-new"),
    ("restart", "view-refresh", "view-refresh"),
    ("select", None, None),  # AisleRiot's application icon
    ("undo", "edit-undo", "edit-undo"),
    ("redo", "edit-redo", "edit-redo"),
    ("deal", None, "media-playlist-shuffle"),  # AisleRiot's cards-deal
    ("hint", "dialog-information", "dialog-information"),
    ("leave-fullscreen", "view-restore", "view-restore"),
    ("fullscreen", "view-fullscreen", "view-fullscreen"),
    ("close", "window-close", "window-close"),
    ("open", "document-open", "document-open"),
    ("save", "document-save-as", "document-save-as"),
    ("help", "help-contents", "help-browser"),
    ("about", "help-about", "help-about"),
]
THEMES = ["gnome", "adwaita"]


def find(root, size_dir, name):
    base = os.path.join(root, size_dir)
    if not os.path.isdir(base):
        return None
    for ctx in sorted(os.listdir(base)):
        p = os.path.join(base, ctx, name)
        if os.path.isfile(p):
            return p
    return None


def scale_png(src, dst, size):
    """Copies a PNG, scaling it to `size` if it isn't already."""
    img = cairo.ImageSurface.create_from_png(src)
    if img.get_width() == size:
        shutil.copyfile(src, dst)
        return
    out = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size)
    cr = cairo.Context(out)
    s = size / img.get_width()
    cr.scale(s, s)
    cr.set_source_surface(img, 0, 0)
    cr.get_source().set_filter(cairo.FILTER_BEST)
    cr.paint()
    out.write_to_png(dst)


def best_png(candidates, size):
    """The exact size if there is one, else the smallest larger one."""
    have = {s: p for s, p in candidates if p}
    if size in have:
        return have[size]
    bigger = sorted(s for s in have if s > size)
    return have[bigger[0]] if bigger else have[max(have)]


def render_svg(src, dst, size):
    with open(src, encoding="utf-8") as f:
        svg = f.read()
    # Older symbolic icons are drawn in gray for GTK to recolour; use the
    # colour the current ones are drawn in.
    for gray in ("#bebebe", "#bdbdbd"):
        svg = svg.replace(gray, "#2e3436")
    handle = Rsvg.Handle.new_from_data(svg.encode("utf-8"))
    out = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size)
    cr = cairo.Context(out)
    vp = Rsvg.Rectangle()
    vp.x, vp.y, vp.width, vp.height = 0, 0, size, size
    handle.render_document(cr, vp)
    out.write_to_png(dst)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    themes_dir, ar_src = sys.argv[1], sys.argv[2]
    legacy = os.path.join(themes_dir, "AdwaitaLegacy")
    symbolic = os.path.join(themes_dir, "Adwaita", "symbolic")
    ar_icons = os.path.join(ar_src, "data", "icons")
    here = os.path.dirname(os.path.abspath(__file__))
    res = os.path.join(here, "..", "res")
    rc = ["// Made by tools/make_icons.py. The toolbar and menu icons of the GNOME icon themes."]
    for t, theme in enumerate(THEMES):
        out_dir = os.path.join(res, "icons", theme)
        os.makedirs(out_dir, exist_ok=True)
        for i, (ours, colour, mono) in enumerate(ICONS):
            for z, size in enumerate(SIZES):
                dst = os.path.join(out_dir, f"{ours}-{size}.png")
                if theme == "gnome":
                    if colour:
                        cands = [(s, find(legacy, f"{s}x{s}", colour + ".png")) for s in (16, 22, 24, 32, 48)]
                    else:
                        what = "gnome-aisleriot" if ours == "select" else "cards-deal"
                        kind = "apps" if ours == "select" else "actions"
                        cands = [(s, os.path.join(ar_icons, f"hicolor_{kind}_{s}x{s}_{what}.png")) for s in (16, 22, 24, 32, 48)]
                        cands = [(s, p if os.path.isfile(p) else None) for s, p in cands]
                    scale_png(best_png(cands, size), dst, size)
                else:
                    if mono:
                        src = None
                        for ctx in sorted(os.listdir(symbolic)):
                            p = os.path.join(symbolic, ctx, mono + "-symbolic.svg")
                            if os.path.isfile(p):
                                src = p
                                break
                    else:
                        src = os.path.join(ar_icons, "hicolor_apps_symbolic_gnome-aisleriot-symbolic.svg")
                    render_svg(src, dst, size)
                rel = f"icons/{theme}/{ours}-{size}.png"
                rc.append(f'{2000 + t * 100 + i * 4 + z} RCDATA "{rel}"')
        print(theme, "done")
    with open(os.path.join(res, "icons.rc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(rc) + "\n")


if __name__ == "__main__":
    main()

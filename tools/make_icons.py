#!/usr/bin/env python3
"""Collect the toolbar and menu icons of the icon themes into res/icons.

AisleRiot takes its toolbar and menu icons from the desktop's icon theme by
their freedesktop names (src/ar-stock.c), plus its own "cards-deal" icon. This
copies the same icons from these themes, each in a light and a dark set:

  gnome         Adwaita Legacy, GNOME's full-colour icons, with AisleRiot's own
                cards-deal and application icons. It has no dark set upstream;
                its shaded colour icons are used on dark toolbars too.
  adwaita       GNOME's current monochrome ("symbolic") icons, drawn from their
  adwaita-dark  SVGs in GNOME's dark ink (light toolbars) and in its light
                ink, #eeeeec (dark toolbars), as GTK recolours them.
  faenza        Faenza 1.3.1 and its Faenza-Dark variant (which inherits
  faenza-dark   Faenza for the icons it doesn't change).
  papirus       Papirus and Papirus-Dark. Papirus-Light's action icons are
  papirus-dark  Papirus's own, so the light set is taken from Papirus.

A name a theme doesn't have falls back as noted in res/icons/RESOLVED.md,
which this writes: AisleRiot's own cards-deal and application icons stand in
for themes without them.

Each icon is saved at 16, 24, 32 and 48 pixels as res/icons/SET/NAME-SIZE.png,
and res/icons.rc lists them for the program (resource 2000 + set * 100 +
icon * 4 + size, in the order of SETS and ICONS below, which match main.cpp).

Needs MSYS2's adwaita-icon-theme and adwaita-icon-theme-legacy (in the ucrt64
or mingw64 tree), the Faenza and Papirus themes (Debian's faenza-icon-theme
1.3.1 package; Papirus from github.com/PapirusDevelopmentTeam), AisleRiot's
source for its own icons, and librsvg with PyCairo as for
make_card_styles.py. The icon folders are searched for each theme by name.

Usage: tools/make_icons.py AISLERIOT-SOURCE ICONS-DIR [ICONS-DIR...]
       e.g. tools/make_icons.py ../src /c/msys64/ucrt64/share/icons \\
                ~/faenza/usr/share/icons ~/papirus-icon-theme
"""

import os
import re
import shutil
import sys

import cairo
import gi

gi.require_version("Rsvg", "2.0")
from gi.repository import Rsvg  # noqa: E402

SIZES = [16, 24, 32, 48]

# Our icon, its full-colour names (the first a theme has is used) and its
# symbolic name. An empty list or None: AisleRiot's own icon.
ICONS = [
    ("new", ["document-new"], "document-new"),
    ("restart", ["view-refresh"], "view-refresh"),
    ("select", ["gnome-aisleriot", "org.gnome.Aisleriot"], None),  # AisleRiot's application icon
    ("undo", ["edit-undo"], "edit-undo"),
    ("redo", ["edit-redo"], "edit-redo"),
    ("deal", ["cards-deal"], "media-playlist-shuffle"),  # AisleRiot's cards-deal
    ("hint", ["dialog-information"], "dialog-information"),
    ("leave-fullscreen", ["view-restore"], "view-restore"),
    ("fullscreen", ["view-fullscreen"], "view-fullscreen"),
    ("close", ["window-close"], "window-close"),
    ("open", ["document-open"], "document-open"),
    ("save", ["document-save-as"], "document-save-as"),
    ("help", ["help-contents", "help-browser"], "help-browser"),
    ("about", ["help-about"], "help-about"),
]

# The sets, in resource order, and the themes each is looked up in (the
# first theme that has an icon wins).
SETS = [
    ("gnome", None),
    ("adwaita", None),
    ("adwaita-dark", None),
    ("faenza", ["Faenza"]),
    ("faenza-dark", ["Faenza-Dark", "Faenza"]),
    ("papirus", ["Papirus"]),
    ("papirus-dark", ["Papirus-Dark", "Papirus"]),
]

# Every name in the theme comparison the icons were chosen from, checked in
# each theme for RESOLVED.md (edit-clear and media-playback-pause aren't used).
CHECKED = ["document-new", "view-refresh", "edit-undo", "edit-redo", "edit-clear", "media-playback-pause",
           "view-fullscreen", "view-restore", "dialog-information", "help-contents", "help-about", "cards-deal"]

SYMBOLIC_INKS = ("#2e3436", "#474747", "#bebebe", "#bdbdbd")
DARK_INK = "#eeeeec"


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


def render_svg(src, dst, size, ink=None):
    with open(src, encoding="utf-8") as f:
        svg = f.read()
    if ink is None:
        # Older symbolic icons are drawn in gray for GTK to recolour; use the
        # colour the current ones are drawn in.
        for gray in ("#bebebe", "#bdbdbd"):
            svg = svg.replace(gray, "#2e3436")
    elif ink:
        for gray in SYMBOLIC_INKS:
            svg = svg.replace(gray, ink)
        # Shapes with no colour of their own are black by default.
        svg = svg.replace("<svg ", f'<svg fill="{ink}" ', 1)
    handle = Rsvg.Handle.new_from_data(svg.encode("utf-8"))
    out = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size)
    cr = cairo.Context(out)
    vp = Rsvg.Rectangle()
    vp.x, vp.y, vp.width, vp.height = 0, 0, size, size
    handle.render_document(cr, vp)
    out.write_to_png(dst)


# ------------------------------------------------------------ any theme

def link_target(path):
    """Follows a symbolic link that was checked out as a small text file
    (git without symlink support), as Papirus's are on Windows."""
    for _ in range(8):
        if os.path.getsize(path) > 300:
            return path
        with open(path, "rb") as f:
            head = f.read()
        if head.startswith(b"<") or head.startswith(b"\x89PNG") or b"\n" in head.strip():
            return path
        nxt = os.path.normpath(os.path.join(os.path.dirname(path), head.decode("utf-8").strip()))
        if not os.path.isfile(nxt):
            return None
        path = nxt
    return path


SIZE_DIR = re.compile(r"^(\d+)(?:x\d+)?$")


def theme_index(theme_dir):
    """{name: [(nominal size, path, is_svg)]} for every icon in a theme;
    size 0 is "scalable"."""
    found = {}
    for root, _dirs, files in os.walk(theme_dir):
        size = None
        for part in os.path.relpath(root, theme_dir).replace("\\", "/").split("/"):
            m = SIZE_DIR.match(part)
            if m:
                size = int(m.group(1))
            elif part == "scalable":
                size = 0
            elif "@" in part:
                size = None
                break
        if size is None:
            continue
        for f in files:
            stem, ext = os.path.splitext(f)
            if ext not in (".png", ".svg"):
                continue
            p = link_target(os.path.join(root, f))
            if p:
                found.setdefault(stem, []).append((size, p, p.endswith(".svg")))
    return found


def pick(cands, size):
    """The file to draw a `size` icon from: the exact size, else the SVG
    nearest in size, else the nearest larger picture, else the largest."""
    exact = [c for c in cands if c[0] == size]
    if exact:
        return sorted(exact, key=lambda c: c[2])[0]  # PNG first: drawn for that size
    svgs = [c for c in cands if c[2]]
    if svgs:
        return min(svgs, key=lambda c: abs((c[0] or 48) - size))
    bigger = sorted((c for c in cands if c[0] > size), key=lambda c: c[0])
    return bigger[0] if bigger else max(cands, key=lambda c: c[0])


def locate(icon_dirs, name):
    for d in icon_dirs:
        p = os.path.join(d, name)
        if os.path.isdir(p):
            return p
    sys.exit(f"theme {name} not found in {', '.join(icon_dirs)}")


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    ar_src, icon_dirs = sys.argv[1], sys.argv[2:]
    legacy = locate(icon_dirs, "AdwaitaLegacy")
    symbolic = os.path.join(locate(icon_dirs, "Adwaita"), "symbolic")
    ar_icons = os.path.join(ar_src, "data", "icons")
    here = os.path.dirname(os.path.abspath(__file__))
    res = os.path.join(here, "..", "res")
    indexes = {}

    def ar_own(ours):
        what = "gnome-aisleriot" if ours == "select" else "cards-deal"
        kind = "apps" if ours == "select" else "actions"
        cands = [(s, os.path.join(ar_icons, f"hicolor_{kind}_{s}x{s}_{what}.png")) for s in (16, 22, 24, 32, 48)]
        return [(s, p if os.path.isfile(p) else None) for s, p in cands], f"AisleRiot's own {what}"

    def lookup(themes, names):
        """(theme, name, candidates) for the first of `names` in `themes`."""
        for theme in themes:
            if theme not in indexes:
                indexes[theme] = theme_index(locate(icon_dirs, theme))
            for n in names:
                if n in indexes[theme]:
                    return theme, n, indexes[theme][n]
        return None

    rc = ["// Made by tools/make_icons.py. The toolbar and menu icons of the icon themes."]
    report = ["# Where each icon came from", "",
              "Made by `tools/make_icons.py`. A name a theme lacks uses the fallback shown.", ""]
    missing = []
    for t, (out_name, themes) in enumerate(SETS):
        out_dir = os.path.join(res, "icons", out_name)
        os.makedirs(out_dir, exist_ok=True)
        report += [f"## {out_name}", "", "| Icon | Name | From |", "| --- | --- | --- |"]
        for i, (ours, colour, mono) in enumerate(ICONS):
            source = ""
            for z, size in enumerate(SIZES):
                dst = os.path.join(out_dir, f"{ours}-{size}.png")
                if out_name == "gnome":
                    if colour[0] in ("gnome-aisleriot", "cards-deal"):
                        cands, source = ar_own(ours)
                    else:
                        cands = [(s, find(legacy, f"{s}x{s}", colour[0] + ".png")) for s in (16, 22, 24, 32, 48)]
                        source = f"AdwaitaLegacy {colour[0]}"
                    scale_png(best_png(cands, size), dst, size)
                elif out_name.startswith("adwaita"):
                    ink = DARK_INK if out_name == "adwaita-dark" else None
                    if mono:
                        src = None
                        for ctx in sorted(os.listdir(symbolic)):
                            p = os.path.join(symbolic, ctx, mono + "-symbolic.svg")
                            if os.path.isfile(p):
                                src = p
                                break
                        source = f"Adwaita {mono}-symbolic"
                    else:
                        src = os.path.join(ar_icons, "hicolor_apps_symbolic_gnome-aisleriot-symbolic.svg")
                        source = "AisleRiot's own gnome-aisleriot-symbolic"
                    render_svg(src, dst, size, ink)
                else:
                    hit = lookup(themes, colour)
                    if hit:
                        theme, name, cands = hit
                        size_, path, is_svg = pick(cands, size)
                        if is_svg:
                            render_svg(path, dst, size, ink="")  # no recolouring
                        else:
                            scale_png(path, dst, size)
                        source = f"{theme} {name}"
                    else:
                        cands, own = ar_own(ours)
                        scale_png(best_png(cands, size), dst, size)
                        source = f"**missing**, fallback: {own}"
                        if z == 0:
                            missing.append(f"{out_name}: {colour[0]} -> {own}")
                rel = f"icons/{out_name}/{ours}-{size}.png"
                rc.append(f'{2000 + t * 100 + i * 4 + z} RCDATA "{rel}"')
            names = (mono + "-symbolic" if mono else "-") if out_name.startswith("adwaita") else " / ".join(colour)
            report.append(f"| {ours} | {names} | {source} |")
        report.append("")
        print(out_name, "done")

    report += ["## The names in the theme comparison", "",
               "| Name | " + " | ".join(t for t in ("AdwaitaLegacy", "Faenza", "Faenza-Dark", "Papirus", "Papirus-Dark")) + " |",
               "| --- |" + " --- |" * 5]
    for n in CHECKED:
        row = [n]
        row.append("yes" if any(find(legacy, f"{s}x{s}", n + ".png") for s in (16, 24, 48)) else "no")
        for themes in (["Faenza"], ["Faenza-Dark", "Faenza"], ["Papirus"], ["Papirus-Dark", "Papirus"]):
            hit = lookup(themes, [n])
            row.append(("yes" if hit[0] == themes[0] else f"from {hit[0]}") if hit else "no")
        report.append("| " + " | ".join(row) + " |")
    report += ["", "`cards-deal` is AisleRiot's own icon, so only AisleRiot ships it; every set uses AisleRiot's.",
               "`edit-clear` and `media-playback-pause` are checked but not used by this port."]

    with open(os.path.join(res, "icons.rc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(rc) + "\n")
    with open(os.path.join(res, "icons", "RESOLVED.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(report) + "\n")
    for m in missing:
        print("missing, using a fallback:", m)


if __name__ == "__main__":
    main()

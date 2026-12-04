# Toolbar and menu icons

Made by `tools/make_icons.py`; the program includes them as resources (`res/icons.rc`).
`RESOLVED.md` lists the file each icon was taken from and which names a theme
lacks. The licence texts are in `licenses/`.

- `gnome/`: the full-colour GNOME icons from adwaita-icon-theme-legacy 46.2, by the
  GNOME Project (https://www.gnome.org), licensed under either the GNU LGPL v3 or
  Creative Commons Attribution-Share Alike 3.0 United States
  (`licenses/AdwaitaLegacy-*.txt`). `select-*.png` and `deal-*.png` are GNOME
  AisleRiot's own application and cards-deal icons, from AisleRiot's source
  (`data/icons`), licensed under the GNU GPL 3 or later. Adwaita Legacy has no
  dark variant; these icons are used on dark toolbars and menus too.
- `adwaita/`, `adwaita-dark/`: GNOME's symbolic icons from adwaita-icon-theme 51.0,
  by the GNOME Project, under the same LGPL v3 or CC-BY-SA 3.0 terms, drawn as
  PNGs in GNOME's dark ink (#2e3436) and, for dark toolbars, its light ink
  (#eeeeec), as GTK recolours them. `select-*.png` is AisleRiot's symbolic
  application icon (GNU GPL 3 or later).
- `faenza/`, `faenza-dark/`: Faenza and Faenza-Dark from the Faenza icon theme 1.3.1,
  by Matthieu James, licensed under the GNU GPL 3 or later
  (`licenses/Faenza-copyright.txt`; the GPL 3 text is this project's `LICENSE`),
  as packaged by Debian (`faenza-icon-theme_1.3.1-5`). Faenza-Dark changes only
  some icons and takes the rest from Faenza.
- `papirus/`, `papirus-dark/`: Papirus and Papirus-Dark from papirus-icon-theme
  20260801 (commit 5f8b701), by the Papirus Development Team
  (`licenses/Papirus-AUTHORS.txt`), licensed under the GNU GPL 3
  (`licenses/Papirus-LICENSE.txt`). Papirus-Light's action icons are Papirus's
  own, so the light set comes from Papirus.

Neither Faenza nor Papirus has AisleRiot's `cards-deal` icon; their `deal-*.png`
are AisleRiot's own (GNU GPL 3 or later), as in the `gnome` set.

The Windows icons are drawn at run time from Windows' own icon font, and the
Painted icons by the program itself (`drawToolIcon` in `src/main.cpp`).

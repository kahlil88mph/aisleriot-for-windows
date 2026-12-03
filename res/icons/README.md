# Toolbar and menu icons

Made by `tools/make_icons.py`; the program includes them as resources (`res/icons.rc`).

- `gnome/`: the full-colour GNOME icons from adwaita-icon-theme-legacy 46.2, by the
  GNOME Project (https://www.gnome.org), licensed under either the GNU LGPL v3 or
  Creative Commons Attribution-Share Alike 3.0 United States. `select-*.png` and
  `deal-*.png` are GNOME AisleRiot's own application and cards-deal icons, from
  AisleRiot's source (`data/icons`), licensed under the GNU GPL 3 or later.
- `adwaita/`: GNOME's symbolic icons from adwaita-icon-theme 51.0, by the GNOME
  Project, under the same LGPL v3 or CC-BY-SA 3.0 terms, drawn as PNGs.
  `select-*.png` is AisleRiot's symbolic application icon (GNU GPL 3 or later).

The Windows icons are drawn at run time from Windows' own icon font, and the
Painted icons by the program itself (`drawToolIcon` in `src/main.cpp`).

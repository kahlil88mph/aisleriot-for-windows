# AisleRiot Solitaire for Windows

The games of [GNOME AisleRiot](https://gitlab.gnome.org/GNOME/aisleriot), rewritten
as a small native Win32 program that looks at home next to the games that come
with Windows 7.

**This is an unofficial port.** It is a separate rewrite in C++, with its own code
and built-in card art, and is not affiliated with or endorsed by the GNOME project. GNOME
AisleRiot itself does not ship a Windows version. Please report problems with
this port here, not to GNOME.

![Yukon with the Standard cards](docs/yukon-standard.png)

## Features

- **93 games**, from Accordion to Zebra (list below), including Klondike, FreeCell
  and Spider. The menu named after the game has AisleRiot's variations for the games
  that offer them, such as three-card deals in Klondike and one- or two-suit Spider.
- **AisleRiot's menus, toolbar and shortcuts:** *Game*, *View*, *Control*, the
  game's own menu and *Help*, laid out as in GNOME AisleRiot, with *Select Game...*,
  *Recently Played*, *Fullscreen*, *Click to Move* and AisleRiot's sounds.
- **Three built-in card styles:** Standard, Classic (flat, bold colours) and Glass
  (shaded, glossy). All the art is drawn by the program.
- **GNOME AisleRiot's 26 card themes**, from Adler to XSkat
  ([see them all](docs/aisleriot-card-styles.png)).
- **Change Appearance** (*Game > Change Appearance...*, **F7**), as in the Windows
  games: pick a card style, card back and background from pictures of each, and
  the icons and colours for the toolbar and menus.
- **Six icon themes:** Adwaita Legacy (AisleRiot's own icons on Linux: GNOME's
  full-colour icons and AisleRiot's cards-deal icon), Adwaita (GNOME's current
  monochrome icons), Faenza, Papirus, Windows (Windows 10 and 11's own icon
  font) and Painted (drawn by the program). Menus can show them too.
- **Light and dark:** with *Colours* set to *Automatic* the title bar, menus,
  toolbar and status bar follow Windows 10 and 11's app mode (*Settings >
  Personalisation > Colours*), changing as soon as Windows does, and each icon
  theme switches to its dark set: Papirus-Dark, Faenza-Dark, Adwaita's light
  ink. Adwaita Legacy has no dark set, so its full-colour icons are used on both.
  *Light* and *Dark* fix the choice. Menus turn dark on Windows 10 1809 and later;
  before that, and on Windows 7 and 8, *Automatic* is always light.

  ![The Game menu in dark mode with the Faenza icons](docs/dark-mode-faenza.png)
- **Cards sized to fill the window.** Long columns close up to fit, face-down
  cards first, instead of the cards being made small to leave room for them.
- **Your own card pictures:** *Add Card Pictures...* in Change Appearance makes a
  folder for 52 card pictures (PNG, BMP, GIF or JPEG), and it appears there as a
  style.
- **81 languages**, using GNOME AisleRiot's translations (see below).
- Four card backs and five table colours.
- Undo and redo, hints, auto-move to foundations, and statistics for each game.
- Saves the game in progress when you quit, and *Game > Save Game As...* keeps as
  many games as you like in your Saved Games folder (`Saved Games\AisleRiot`).
  Open them again with *Game > Open Saved Game...*, or by double-clicking them.
- Shows up in the Windows 7 Games Explorer, and in Start > All Programs > Games.
- One small exe with no dependencies. It runs on Windows 7, 8, 10 and 11, in
  32-bit and 64-bit builds.

| Classic | Glass |
| --- | --- |
| ![Canfield with the Classic cards](docs/canfield-classic.png) | ![Triple Peaks with the Glass cards](docs/triplepeaks-glass.png) |

Every card in each style: [Standard](docs/cards-standard.png),
[Classic](docs/cards-classic.png), [Glass](docs/cards-glass.png).

## AisleRiot's card themes

The installer adds GNOME AisleRiot's own card themes as picture styles, in a
`Card Styles` folder next to `AisleRiot.exe`: Adler, Anglo, Anglo Poker,
Atlasnye, Atlasnye Skat, Атласные, Clubkarte, Guyenne Classic, L & H, Minimum,
Minimum Dark, Mittelalter, Neoclassical, Neoclassical 4 Color, Ornamental,
Paris, Pixelangelo, Pixelangelo Compact, Plastic, Simplistic, Swiss XVII,
Tango Nuevo, Tarot, Tigullio, Tragy and XSkat.

![A few cards from each of AisleRiot's card themes](docs/aisleriot-card-styles.png)

`tools/make_card_styles.py` makes them from the SVG themes in [`cards`](cards),
copied from [AisleRiot's source](https://gitlab.gnome.org/GNOME/aisleriot/-/tree/master/cards)
(commit `51e1d77`). It cuts each card out of the theme the way AisleRiot does, and
centres cards that are narrower or wider than this port's 5:7 card on a
transparent background rather than stretching them. Each theme keeps its own
licence (GPL 3, LGPL 2.1 or 3, or public domain, some with CC-BY scans); see the
theme's `README` in `cards`, also installed as *About this style.txt* in its folder.

## Install

Download `AisleRiot-Setup-1.0.2.exe` from the
[Releases](../../releases) page and run it. It installs the 64-bit or 32-bit
build to match your Windows, and upgrades an earlier version in place, keeping
your statistics and settings.

## How to play

Drag cards to move them, or turn on *Control > Click to Move* to click a card and
then the place it should go. Double-click a card to send it to a foundation, or
right-click to send every card that can go. *Help* has the rules of the current
game, under its name.

The menus follow GNOME AisleRiot's:

| Menu | Items |
| --- | --- |
| Game | New, Restart, Statistics, Select Game..., Recently Played; Open Saved Game..., Save Game As...; Change Appearance...; Close |
| View | Fullscreen, Toolbar, Statusbar; Language |
| Control | Undo Move, Redo Move, Deal, Hint, Move Cards to Foundations; Click to Move, Sound |
| *(the game's name)* | the game's options |
| Help | Contents, *(the game's name)*, Keyboard Shortcuts, About |

Open and Save, Change Appearance, Language and Move Cards to Foundations are
this version's own; the rest are AisleRiot's, as are their shortcuts: **Ctrl+N** new
game, **Ctrl+O** select game, **Ctrl+Z** and **Ctrl+Shift+Z** undo and redo,
**Ctrl+D** deal, **Ctrl+H** hint, **F11** fullscreen, **F1** help, **Shift+F1** help
for this game and **Ctrl+W** close. **F3** moves cards to the foundations,
**Ctrl+S** saves, **Ctrl+Shift+O** opens a saved game and **F7** changes the appearance. The Windows games' **F2**,
**H**, **Ctrl+Y** and **F4** work too.

## Adding card pictures

*Add Card Pictures...* in *Game > Change Appearance* opens
`%APPDATA%\AisleRiot\Card Styles`. Make a folder there; the folder's name is
the style's name. Put one picture per card in it, named by rank and suit:

```
AC 2C 3C ... 10C JC QC KC     clubs
AD ... KD                     diamonds
AH ... KH                     hearts
AS ... KS                     spades
```

Optional extras are `back` (otherwise your chosen card back is used) and
`joker_black` and `joker_red`. A folder named `Card Styles` next to
`AisleRiot.exe` works as well, which is handy for installing styles for
every user.

## Languages

The game starts in Windows' display language when there is a translation for
it, and *View > Language* changes it. The translations come from GNOME
AisleRiot's translators: the game names, the game options and most of the
menus, dialogs and status bar. Text this port added that AisleRiot doesn't
have, such as the game rules in *Help*, saved games, card styles and the
colour names, is still in English.

To update the translations from a newer AisleRiot, run
`python tools/make_translations.py PATH/TO/aisleriot/po` and rebuild.

## Building

You need [MSYS2](https://www.msys2.org/) with the MinGW toolchains and NSIS:

```sh
pacman -S mingw-w64-x86_64-gcc mingw-w64-i686-gcc mingw-w64-x86_64-nsis \
  mingw-w64-x86_64-python-gobject mingw-w64-x86_64-python-cairo mingw-w64-x86_64-librsvg
./build.sh            # both builds, the card styles and the installer
./build.sh x64        # or just one part: x64, x86, styles, or installer
```

The output goes to `build/x64/AisleRiot.exe`, `build/x86/AisleRiot.exe`,
`build/Card Styles` and `build/AisleRiot-Setup-1.0.2.exe`. The card styles are made
once and kept; `./build.sh styles` makes them again. They can also be made on
Linux, with `python-gobject`, `python-cairo` and `librsvg` installed.

The icon themes' icons are kept in `res/icons` (see its README for their
licences, and `RESOLVED.md` for which file each icon came from).
`tools/make_icons.py` collects them again from the themes and AisleRiot's
source. In MSYS2 the GNOME themes are `mingw-w64-ucrt-x86_64-adwaita-icon-theme`
and `mingw-w64-ucrt-x86_64-adwaita-icon-theme-legacy`; Faenza is Debian's
`faenza-icon-theme_1.3.1-5_all.deb` (unpacked), and Papirus a checkout of
[papirus-icon-theme](https://github.com/PapirusDevelopmentTeam/papirus-icon-theme)
(tag `20260801`):

```sh
/c/msys64/mingw64/bin/python3 tools/make_icons.py PATH/TO/aisleriot /c/msys64/ucrt64/share/icons \
    PATH/TO/faenza/usr/share/icons PATH/TO/papirus-icon-theme
```

The exe also has some command-line tools for testing:

| Command | What it does |
| --- | --- |
| `--selftest OUT.txt [DEALS]` | Plays every game and option with a simple automatic player and checks the rules hold |
| `--savetest DIR` | Saves and reopens a game of every kind through the saved-game file code |
| `--menus LOCALE OUT.txt` | Writes out the menus as built in a language, to check translations |
| `--uitest OUT.txt` | Checks the menus' rules, that every icon theme draws all its icons light and dark, the light/dark choice, and plays moves through the mouse code, with Click to Move and by dragging |
| `--fittest OUT.txt` | Plays every game at three window sizes and reports the card size and how far its columns close up |
| `--icons DIR` | Saves the program's icon at each size, and every icon theme's toolbar and menu icons, light and dark |
| `--render GAME SEED OUT.png [W H [STEPS [STYLE [BACK [FELT]]]]]` | Saves a picture of a deal |
| `--cards STYLE OUT.png [CARDW]` | Saves a sheet of every card in a style |

## The games

Accordion, Aces Up, Agnes, Athena, Auld Lang Syne, Aunt Mary, Australian
Patience, Backbone, Baker's Dozen, Baker's Game, Bear River, Beleaguered Castle,
Block Ten, Bristol, Camelot, Canfield, Carpet, Chessboard, Clock, Cover, Cruel,
Diamond Mine, Doublets, Eagle Wing, Easthaven, Eight Off, Elevator, Eliminator,
Escalator, First Law, Fortress, Fortunes, Forty Thieves, Fourteen, FreeCell, Gaps, Gay
Gordons, Giant, Glenwood, Gold Mine, Golf, Gypsy, Hamilton, Helsinki, Hopscotch,
Isabel, Jamestown, Jumbo, Kansas, King Albert, King's Audience, Klondike, Labyrinth, Lady
Jane, Maze, Monte Carlo, Napoleon's Tomb, Neighbor, Odessa, Osmosis, Peek, Pile
On, Plait, Poker, Pyramid, Quatorze, Royal East, Saratoga, Scorpion, Scuffle,
Seahaven Towers, Sir Tommy, Spider, Spider Three Decks, Spiderette, Straight Up, Streets
and Alleys, Ten Across, Terrace, Thieves, Thirteen, Thumb and Pouch, Treize,
Triple Peaks, Union Square, Valentine, Wall, Westhaven, Whitehead, Will o' the
Wisp, Yield, Yukon, Zebra.

## License

AisleRiot Solitaire for Windows is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version. See [LICENSE](LICENSE).

The game rules follow GNOME AisleRiot, which is also licensed under the GNU GPL.
The card themes in [`cards`](cards) are GNOME AisleRiot's, each under the licence
in its `README` file there, and the sounds in [`res/sounds`](res/sounds) are
AisleRiot's too (GNU GPL).
AisleRiot is the name of the GNOME project's game; this port uses it to say
which games it plays.

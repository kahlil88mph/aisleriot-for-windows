#!/usr/bin/env python3
"""Build src/translations.cpp from GNOME AisleRiot's translations.

AisleRiot Solitaire for Windows has its own interface text, but much of it
says the same as AisleRiot's: the game names, the game options, the menus
and the status bar. This script takes those strings from AisleRiot's .po
files and writes them out as a table the program can use.

Usage:  python tools/make_translations.py PATH/TO/aisleriot/po

Run it again when AisleRiot's translations change, and commit the result.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, '..', 'src')

# Our English text -> (AisleRiot's English text, how to use it).
#   menu  : a menu item; AisleRiot's "_" mnemonic becomes "&", and our
#           shortcut key (after a tab) is kept.
#   plain : text without a mnemonic.
#   label : a status bar label; a space is kept after it.
UI = {
    # The menus, which follow AisleRiot's (see buildMenu in main.cpp).
    '&Game': ('_Game', 'menu'),
    '&View': ('_View', 'menu'),
    '&Control': ('_Control', 'menu'),
    '&Help': ('_Help', 'menu'),
    '&New\tCtrl+N': ('_New', 'menu'),
    '&Restart': ('_Restart', 'menu'),
    'S&tatistics': ('S_tatistics', 'menu'),
    '&Select Game...\tCtrl+O': ('_Select Game…', 'menu'),
    '&Recently Played': ('_Recently Played', 'menu'),
    '&Fullscreen\tF11': ('_Fullscreen', 'menu'),
    '&Toolbar': ('_Toolbar', 'menu'),
    '&Statusbar': ('_Statusbar', 'menu'),
    '&Card Style': ('_Card Style', 'menu'),
    '&Undo Move\tCtrl+Z': ('_Undo Move', 'menu'),
    '&Redo Move\tCtrl+Shift+Z': ('_Redo Move', 'menu'),
    '&Deal\tCtrl+D': ('_Deal', 'menu'),
    '&Hint\tCtrl+H': ('_Hint', 'menu'),
    '&Click to Move': ('_Click to Move', 'menu'),
    '&Sound': ('_Sound', 'menu'),
    '&Contents\tF1': ('_Contents', 'menu'),
    '&Keyboard Shortcuts': ('_Keyboard Shortcuts', 'menu'),
    'Keyboard Shortcuts': ('_Keyboard Shortcuts', 'plain'),
    # Select Game.
    'Select Game': ('Select Game', 'plain'),
    '&Select': ('_Select', 'menu'),
    # Toolbar tooltips.
    'Start a new game': ('Start a new game', 'plain'),
    'Restart the game': ('Restart the game', 'plain'),
    'Play a different game': ('Play a different game', 'plain'),
    'Undo the last move': ('Undo the last move', 'plain'),
    'Redo the undone move': ('Redo the undone move', 'plain'),
    'Deal next card or cards': ('Deal next card or cards', 'plain'),
    'Get a hint for your next move': ('Get a hint for your next move', 'plain'),
    'Leave Fullscreen': ('_Leave Fullscreen', 'plain'),
    'Statistics': ('Statistics', 'plain'),
    'Congratulations, you won!': ('Congratulations, you have won!', 'plain'),
    'There are no more moves.': ('There are no more moves', 'plain'),
    'New game': ('_New Game', 'plain'),
    'Restart this game': ('_Restart', 'plain'),
    'Undo moves': ('_Undo Move', 'plain'),
    'Time: ': ('Time:', 'label'),
    'Stock: ': ('Stock left:', 'label'),
    'Redeals left: ': ('Redeals left:', 'label'),
    'Base: ': ('Base Card: ', 'label'),
    'Reserve: ': ('Reserve left:', 'label'),
    'Score: ': ('Score:', 'label'),
    'Cards left: ': ('Cards remaining: ~a', 'label'),
    'Games played:': ('Total:', 'plain'),
    'Games won:': ('Wins:', 'plain'),
    'Best time:': ('Best:', 'plain'),
    # Game options.
    'Three card deals': ('Three card deals', 'plain'),
    'Single card deals': ('Single card deals', 'plain'),
    'No redeals': ('No redeals', 'plain'),
    'Unlimited redeals': ('Unlimited redeals', 'plain'),
    'Four Suits': ('Four Suits', 'plain'),
    'Two Suits': ('Two Suits', 'plain'),
    'One Suit': ('One Suit', 'plain'),
}

# Game names: AisleRiot spells a few differently.
GAME_SPELLING = {
    "Baker's Dozen": 'Bakers Dozen',
    "Baker's Game": 'Bakers Game',
    "King's Audience": 'Kings Audience',
    "Napoleon's Tomb": 'Napoleons Tomb',
    'Pile On': 'Pileon',
    'Seahaven Towers': 'Seahaven',
    'Streets and Alleys': 'Streets And Alleys',
    'Thumb and Pouch': 'Thumb And Pouch',
    "Will o' the Wisp": 'Will O The Wisp',
    'FreeCell': 'Freecell',
}

# .po names that aren't worth offering: English variants and Shavian.
SKIP = {'en_CA', 'en_GB', 'en@shaw'}

# .po name -> Windows locale name.
LOCALE = {
    'ca@valencia': 'ca-ES-valencia',
    'sr@latin': 'sr-Latn',
    'sr': 'sr-Cyrl',
    'pt_BR': 'pt-BR',
    'zh_CN': 'zh-CN',
    'zh_HK': 'zh-HK',
    'zh_TW': 'zh-TW',
    'bn_IN': 'bn-IN',
}

MIN_STRINGS = 40  # leave out translations with fewer strings than this


def game_names():
    names = []
    for path in glob.glob(os.path.join(SRC, 'games*.cpp')):
        text = open(path, encoding='utf-8').read()
        names += re.findall(r'\{L"([^"]+)", make<', text)
    return sorted(set(names))


def unquote(parts):
    s = ''.join(parts)
    return (s.replace('\\n', '\n').replace('\\t', '\t').replace('\\"', '"')
            .replace('\\\\', '\\'))


def read_po(path):
    """msgid -> msgstr, leaving out fuzzy, untranslated and plural entries."""
    out = {}
    text = open(path, encoding='utf-8').read()
    for block in text.split('\n\n'):
        if '#, fuzzy' in block or 'msgid_plural' in block or 'msgctxt' in block:
            continue
        m = re.search(r'^msgid ((?:".*"\n?)+)^msgstr ((?:".*"\n?)+)', block, re.M)
        if not m:
            continue
        mid = unquote(re.findall(r'"(.*)"', m.group(1)))
        mstr = unquote(re.findall(r'"(.*)"', m.group(2)))
        if mid and mstr:
            out[mid] = mstr
    return out


def strip_mnemonic(s):
    s = re.sub(r'\s*\(_[^)]\)', '', s)  # "游戏(_G)"
    return s.replace('_', '')


def adapt(ours, kind, theirs):
    t = theirs.strip()
    if t.endswith('…') or t.endswith('...'):
        t = t.rstrip('.…').rstrip()
    if kind == 'menu':
        t = t.replace('&', '&&')
        t = re.sub(r'\(_([^)])\)', r'(&\1)', t)
        t = t.replace('_', '&', 1).replace('_', '')
        if ours.split('\t')[0].endswith('...'):  # Windows writes "..." after items that open a dialog
            t += '...'
        if '\t' in ours:
            t += ours[ours.index('\t'):]
        return t
    t = strip_mnemonic(t)
    if kind == 'label':
        t = t.replace('~a', '').replace('%s', '').strip()
        t += ' '
    return t


def c_string(s):
    b = s.encode('utf-8')
    out = '"'
    for ch in b:
        if ch == 0x22:
            out += '\\"'
        elif ch == 0x5C:
            out += '\\\\'
        elif ch == 0x0A:
            out += '\\n'
        elif ch == 0x09:
            out += '\\t'
        elif 0x20 <= ch < 0x7F:
            out += chr(ch)
        else:
            out += '\\%03o' % ch
    return out + '"'


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    wanted = {k: v for k, v in UI.items()}
    for name in game_names():
        wanted[name] = (GAME_SPELLING.get(name, name), 'plain')
    langs = []
    for path in sorted(glob.glob(os.path.join(sys.argv[1], '*.po'))):
        code = os.path.basename(path)[:-3]
        if code in SKIP:
            continue
        po = read_po(path)
        entries = []
        for ours, (theirs, kind) in sorted(wanted.items()):
            if theirs in po:
                tr = adapt(ours, kind, po[theirs])
                if tr and tr != ours:
                    entries.append((ours, tr))
        if len(entries) >= MIN_STRINGS:
            langs.append((LOCALE.get(code, code.replace('_', '-')), entries))
    lines = [
        '// Generated by tools/make_translations.py from GNOME AisleRiot\'s',
        '// translations (GNU GPL). Do not edit by hand.',
        '#include "translations.h"',
        '',
        'namespace {',
    ]
    for i, (loc, entries) in enumerate(langs):
        lines.append('const TrEntry L%d[] = {' % i)
        for ours, tr in entries:
            lines.append('    {%s, %s},' % (c_string(ours), c_string(tr)))
        lines.append('};')
    lines.append('}  // namespace')
    lines.append('')
    lines.append('const TrLanguage TR_LANGUAGES[] = {')
    for i, (loc, entries) in enumerate(langs):
        lines.append('    {"%s", L%d, %d},' % (loc, i, len(entries)))
    lines.append('};')
    lines.append('const int TR_LANGUAGE_COUNT = %d;' % len(langs))
    with open(os.path.join(SRC, 'translations.cpp'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    total = len(wanted)
    for loc, entries in langs:
        print('%-16s %3d of %d' % (loc, len(entries), total))
    print('%d languages' % len(langs))
    return 0


if __name__ == '__main__':
    sys.exit(main())

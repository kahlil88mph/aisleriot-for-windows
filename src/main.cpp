// AisleRiot Solitaire for Windows: the Win32 application shell.
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <knownfolders.h>
#include <gdiplus.h>
#include <uxtheme.h>
#include <vssym32.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "game.h"
#include "games.h"
#include "render.h"
#include "translations.h"

int GamesExplorer(bool install);  // gameux.cpp

namespace {

// The menus follow GNOME AisleRiot's (src/aisleriot-ui.xml): Game, View,
// Control, a menu named after the current game with its options, and Help.
// Items AisleRiot doesn't have (saved games, card backs, backgrounds,
// language, Move Cards to Foundations) sit where they fit best.
enum : int {
  ID_NEW = 100, ID_RESTART, ID_UNDO, ID_REDO, ID_HINT, ID_AUTOPLAY, ID_STATS, ID_EXIT, ID_HELP, ID_ABOUT,
  ID_ADD_STYLES, ID_APPEARANCE, ID_SAVE, ID_OPEN, ID_SELECT, ID_FULLSCREEN, ID_TOOLBAR, ID_STATUSBAR, ID_DEAL, ID_CLICKMOVE,
  ID_SOUND, ID_HELP_GAME, ID_SHORTCUTS, ID_LEAVE_FULLSCREEN, ID_RECENT0 = 150,
  ID_BACK0 = 200, ID_FELT0 = 220, ID_STYLE0 = 240, ID_GAME0 = 300,
  ID_OPTION0 = 400, ID_LANG0 = 420, ID_LANG_END = 520
};
const int MAX_OPTIONS = ID_LANG0 - ID_OPTION0;
const int MAX_RECENT = 5;  // as in AisleRiot
enum : UINT_PTR { TIMER_CLOCK = 1, TIMER_HINT = 2 };
enum : int { BTN_PLAY = 1001, BTN_RESTART, BTN_KEEP, BTN_RESET };
enum : int { IDD_SELECT_GAME = 100, IDC_GAME_LIST = 101 };  // app.rc
// Sounds, as in AisleRiot: a move or deal, a drop that didn't go anywhere,
// a win, and no more moves. WAVE resources in app.rc.
enum Sound : int { SND_CLICK = 201, SND_SLIDE, SND_VICTORY, SND_SPLAT };

const wchar_t* const APP_NAME = L"AisleRiot Solitaire";
const wchar_t* const REG_ROOT = L"Software\\AisleRiot for Windows";
const wchar_t* const BACK_NAMES[BACK_COUNT] = {L"&Blue", L"&Red", L"&Green", L"&Purple"};
const wchar_t* const FELT_NAMES[FELT_COUNT] = {L"&Green", L"&Blue", L"B&urgundy", L"&Slate",
                                                    L"&Classic Green"};
const wchar_t* const STYLE_LABELS[BUILTIN_STYLES] = {L"&Standard", L"&Classic", L"&Glass"};
const int MAX_IMAGE_STYLES = ID_GAME0 - ID_STYLE0 - BUILTIN_STYLES;
const wchar_t* const CONTROLS =
    L"Drag cards to move them, or turn on Control > Click to Move and click a card, then where it should go. "
    L"Double-click a card to send it to a foundation; right-click to send every card that can go.";

HINSTANCE hInst;
HWND hwnd, hStatus, hToolbar;
HMENU hMenu, hOptionsMenu, hLangMenu, hRecentMenu, hControlMenu, hHelpMenu;
bool showToolbar = true, showStatusbar = true, clickToMove = false, soundOn = false, fullscreen = false;
WINDOWPLACEMENT placeBeforeFullscreen = {};
int boardY = 0;  // the board's top, below the toolbar
const wchar_t* const SAVE_EXT = L"aisleriot";  // saved game files: *.aisleriot
std::wstring styleSetting = L"Standard";  // a built-in style name or a folder path
std::unique_ptr<Game> game;
int gameIdx = 0;
View view;
std::vector<Snapshot> undoStack, redoStack;
int movesMade = 0, elapsed = 0;
bool started = false, over = false;
int boardW = 0, boardH = 0;
HDC memDC = nullptr;
HBITMAP memBmp = nullptr, memOld = nullptr;
int memW = 0, memH = 0;
bool mouseDown = false, dragPending = false;
int downP = -1, downI = -1, downX = 0, downY = 0;
size_t hintCursor = 0;

int findGame(const std::wstring& s);
void checkLanguageMenu();
void syncToolbar();
std::wstring menuLabel(std::wstring s);
void rebuildRecentMenu();
void rebuildControlMenu();
void applyMenuIcons();

void playSound(Sound s) {
  if (soundOn && hInst) PlaySoundW(MAKEINTRESOURCEW(s), hInst, SND_RESOURCE | SND_ASYNC | SND_NODEFAULT);
}

// ------------------------------------------------------------ registry

std::wstring regPath(const std::wstring& sub) {
  return sub.empty() ? std::wstring(REG_ROOT) : std::wstring(REG_ROOT) + L"\\" + sub;
}

DWORD regGet(const std::wstring& sub, const wchar_t* name, DWORD def) {
  DWORD v = def, sz = sizeof v;
  if (RegGetValueW(HKEY_CURRENT_USER, regPath(sub).c_str(), name, RRF_RT_REG_DWORD, nullptr, &v, &sz) !=
      ERROR_SUCCESS)
    return def;
  return v;
}

void regSetRaw(const std::wstring& sub, const wchar_t* name, DWORD type, const void* data, DWORD size) {
  HKEY k;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, regPath(sub).c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) !=
      ERROR_SUCCESS)
    return;
  RegSetValueExW(k, name, 0, type, (const BYTE*)data, size);
  RegCloseKey(k);
}

void regSet(const std::wstring& sub, const wchar_t* name, DWORD v) { regSetRaw(sub, name, REG_DWORD, &v, sizeof v); }

void regSetStr(const wchar_t* name, const std::wstring& v) {
  regSetRaw(L"", name, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
}

std::wstring regGetStr(const wchar_t* name) {
  wchar_t buf[1024];
  DWORD sz = sizeof buf;
  if (RegGetValueW(HKEY_CURRENT_USER, REG_ROOT, name, RRF_RT_REG_SZ, nullptr, buf, &sz) != ERROR_SUCCESS) return L"";
  return buf;
}

std::vector<uint8_t> regGetBin(const wchar_t* name) {
  DWORD sz = 0;
  std::vector<uint8_t> d;
  if (RegGetValueW(HKEY_CURRENT_USER, REG_ROOT, name, RRF_RT_REG_BINARY, nullptr, nullptr, &sz) != ERROR_SUCCESS)
    return d;
  d.resize(sz);
  if (RegGetValueW(HKEY_CURRENT_USER, REG_ROOT, name, RRF_RT_REG_BINARY, nullptr, d.data(), &sz) != ERROR_SUCCESS)
    d.clear();
  else
    d.resize(sz);
  return d;
}

void regDelete(const wchar_t* name) {
  HKEY k;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_ROOT, 0, KEY_WRITE, &k) == ERROR_SUCCESS) {
    RegDeleteValueW(k, name);
    RegCloseKey(k);
  }
}

// ------------------------------------------------------------ statistics

struct Stats {
  DWORD played = 0, won = 0, best = 0, cur = 0, longest = 0;
};

std::wstring statsKey() { return std::wstring(L"Statistics\\") + gameList()[gameIdx].name; }

Stats loadStats() {
  Stats s;
  auto k = statsKey();
  s.played = regGet(k, L"Played", 0);
  s.won = regGet(k, L"Won", 0);
  s.best = regGet(k, L"BestTime", 0);
  s.cur = regGet(k, L"Streak", 0);
  s.longest = regGet(k, L"LongestStreak", 0);
  return s;
}

void saveStats(const Stats& s) {
  auto k = statsKey();
  regSet(k, L"Played", s.played);
  regSet(k, L"Won", s.won);
  regSet(k, L"BestTime", s.best);
  regSet(k, L"Streak", s.cur);
  regSet(k, L"LongestStreak", s.longest);
}

std::wstring fmtTime(int secs) {
  wchar_t b[32];
  if (secs >= 3600)
    swprintf(b, 32, L"%d:%02d:%02d", secs / 3600, secs / 60 % 60, secs % 60);
  else
    swprintf(b, 32, L"%d:%02d", secs / 60, secs % 60);
  return b;
}

std::wstring statsText(const Stats& s) {
  int pct = s.played ? (int)(s.won * 100 / s.played) : 0;
  return std::wstring(tr(L"Games played:")) + L"\t" + std::to_wstring(s.played) + L"\n" + tr(L"Games won:") +
         L"\t" + std::to_wstring(s.won) + L" (" + std::to_wstring(pct) + L"%)\n" + tr(L"Best time:") + L"\t" +
         (s.best ? fmtTime((int)s.best) : std::wstring(L"—")) +
         L"\n" + tr(L"Winning streak:") + L"\t" + std::to_wstring(s.cur) + L"\n" + tr(L"Longest streak:") + L"\t" + std::to_wstring(s.longest);
}

void recordResult(bool won) {
  Stats s = loadStats();
  ++s.played;
  if (won) {
    ++s.won;
    ++s.cur;
    s.longest = std::max(s.longest, s.cur);
    if (s.best == 0 || (DWORD)elapsed < s.best) s.best = (DWORD)std::max(1, elapsed);
  } else {
    s.cur = 0;
  }
  saveStats(s);
}

// ------------------------------------------------------------ UI helpers

int taskDialog(const std::wstring& title, const wchar_t* main, const std::wstring& content,
               std::vector<std::pair<int, const wchar_t*>> buttons, const wchar_t* footer = nullptr) {
  TASKDIALOGCONFIG c = {};
  c.cbSize = sizeof c;
  c.hwndParent = hwnd;
  c.hInstance = hInst;
  c.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION;
  c.pszWindowTitle = title.c_str();
  c.pszMainInstruction = main;
  c.pszContent = content.c_str();
  c.pszFooter = footer;
  std::vector<TASKDIALOG_BUTTON> bs;
  for (auto& b : buttons) bs.push_back({b.first, b.second});
  c.pButtons = bs.data();
  c.cButtons = (UINT)bs.size();
  c.nDefaultButton = bs.empty() ? IDOK : bs[0].nButtonID;
  if (bs.empty()) c.dwCommonButtons = TDCBF_OK_BUTTON;
  int pressed = IDCANCEL;
  if (FAILED(TaskDialogIndirect(&c, &pressed, nullptr, nullptr))) {
    MessageBoxW(hwnd, (std::wstring(main) + L"\n\n" + content).c_str(), title.c_str(), MB_OK);
    return IDCANCEL;
  }
  return pressed;
}

void invalidate() {
  if (hwnd) InvalidateRect(hwnd, nullptr, FALSE);
}

void updateStatus() {
  if (!hStatus || !game) return;
  std::wstring a = std::wstring(tr(game->name())) + L"  •  #" + std::to_wstring(game->seed);
  std::wstring b = tr(L"Time: ") + fmtTime(elapsed);
  std::wstring c = tr(L"Moves: ") + std::to_wstring(movesMade);
  std::wstring d = game->info();
  // The games' own labels, in the current language where there is one.
  for (const wchar_t* label : {L"Stock: ", L"Redeals left: ", L"Base: ", L"Reserve: ", L"Score: ", L"Cards left: "}) {
    size_t at = d.find(label);
    if (at != std::wstring::npos && tr(label) != label) d.replace(at, wcslen(label), tr(label));
  }
  SendMessageW(hStatus, SB_SETTEXTW, 0, (LPARAM)a.c_str());
  SendMessageW(hStatus, SB_SETTEXTW, 1, (LPARAM)b.c_str());
  SendMessageW(hStatus, SB_SETTEXTW, 2, (LPARAM)c.c_str());
  SendMessageW(hStatus, SB_SETTEXTW, 3, (LPARAM)d.c_str());
}

bool canUndo() { return !undoStack.empty() && !over; }
// A saved or resumed game has no undo history but can still be restarted.
bool canRestart() { return !over && (!undoStack.empty() || movesMade > 0); }
bool canRedo() { return !redoStack.empty() && !over; }
bool canDealNow() { return game && game->stock >= 0 && !over && game->canDeal(); }

// Enables and checks the menu items to match the game, as AisleRiot does:
// Restart only once there is a move to undo, Hint only while the game is on,
// and the game's options only before the first move.
void updateMenu() {
  if (!hMenu) return;
  auto enable = [](int id, bool on) { EnableMenuItem(hMenu, id, MF_BYCOMMAND | (on ? MF_ENABLED : MF_GRAYED)); };
  auto check = [](int id, bool on) { CheckMenuItem(hMenu, id, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED)); };
  checkLanguageMenu();
  enable(ID_UNDO, canUndo());
  enable(ID_REDO, canRedo());
  enable(ID_RESTART, canRestart());
  enable(ID_DEAL, canDealNow());
  enable(ID_HINT, game && !over);
  enable(ID_AUTOPLAY, game && !over);
  enable(ID_SAVE, game && !over);
  check(ID_FULLSCREEN, fullscreen);
  check(ID_TOOLBAR, showToolbar);
  check(ID_STATUSBAR, showStatusbar);
  check(ID_CLICKMOVE, clickToMove);
  check(ID_SOUND, soundOn);
  if (game)
    for (int k = 0; k < (int)game->optionNames().size() && k < MAX_OPTIONS; ++k) enable(ID_OPTION0 + k, !started);
  syncToolbar();
}

// Changes the text of the item at `pos` in `m`.
void setItemText(HMENU m, int pos, const std::wstring& text) {
  MENUITEMINFOW mi = {};
  mi.cbSize = sizeof mi;
  mi.fMask = MIIM_STRING;
  mi.dwTypeData = (LPWSTR)text.c_str();
  SetMenuItemInfoW(m, pos, TRUE, &mi);
}

const int OPTIONS_MENU_POS = 3, HELP_GAME_POS = 1;  // the game's menu on the bar; its item in Help

// The menu named after the current game lists its options, as AisleRiot's
// does; it is grayed out when the game has none.
void rebuildOptionsMenu() {
  if (!hOptionsMenu || !game) return;
  while (GetMenuItemCount(hOptionsMenu) > 0) DeleteMenu(hOptionsMenu, 0, MF_BYPOSITION);
  auto names = game->optionNames();
  int n = std::min((int)names.size(), MAX_OPTIONS);
  for (int k = 0; k < n; ++k) AppendMenuW(hOptionsMenu, MF_STRING, ID_OPTION0 + k, tr(names[k]));
  if (n > 0) CheckMenuRadioItem(hOptionsMenu, ID_OPTION0, ID_OPTION0 + n - 1, ID_OPTION0 + game->option, MF_BYCOMMAND);
  std::wstring name = menuLabel(tr(game->name()));
  setItemText(hMenu, OPTIONS_MENU_POS, name);
  EnableMenuItem(hMenu, OPTIONS_MENU_POS, MF_BYPOSITION | (n > 0 ? MF_ENABLED : MF_GRAYED));
  setItemText(hHelpMenu, HELP_GAME_POS, name + L"\tShift+F1");
  if (hwnd) DrawMenuBar(hwnd);
}

void clearSelection() {
  if (view.selSrc < 0) return;
  view.selSrc = view.selIdx = -1;
  invalidate();
}

void clearHint() {
  view.hintSrc = view.hintIdx = view.hintDst = -1;
  view.hintStock = false;
  if (hwnd) KillTimer(hwnd, TIMER_HINT);
}

uint32_t randomSeed() {
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  uint64_t x = (uint64_t)c.QuadPart ^ (GetTickCount64() << 21) ^ ((uint64_t)GetCurrentProcessId() << 40);
  x ^= x >> 33;
  x *= 0xff51afd7ed558ccdULL;
  x ^= x >> 33;
  return (uint32_t)(x % 999999) + 1;
}

// `opt` is the game option to play, or -1 for the one last chosen for this game.
void startGame(int idx, uint32_t seed, int opt = -1) {
  gameIdx = idx;
  game = gameList()[idx].make();
  int nopt = (int)game->optionNames().size();
  if (opt < 0) opt = (int)regGet(L"Options", gameList()[idx].name, (DWORD)game->defaultOption());
  game->option = nopt > 0 && opt >= 0 && opt < nopt ? opt : game->defaultOption();
  game->newDeal(seed);
  undoStack.clear();
  redoStack.clear();
  movesMade = elapsed = 0;
  started = over = false;
  hintCursor = 0;
  clearHint();
  view.drag.active = false;
  view.selSrc = view.selIdx = -1;
  mouseDown = dragPending = false;
  view.layout(*game, boardW, boardH);
  regSetStr(L"GameName", gameList()[idx].name);
  // Recently Played: this game first, then the others, at most five.
  std::wstring recent = gameList()[idx].name, old = regGetStr(L"RecentGames");
  int kept = 1;
  for (size_t at = 0; at <= old.size() && kept < MAX_RECENT;) {
    size_t end = std::min(old.find(L'|', at), old.size());
    std::wstring name = old.substr(at, end - at);
    if (!name.empty() && _wcsicmp(name.c_str(), gameList()[idx].name) != 0 && findGame(name) >= 0) {
      recent += L"|" + name;
      ++kept;
    }
    at = end + 1;
  }
  if (hwnd) regSetStr(L"RecentGames", recent);
  SetWindowTextW(hwnd, (std::wstring(APP_NAME) + L" – " + tr(game->name())).c_str());
  rebuildOptionsMenu();
  rebuildRecentMenu();
  rebuildControlMenu();
  updateMenu();
  updateStatus();
  invalidate();
}

void abandon() {
  if (started && !over) {
    recordResult(false);
    over = true;
  }
}

void newGame() {
  abandon();
  startGame(gameIdx, randomSeed());
}

void restartGame() {
  abandon();
  startGame(gameIdx, game->seed, game->option);
}

void checkEnd() {
  if (over) return;
  if (game->won()) {
    over = true;
    recordResult(true);
    playSound(SND_VICTORY);
    updateMenu();
    updateStatus();
    invalidate();
    UpdateWindow(hwnd);
    Stats s = loadStats();
    std::wstring text = tr(L"Time: ") + fmtTime(elapsed) + L"    " + tr(L"Moves: ") + std::to_wstring(movesMade) +
                        L"\n\n" +
                        statsText(s);
    int r = taskDialog(APP_NAME, tr(L"Congratulations, you won!"), text,
                       {{BTN_PLAY, tr(L"Play again")}, {IDCLOSE, tr(L"Close")}});
    if (r == BTN_PLAY) newGame();
    return;
  }
  if (!game->hasMoves()) {
    playSound(SND_SPLAT);
    int r = taskDialog(APP_NAME, tr(L"There are no more moves."),
                       tr(L"You can start a new game, try this deal again, or undo some moves."),
                       {{BTN_PLAY, tr(L"New game")}, {BTN_RESTART, tr(L"Restart this game")}, {BTN_KEEP, tr(L"Undo moves")}});
    if (r == BTN_PLAY)
      newGame();
    else if (r == BTN_RESTART)
      restartGame();
  }
}

template <class F>
void act(F f) {
  if (over) return;
  Snapshot before = game->save();
  if (!f()) return;
  undoStack.push_back(std::move(before));
  redoStack.clear();
  game->settle();
  ++movesMade;
  started = true;
  hintCursor = 0;
  clearHint();
  view.selSrc = view.selIdx = -1;
  playSound(SND_CLICK);
  updateMenu();
  updateStatus();
  invalidate();
  UpdateWindow(hwnd);
  checkEnd();
}

void undo() {
  if (undoStack.empty() || over) return;
  redoStack.push_back(game->save());
  game->restore(undoStack.back());
  undoStack.pop_back();
  ++movesMade;
  clearHint();
  view.selSrc = view.selIdx = -1;
  updateMenu();
  updateStatus();
  invalidate();
}

void redo() {
  if (redoStack.empty() || over) return;
  undoStack.push_back(game->save());
  game->restore(redoStack.back());
  redoStack.pop_back();
  ++movesMade;
  clearHint();
  view.selSrc = view.selIdx = -1;
  updateMenu();
  updateStatus();
  invalidate();
}

void autoplay() {
  act([] {
    bool any = false;
    for (bool moved = true; moved;) {
      moved = false;
      for (int p = 0; p < (int)game->piles.size(); ++p) {
        int f = game->foundationFor(p);
        if (f < 0) continue;
        game->applyMove({p, (int)game->piles[p].cards.size() - 1, f});
        game->settle();
        moved = any = true;
      }
    }
    return any;
  });
}

void dealCards() {
  if (!canDealNow()) return;
  act([] {
    game->deal();
    return true;
  });
}

void hint() {
  if (over) return;
  clearHint();
  auto ms = game->hintMoves();
  if (!ms.empty()) {
    const Move& m = ms[hintCursor++ % ms.size()];
    view.hintSrc = m.src;
    view.hintIdx = m.idx;
    view.hintDst = m.dst;
  } else if (game->canDeal()) {
    view.hintStock = true;
  } else {
    MessageBeep(MB_ICONASTERISK);
    return;
  }
  SetTimer(hwnd, TIMER_HINT, 1800, nullptr);
  invalidate();
}

void showStats() {
  for (;;) {
    int r = taskDialog(APP_NAME, (std::wstring(tr(gameList()[gameIdx].name)) + L" – " + tr(L"Statistics")).c_str(),
                       statsText(loadStats()), {{IDCLOSE, tr(L"Close")}, {BTN_RESET, tr(L"Reset")}});
    if (r != BTN_RESET) return;
    saveStats(Stats());
  }
}

// ------------------------------------------------------------ saved game

// A game in progress, as bytes: "AR", format 3, the game option, then the
// deal number, seconds played, moves made and the cards. Format 2 (version
// 1.0.1) had no option byte.
std::vector<uint8_t> packGame() {
  std::vector<uint8_t> d = {'A', 'R', 3, (uint8_t)game->option};
  auto u32 = [&d](uint32_t v) {
    for (int b = 0; b < 4; ++b) d.push_back((uint8_t)(v >> (8 * b)));
  };
  u32(game->seed);
  u32((uint32_t)elapsed);
  u32((uint32_t)movesMade);
  auto body = game->serialize();
  d.insert(d.end(), body.begin(), body.end());
  return d;
}

// Starts game `gi` from packGame() bytes; false (and nothing changed) if
// they don't make sense.
bool unpackGame(int gi, const std::vector<uint8_t>& d) {
  if (gi < 0 || d.size() < 16 || d[0] != 'A' || d[1] != 'R' || (d[2] != 2 && d[2] != 3)) return false;
  auto u32 = [&d](size_t at) {
    uint32_t v = 0;
    for (int b = 0; b < 4; ++b) v |= (uint32_t)d[at + b] << (8 * b);
    return v;
  };
  auto g = gameList()[gi].make();
  int opt = d[2] == 3 ? d[3] : (int)regGet(L"Options", gameList()[gi].name, (DWORD)g->defaultOption());
  if (opt >= std::max<int>(1, (int)g->optionNames().size())) return false;
  g->option = opt;
  g->newDeal(u32(4));
  std::vector<uint8_t> body(d.begin() + 16, d.end());
  if (!g->deserialize(body)) return false;
  startGame(gi, u32(4), opt);
  game->deserialize(body);
  elapsed = (int)u32(8);
  movesMade = (int)u32(12);
  started = true;
  updateMenu();
  updateStatus();
  invalidate();
  return true;
}

// The game in progress is kept in the registry when the program closes.
void saveInProgress() {
  if (!game || !started || over) {
    regDelete(L"SavedGame");
    return;
  }
  regSetStr(L"SavedGameName", gameList()[gameIdx].name);
  auto d = packGame();
  regSetRaw(L"", L"SavedGame", REG_BINARY, d.data(), (DWORD)d.size());
}

bool resumeSaved() {
  auto d = regGetBin(L"SavedGame");
  std::wstring name = regGetStr(L"SavedGameName");
  regDelete(L"SavedGame");
  regDelete(L"SavedGameName");
  return !name.empty() && unpackGame(findGame(name), d);
}

// ------------------------------------------------------------ saved game files

// A saved game file: "ARSG", file version 1, the game's name (UTF-16, with
// a 16-bit length), then packGame() bytes.
const char SAVE_MAGIC[4] = {'A', 'R', 'S', 'G'};

// Saved Games\AisleRiot, created if need be.
std::wstring savedGamesDir() {
  PWSTR p = nullptr;
  std::wstring dir;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, KF_FLAG_CREATE, nullptr, &p))) dir = p;
  CoTaskMemFree(p);
  if (dir.empty()) return dir;
  dir += L"\\AisleRiot";
  SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
  return dir;
}

bool writeSaveFile(const std::wstring& path) {
  std::vector<uint8_t> d(SAVE_MAGIC, SAVE_MAGIC + 4);
  d.push_back(1);
  std::wstring name = gameList()[gameIdx].name;
  d.push_back((uint8_t)(name.size() & 0xFF));
  d.push_back((uint8_t)(name.size() >> 8));
  for (wchar_t c : name) {
    d.push_back((uint8_t)(c & 0xFF));
    d.push_back((uint8_t)(c >> 8));
  }
  auto body = packGame();
  d.insert(d.end(), body.begin(), body.end());
  FILE* f = _wfopen(path.c_str(), L"wb");
  if (!f) return false;
  bool ok = fwrite(d.data(), 1, d.size(), f) == d.size();
  return fclose(f) == 0 && ok;
}

// Loads a saved game file into play. On failure, says why in `err`.
bool readSaveFile(const std::wstring& path, std::wstring& err) {
  FILE* f = _wfopen(path.c_str(), L"rb");
  if (!f) {
    err = L"The file could not be opened.";
    return false;
  }
  std::vector<uint8_t> d;
  uint8_t buf[4096];
  for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0 && d.size() < (1u << 20);) d.insert(d.end(), buf, buf + n);
  fclose(f);
  if (d.size() < 7 || !std::equal(SAVE_MAGIC, SAVE_MAGIC + 4, d.begin()) || d[4] != 1) {
    err = L"This is not an AisleRiot saved game.";
    return false;
  }
  size_t len = d[5] | (d[6] << 8), at = 7;
  if (d.size() < at + 2 * len) {
    err = L"This saved game is damaged.";
    return false;
  }
  std::wstring name;
  for (size_t k = 0; k < len; ++k, at += 2) name += (wchar_t)(d[at] | (d[at + 1] << 8));
  int gi = findGame(name);
  if (gi < 0) {
    err = L"This saved game is for \"" + name + L"\", which this version does not have.";
    return false;
  }
  abandon();
  if (!unpackGame(gi, std::vector<uint8_t>(d.begin() + at, d.end()))) {
    err = L"This saved game is damaged.";
    return false;
  }
  return true;
}

// Runs a Save or Open dialog that starts in Saved Games\AisleRiot.
std::wstring fileDialog(bool save) {
  std::wstring result;
  IFileDialog* dlg = nullptr;
  if (FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                              save ? IID_IFileSaveDialog : IID_IFileOpenDialog, (void**)&dlg)))
    return result;
  std::wstring filterName = L"AisleRiot saved games", filterSpec = std::wstring(L"*.") + SAVE_EXT;
  COMDLG_FILTERSPEC spec[] = {{filterName.c_str(), filterSpec.c_str()}};
  dlg->SetFileTypes(1, spec);
  dlg->SetDefaultExtension(SAVE_EXT);
  std::wstring dir = savedGamesDir();
  IShellItem* folder = nullptr;
  if (!dir.empty() && SUCCEEDED(SHCreateItemFromParsingName(dir.c_str(), nullptr, IID_IShellItem, (void**)&folder))) {
    dlg->SetDefaultFolder(folder);
    folder->Release();
  }
  if (save) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[32];
    swprintf(stamp, 32, L" %04d-%02d-%02d %02d.%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    dlg->SetFileName((std::wstring(game->name()) + stamp).c_str());
  }
  IShellItem* item = nullptr;
  PWSTR path = nullptr;
  if (SUCCEEDED(dlg->Show(hwnd)) && SUCCEEDED(dlg->GetResult(&item))) {
    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) result = path;
    CoTaskMemFree(path);
    item->Release();
  }
  dlg->Release();
  return result;
}

void saveGameAs() {
  if (!game || over) return;
  bool wasRunning = started;
  std::wstring path = fileDialog(true);
  if (path.empty()) return;
  if (!writeSaveFile(path))
    taskDialog(APP_NAME, L"The game could not be saved", L"Check that you can write to " + path + L".", {});
  started = wasRunning;
}

void openSavedGame(std::wstring path = L"") {
  if (path.empty()) path = fileDialog(false);
  if (path.empty()) return;
  std::wstring err;
  if (!readSaveFile(path, err)) taskDialog(APP_NAME, L"The saved game could not be opened", err, {});
}

// ------------------------------------------------------------ mouse

bool pressHandled = false;  // Click to Move: the press moved or deselected cards

// Click to Move, as AisleRiot does it: a click on cards that can be picked up
// selects them; a click on another pile (or on the card just under the
// selection, which some games need) moves them there, or beeps if they can't
// go. Clicking the selected card again deselects it.
void clickToMovePress(int p, int i) {
  pressHandled = false;
  if (view.selSrc >= 0 && p >= 0 && (p != view.selSrc || i + 1 == view.selIdx)) {
    Move m{view.selSrc, view.selIdx, p};
    if (game->canDrop(m.src, m.idx, m.dst)) {
      pressHandled = true;
      act([&] {
        game->applyMove(m);
        return true;
      });
      return;
    }
    if (p != view.selSrc) MessageBeep(MB_OK);
  }
  if (p >= 0 && p == view.selSrc && i == view.selIdx) {
    pressHandled = true;
    clearSelection();
    return;
  }
  if (p >= 0 && i >= 0 && game->canPick(p, i)) {
    view.selSrc = p;
    view.selIdx = i;
  } else {
    view.selSrc = view.selIdx = -1;
  }
  invalidate();
}

void onLDown(int x, int y) {
  clearHint();
  if (over) return;
  int p = -1, i = -1;
  if (!view.hit(*game, (float)x, (float)y, p, i)) p = i = -1;
  mouseDown = true;
  dragPending = false;
  downP = p;
  downI = i;
  downX = x;
  downY = y;
  SetCapture(hwnd);
  if (clickToMove) {
    clickToMovePress(p, i);
    return;
  }
  if (p >= 0 && i >= 0 && game->canPick(p, i)) {
    auto b = view.cardBoxes(*game, p);
    dragPending = true;
    view.drag.src = p;
    view.drag.idx = i;
    view.drag.gx = x - b[i].x;
    view.drag.gy = y - b[i].y;
    view.drag.mx = (float)x;
    view.drag.my = (float)y;
  }
  invalidate();
}

void onMove(int x, int y) {
  if (!mouseDown) return;
  if (dragPending && !view.drag.active && (std::abs(x - downX) > 3 || std::abs(y - downY) > 3)) view.drag.active = true;
  if (view.drag.active) {
    view.drag.mx = (float)x;
    view.drag.my = (float)y;
    invalidate();
  }
}

void onLUp(int x, int y) {
  if (!mouseDown) return;
  mouseDown = false;
  ReleaseCapture();
  if (view.drag.active) {
    view.drag.mx = (float)x;
    view.drag.my = (float)y;
    int dst = view.dropTarget(*game);
    view.drag.active = false;
    dragPending = false;
    Move m{view.drag.src, view.drag.idx, dst};
    if (dst >= 0)
      act([&] {
        game->applyMove(m);
        return true;
      });
    else
      playSound(SND_SLIDE);
    invalidate();
    return;
  }
  dragPending = false;
  if (downP < 0 || (clickToMove && pressHandled) || over) return;
  int p = -1, i = -1;
  if (!view.hit(*game, (float)x, (float)y, p, i) || p != downP) return;
  if (p == game->stock) {
    if (game->canDeal())
      act([] {
        game->deal();
        return true;
      });
    return;
  }
  act([&] { return game->click(p, i); });
}

void onDouble(int x, int y) {
  int p = -1, i = -1;
  if (!over && view.hit(*game, (float)x, (float)y, p, i) && i >= 0 &&
      i == (int)game->piles[p].cards.size() - 1) {
    int f = game->foundationFor(p);
    if (f >= 0) {
      act([&] {
        game->applyMove({p, i, f});
        return true;
      });
      return;
    }
  }
  onLDown(x, y);
}

// ------------------------------------------------------------ window

// ------------------------------------------------------------ card styles

std::wstring menuLabel(std::wstring s) {
  for (size_t at = 0; (at = s.find(L'&', at)) != std::wstring::npos; at += 2) s.insert(at, 1, L'&');
  return s;
}

std::wstring leafName(const std::wstring& path) { return path.substr(path.find_last_of(L'\\') + 1); }

std::wstring exeDir() {
  wchar_t p[MAX_PATH];
  DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
  std::wstring s(p, n);
  return s.substr(0, s.find_last_of(L'\\'));
}

// %APPDATA%\AisleRiot\Card Styles, where the player adds picture styles.
std::wstring userStylesDir() {
  wchar_t p[MAX_PATH];
  if (SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p) != S_OK) return L"";
  return std::wstring(p) + L"\\AisleRiot\\Card Styles";
}

// Picture styles: each complete folder in "Card Styles" next to the program
// or in the player's own folder.
std::vector<std::wstring> findImageStyles() {
  std::vector<std::wstring> out;
  for (const std::wstring& root : {exeDir() + L"\\Card Styles", userStylesDir()}) {
    if (root.empty()) continue;
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE) continue;
    do {
      if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
        std::wstring d = root + L"\\" + fd.cFileName;
        if (IsImageStyle(d)) out.push_back(d);
      }
    } while (FindNextFileW(f, &fd));
    FindClose(f);
  }
  std::sort(out.begin(), out.end(), [](const std::wstring& a, const std::wstring& b) {
    return _wcsicmp(leafName(a).c_str(), leafName(b).c_str()) < 0;
  });
  if ((int)out.size() > MAX_IMAGE_STYLES) out.resize(MAX_IMAGE_STYLES);
  return out;
}

// `s` is a built-in style's name or number, or a folder of card pictures.
bool applyStyle(View& v, const std::wstring& s, std::wstring* setting = nullptr) {
  for (int k = 0; k < BUILTIN_STYLES; ++k)
    if (_wcsicmp(s.c_str(), STYLE_NAMES[k]) == 0 || s == std::to_wstring(k)) {
      v.setStyle(k);
      if (setting) *setting = STYLE_NAMES[k];
      return true;
    }
  if (!v.setImageStyle(s)) return false;
  if (setting) *setting = s;
  return true;
}

const wchar_t* const STYLES_README =
    L"Card pictures for AisleRiot Solitaire\r\n"
    L"=====================================\r\n\r\n"
    L"To add a card style, make a folder here. The folder's name is the style's name in\r\n"
    L"Game > Change Appearance. Put one picture per card in it, named by rank and suit:\r\n\r\n"
    L"  AC 2C 3C 4C 5C 6C 7C 8C 9C 10C JC QC KC   (clubs)\r\n"
    L"  AD 2D ... KD   (diamonds)\r\n"
    L"  AH 2H ... KH   (hearts)\r\n"
    L"  AS 2S ... KS   (spades)\r\n\r\n"
    L"For example AS.png is the ace of spades and 10H.png is the ten of hearts.\r\n"
    L"Also, if you like:\r\n"
    L"  back                    the card back (otherwise your Card Back colour is used)\r\n"
    L"  joker_black, joker_red  the jokers (only a few games use them)\r\n\r\n"
    L"Pictures can be PNG, BMP, GIF or JPEG files. Each is stretched to the card's\r\n"
    L"shape (5 wide by 7 tall), so pictures of about that shape look best.\r\n";

void addCardStyles() {
  std::wstring dir = userStylesDir();
  if (dir.empty()) return;
  SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
  std::wstring readme = dir + L"\\How to add card styles.txt";
  if (GetFileAttributesW(readme.c_str()) == INVALID_FILE_ATTRIBUTES) {
    FILE* f = _wfopen(readme.c_str(), L"wb");
    if (f) {
      const wchar_t bom = 0xFEFF;  // UTF-16, for Notepad
      fwrite(&bom, sizeof bom, 1, f);
      fwrite(STYLES_README, sizeof(wchar_t), wcslen(STYLES_README), f);
      fclose(f);
    }
  }
  ShellExecuteW(hwnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// A language's name in that language, e.g. "français" or "português (Brasil)".
std::wstring languageName(const char* locale) {
  wchar_t w[LOCALE_NAME_MAX_LENGTH], name[128];
  MultiByteToWideChar(CP_UTF8, 0, locale, -1, w, LOCALE_NAME_MAX_LENGTH);
  bool region = strchr(locale, '-') != nullptr;
  wchar_t english[128] = L"";
  GetLocaleInfoEx(w, LOCALE_SENGLISHLANGUAGENAME, english, 128);
  if (wcsncmp(english, L"Unknown", 7) == 0) {  // a language Windows has no name for
    if (strcmp(locale, "ab") == 0) return L"Аԥсуа";
    return menuLabel(w);
  }
  if (GetLocaleInfoEx(w, region ? LOCALE_SNATIVEDISPLAYNAME : LOCALE_SNATIVELANGUAGENAME, name, 128) > 1) {
    name[0] = (wchar_t)(UINT_PTR)CharUpperW((LPWSTR)(UINT_PTR)name[0]);
    return menuLabel(name);
  }
  return menuLabel(w);
}

std::string languageSetting;  // "" = Windows default, "en", or a locale from TR_LANGUAGES

void checkLanguageMenu() {
  int sel = ID_LANG0;
  if (languageSetting == "en")
    sel = ID_LANG0 + 1;
  else
    for (int k = 0; k < TR_LANGUAGE_COUNT; ++k)
      if (languageSetting == TR_LANGUAGES[k].locale) sel = ID_LANG0 + 2 + k;
  CheckMenuRadioItem(hLangMenu, ID_LANG0, ID_LANG_END - 1, sel, MF_BYCOMMAND);
}

// Recently Played: the last five games, newest first.
void rebuildRecentMenu() {
  if (!hRecentMenu) return;
  while (GetMenuItemCount(hRecentMenu) > 0) DeleteMenu(hRecentMenu, 0, MF_BYPOSITION);
  std::wstring list = regGetStr(L"RecentGames");
  int n = 0;
  for (size_t at = 0; at <= list.size() && n < MAX_RECENT;) {
    size_t end = std::min(list.find(L'|', at), list.size());
    int gi = findGame(list.substr(at, end - at));
    if (gi >= 0) AppendMenuW(hRecentMenu, MF_STRING, ID_RECENT0 + n++, menuLabel(tr(gameList()[gi].name)).c_str());
    at = end + 1;
  }
  if (n == 0 && game) AppendMenuW(hRecentMenu, MF_STRING, ID_RECENT0, menuLabel(tr(game->name())).c_str());
}

// The game in Recently Played at `pos`, or -1.
int recentGame(int pos) {
  std::wstring list = regGetStr(L"RecentGames");
  int n = 0;
  for (size_t at = 0; at <= list.size();) {
    size_t end = std::min(list.find(L'|', at), list.size());
    int gi = findGame(list.substr(at, end - at));
    if (gi >= 0 && n++ == pos) return gi;
    at = end + 1;
  }
  return pos == 0 && game ? gameIdx : -1;
}

// Control: Deal is there only for games that deal from a stock, as in AisleRiot.
void rebuildControlMenu() {
  if (!hControlMenu) return;
  while (GetMenuItemCount(hControlMenu) > 0) DeleteMenu(hControlMenu, 0, MF_BYPOSITION);
  HMENU c = hControlMenu;
  AppendMenuW(c, MF_STRING, ID_UNDO, tr(L"&Undo Move\tCtrl+Z"));
  AppendMenuW(c, MF_STRING, ID_REDO, tr(L"&Redo Move\tCtrl+Shift+Z"));
  if (game && game->stock >= 0) AppendMenuW(c, MF_STRING, ID_DEAL, tr(L"&Deal\tCtrl+D"));
  AppendMenuW(c, MF_STRING, ID_HINT, tr(L"&Hint\tCtrl+H"));
  AppendMenuW(c, MF_STRING, ID_AUTOPLAY, tr(L"&Move Cards to Foundations\tF3"));
  AppendMenuW(c, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(c, MF_STRING, ID_CLICKMOVE, tr(L"&Click to Move"));
  AppendMenuW(c, MF_STRING, ID_SOUND, tr(L"&Sound"));
  applyMenuIcons();
}

void buildMenu() {
  hMenu = CreateMenu();

  HMENU g = CreatePopupMenu();
  AppendMenuW(g, MF_STRING, ID_NEW, tr(L"&New\tCtrl+N"));
  AppendMenuW(g, MF_STRING, ID_RESTART, tr(L"&Restart"));
  AppendMenuW(g, MF_STRING, ID_STATS, tr(L"S&tatistics"));
  AppendMenuW(g, MF_STRING, ID_SELECT, tr(L"&Select Game...\tCtrl+O"));
  hRecentMenu = CreatePopupMenu();
  rebuildRecentMenu();
  AppendMenuW(g, MF_POPUP, (UINT_PTR)hRecentMenu, tr(L"&Recently Played"));
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_OPEN, tr(L"&Open Saved Game...\tCtrl+Shift+O"));
  AppendMenuW(g, MF_STRING, ID_SAVE, tr(L"Save Game &As...\tCtrl+S"));
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_APPEARANCE, tr(L"Change A&ppearance...\tF7"));
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_EXIT, tr(L"&Close\tCtrl+W"));
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)g, tr(L"&Game"));

  HMENU v = CreatePopupMenu();
  AppendMenuW(v, MF_STRING, ID_FULLSCREEN, tr(L"&Fullscreen\tF11"));
  AppendMenuW(v, MF_STRING, ID_TOOLBAR, tr(L"&Toolbar"));
  AppendMenuW(v, MF_STRING, ID_STATUSBAR, tr(L"&Statusbar"));
  AppendMenuW(v, MF_SEPARATOR, 0, nullptr);
  hLangMenu = CreatePopupMenu();
  AppendMenuW(hLangMenu, MF_STRING, ID_LANG0, tr(L"&Windows Default"));
  AppendMenuW(hLangMenu, MF_STRING, ID_LANG0 + 1, L"English");
  AppendMenuW(hLangMenu, MF_SEPARATOR, 0, nullptr);
  for (int k = 0; k < TR_LANGUAGE_COUNT && ID_LANG0 + 2 + k < ID_LANG_END; ++k)
    AppendMenuW(hLangMenu, MF_STRING, ID_LANG0 + 2 + k, languageName(TR_LANGUAGES[k].locale).c_str());
  AppendMenuW(v, MF_POPUP, (UINT_PTR)hLangMenu, L"&Language");
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)v, tr(L"&View"));

  hControlMenu = CreatePopupMenu();
  rebuildControlMenu();
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hControlMenu, tr(L"&Control"));

  // Named after the current game by rebuildOptionsMenu().
  hOptionsMenu = CreatePopupMenu();
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hOptionsMenu, L"Options");

  hHelpMenu = CreatePopupMenu();
  AppendMenuW(hHelpMenu, MF_STRING, ID_HELP, tr(L"&Contents\tF1"));
  AppendMenuW(hHelpMenu, MF_STRING, ID_HELP_GAME, L"\tShift+F1");
  AppendMenuW(hHelpMenu, MF_STRING, ID_SHORTCUTS, tr(L"&Keyboard Shortcuts"));
  AppendMenuW(hHelpMenu, MF_STRING, ID_ABOUT, tr(L"&About"));
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hHelpMenu, tr(L"&Help"));
  applyMenuIcons();
}

// ------------------------------------------------------------ toolbar

// AisleRiot's toolbar: New, Restart, Select Game | Undo, Redo, Deal, Hint,
// and Leave Fullscreen in fullscreen. Icons only, with tooltips; the icons
// are drawn here rather than taken from an icon theme.
enum ToolIcon { TI_NEW, TI_RESTART, TI_SELECT, TI_UNDO, TI_REDO, TI_DEAL, TI_HINT, TI_LEAVE, TI_COUNT };

// A thick arrow along a circular arc around (cx, cy), from angle a0 to a1
// (degrees, clockwise from 3 o'clock), with its head at a1.
Gdiplus::GraphicsPath* arcArrow(float cx, float cy, float r, float thick, float a0, float a1, float head) {
  using namespace Gdiplus;
  const float pi = 3.14159265f;
  float dir = a1 > a0 ? 1.0f : -1.0f;
  float ro = r + thick / 2, ri = r - thick / 2;
  std::vector<PointF> pts;
  auto at = [&](float rad, float deg) {
    float t = deg * pi / 180;
    return PointF(cx + rad * std::cos(t), cy + rad * std::sin(t));
  };
  int steps = 24;
  for (int k = 0; k <= steps; ++k) pts.push_back(at(ro, a0 + (a1 - a0) * k / steps));
  float t1 = a1 * pi / 180;
  PointF tan(-std::sin(t1) * dir, std::cos(t1) * dir);
  PointF tip = at(r, a1);
  tip.X += tan.X * head;
  tip.Y += tan.Y * head;
  pts.push_back(at(ro + thick * 0.55f, a1));
  pts.push_back(tip);
  pts.push_back(at(ri - thick * 0.55f, a1));
  for (int k = steps; k >= 0; --k) pts.push_back(at(ri, a0 + (a1 - a0) * k / steps));
  auto* p = new GraphicsPath();
  p->AddPolygon(pts.data(), (INT)pts.size());
  return p;
}

void addRoundRect(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
  p.AddArc(x, y, r * 2, r * 2, 180, 90);
  p.AddArc(x + w - r * 2, y, r * 2, r * 2, 270, 90);
  p.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0, 90);
  p.AddArc(x, y + h - r * 2, r * 2, r * 2, 90, 90);
  p.CloseFigure();
}

// The toolbar's icons, in the full-colour style of AisleRiot's icon theme.
void drawToolIcon(Gdiplus::Graphics& g, int icon, float s, bool dark = false) {
  using namespace Gdiplus;
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
  float lw = std::max(1.0f, s / 24);
  // Fills `p` with a top-to-bottom gradient and outlines it.
  auto shade = [&](GraphicsPath& p, Color top, Color bottom, Color edge) {
    RectF b;
    p.GetBounds(&b);
    LinearGradientBrush br(RectF(b.X, b.Y - 0.5f, b.Width + 1, b.Height + 1), top, bottom, LinearGradientModeVertical);
    g.FillPath(&br, &p);
    Pen pen(edge, lw);
    pen.SetLineJoin(LineJoinRound);
    g.DrawPath(&pen, &p);
  };
  // A playing card, face up with a suit sign, or a blue back.
  auto card = [&](float x, float y, float w, float h, const wchar_t* suit, bool red) {
    GraphicsPath p;
    addRoundRect(p, x, y, w, h, w * 0.14f);
    if (suit) {
      shade(p, Color(255, 255, 255, 255), Color(255, 222, 224, 220), Color(255, 85, 87, 83));
      FontFamily ff(L"Arial");
      Font f(&ff, h * 0.5f, FontStyleBold, UnitPixel);
      SolidBrush ink(red ? Color(255, 204, 0, 0) : Color(255, 46, 52, 54));
      StringFormat sf;
      sf.SetAlignment(StringAlignmentCenter);
      sf.SetLineAlignment(StringAlignmentCenter);
      g.DrawString(suit, -1, &f, RectF(x - w, y + h * 0.04f, w * 3, h), &sf, &ink);
    } else {
      shade(p, Color(255, 114, 159, 207), Color(255, 32, 74, 135), Color(255, 22, 48, 90));
      GraphicsPath in;
      addRoundRect(in, x + w * 0.18f, y + w * 0.18f, w * 0.64f, h - w * 0.36f, w * 0.06f);
      Pen pen(Color(170, 255, 255, 255), lw);
      g.DrawPath(&pen, &in);
    }
  };
  // A light sheen over the top half, as on glossy icons.
  auto gloss = [&](GraphicsPath& p) {
    RectF b;
    p.GetBounds(&b);
    Region rg(&p);
    GraphicsState st = g.Save();
    g.SetClip(&rg);
    LinearGradientBrush br(RectF(b.X, b.Y, b.Width, b.Height * 0.55f + 1), Color(140, 255, 255, 255),
                           Color(20, 255, 255, 255), LinearGradientModeVertical);
    g.FillEllipse(&br, b.X - b.Width * 0.2f, b.Y - b.Height * 0.45f, b.Width * 1.4f, b.Height);
    g.Restore(st);
  };
  switch (icon) {
    case TI_NEW: {  // a fresh page with a star
      GraphicsPath p;
      float x0 = s * 0.2f, x1 = s * 0.84f, y0 = s * 0.08f, y1 = s * 0.94f, f = s * 0.22f;
      PointF pts[] = {{x0, y0}, {x1 - f, y0}, {x1, y0 + f}, {x1, y1}, {x0, y1}};
      p.AddPolygon(pts, 5);
      shade(p, Color(255, 255, 255, 255), Color(255, 224, 226, 222), Color(255, 136, 138, 133));
      GraphicsPath fold;
      PointF fp[] = {{x1 - f, y0}, {x1, y0 + f}, {x1 - f, y0 + f}};
      fold.AddPolygon(fp, 3);
      shade(fold, Color(255, 238, 238, 236), Color(255, 186, 189, 182), Color(255, 136, 138, 133));
      Pen line(Color(255, 186, 189, 182), lw);
      for (int k = 0; k < 4; ++k) g.DrawLine(&line, s * 0.32f, s * (0.5f + 0.1f * k), s * 0.72f, s * (0.5f + 0.1f * k));
      GraphicsPath star;
      PointF sp[10];
      float cx = s * 0.3f, cy = s * 0.26f, ro = s * 0.24f, ri = s * 0.1f;
      for (int k = 0; k < 10; ++k) {
        float a = -3.14159265f / 2 + k * 3.14159265f / 5;
        float rr = k % 2 ? ri : ro;
        sp[k] = PointF(cx + rr * std::cos(a), cy + rr * std::sin(a));
      }
      star.AddPolygon(sp, 10);
      shade(star, Color(255, 255, 245, 140), Color(255, 237, 212, 0), Color(255, 196, 160, 0));
      break;
    }
    case TI_RESTART: {  // a circular arrow
      std::unique_ptr<GraphicsPath> p(arcArrow(s * 0.5f, s * 0.53f, s * 0.29f, s * 0.15f, -35, 245, s * 0.2f));
      shade(*p, Color(255, 211, 215, 207), Color(255, 85, 87, 83), Color(255, 46, 52, 54));
      gloss(*p);
      break;
    }
    case TI_SELECT: {  // a fan of cards to choose from
      GraphicsState st = g.Save();
      g.TranslateTransform(s * 0.5f, s * 0.92f);
      const wchar_t* suits[] = {L"♣", L"♦", L"♠"};
      for (int k = 0; k < 3; ++k) {
        GraphicsState st2 = g.Save();
        g.RotateTransform(-24.0f + 24.0f * k);
        card(-s * 0.2f, -s * 0.86f, s * 0.4f, s * 0.56f, suits[k], k == 1);
        g.Restore(st2);
      }
      g.Restore(st);
      break;
    }
    case TI_UNDO:
    case TI_REDO: {  // a curved arrow back (yellow) or forward (green)
      bool redo = icon == TI_REDO;
      std::unique_ptr<GraphicsPath> p(redo ? arcArrow(s * 0.44f, s * 0.6f, s * 0.26f, s * 0.17f, 150, 360, s * 0.22f)
                                           : arcArrow(s * 0.56f, s * 0.6f, s * 0.26f, s * 0.17f, 30, -180, s * 0.22f));
      if (redo)
        shade(*p, Color(255, 168, 236, 90), Color(255, 78, 154, 6), Color(255, 44, 94, 2));
      else
        shade(*p, Color(255, 252, 233, 79), Color(255, 196, 160, 0), Color(255, 143, 89, 2));
      gloss(*p);
      break;
    }
    case TI_DEAL: {  // the stock, with a card dealt off it
      card(s * 0.08f, s * 0.2f, s * 0.42f, s * 0.6f, nullptr, false);
      card(s * 0.14f, s * 0.14f, s * 0.42f, s * 0.6f, nullptr, false);
      GraphicsState st = g.Save();
      g.TranslateTransform(s * 0.7f, s * 0.52f);
      g.RotateTransform(14);
      card(-s * 0.21f, -s * 0.3f, s * 0.42f, s * 0.6f, L"♥", true);
      g.Restore(st);
      break;
    }
    case TI_HINT: {  // information: a blue disc with an "i"
      GraphicsPath p;
      p.AddEllipse(s * 0.06f, s * 0.06f, s * 0.88f, s * 0.88f);
      shade(p, Color(255, 114, 159, 207), Color(255, 32, 74, 135), Color(255, 22, 48, 90));
      gloss(p);
      SolidBrush white(Color(255, 255, 255, 255));
      g.FillEllipse(&white, s * 0.42f, s * 0.2f, s * 0.16f, s * 0.16f);
      GraphicsPath stem;
      addRoundRect(stem, s * 0.425f, s * 0.42f, s * 0.15f, s * 0.38f, s * 0.04f);
      g.FillPath(&white, &stem);
      break;
    }
    case TI_LEAVE: {  // four arrows pointing in
      Pen p2(dark ? Color(255, 238, 238, 236) : Color(255, 46, 52, 54), std::max(1.5f, s / 10));
      p2.SetStartCap(LineCapRound);
      p2.SetEndCap(LineCapRound);
      p2.SetLineJoin(LineJoinRound);
      float a = s * 0.14f, b = s * 0.4f, c = s * 0.6f, d = s * 0.86f;
      PointF tl[] = {{b, a}, {b, b}, {a, b}}, tright[] = {{c, a}, {c, b}, {d, b}};
      PointF bl[] = {{a, c}, {b, c}, {b, d}}, br[] = {{d, c}, {c, c}, {c, d}};
      g.DrawLines(&p2, tl, 3);
      g.DrawLines(&p2, tright, 3);
      g.DrawLines(&p2, bl, 3);
      g.DrawLines(&p2, br, 3);
      break;
    }
  }
}

// ------------------------------------------------------------ icon themes

// The toolbar and menu icons come from one of these themes (View in Change
// Appearance). Adwaita Legacy and Adwaita are AisleRiot's own icons on Linux,
// Faenza and Papirus two popular Linux icon themes (see tools/make_icons.py);
// Windows uses the system's icon font, so it is offered only where Windows has
// one (10 and later); Painted is drawn here (drawToolIcon). The numbers are
// kept in the registry, so new themes go at the end.
enum IconTheme { THEME_GNOME, THEME_ADWAITA, THEME_WINDOWS, THEME_PAINTED, THEME_FAENZA, THEME_PAPIRUS, THEME_COUNT };
const wchar_t* const THEME_NAMES[THEME_COUNT] = {L"Adwaita Legacy", L"Adwaita", L"Windows",
                                                 L"Painted",        L"Faenza",  L"Papirus"};
// The order they are offered in.
const int THEME_ORDER[THEME_COUNT] = {THEME_GNOME, THEME_ADWAITA, THEME_FAENZA, THEME_PAPIRUS, THEME_WINDOWS, THEME_PAINTED};
// Each theme has a light set, for light toolbars and menus, and a dark one.
// The sets of pictures in res/icons.rc, in tools/make_icons.py's SETS order.
enum IconSet { SET_GNOME, SET_ADWAITA, SET_ADWAITA_DARK, SET_FAENZA, SET_FAENZA_DARK, SET_PAPIRUS, SET_PAPIRUS_DARK,
               SET_COUNT };
// The set of pictures for `theme`, or -1 if it is drawn here. Adwaita Legacy
// has no dark set: its shaded colour icons are used on dark toolbars too.
int iconSet(int theme, bool dark) {
  switch (theme) {
    case THEME_GNOME: return SET_GNOME;
    case THEME_ADWAITA: return dark ? SET_ADWAITA_DARK : SET_ADWAITA;
    case THEME_FAENZA: return dark ? SET_FAENZA_DARK : SET_FAENZA;
    case THEME_PAPIRUS: return dark ? SET_PAPIRUS_DARK : SET_PAPIRUS;
    default: return -1;
  }
}
enum IconId {
  IC_NEW, IC_RESTART, IC_SELECT, IC_UNDO, IC_REDO, IC_DEAL, IC_HINT, IC_LEAVE, IC_FULLSCREEN, IC_CLOSE, IC_OPEN,
  IC_SAVE, IC_HELP, IC_ABOUT, IC_COUNT
};
static_assert((int)IC_LEAVE == (int)TI_LEAVE && (int)TI_COUNT == (int)IC_LEAVE + 1, "toolbar icons come first");
const int ICON_SIZES[4] = {16, 24, 32, 48};  // res/icons.rc
// Windows' icon font glyphs (Segoe MDL2 Assets / Segoe Fluent Icons) for each icon.
const wchar_t WINDOWS_GLYPHS[IC_COUNT] = {0xE710, 0xE72C, 0xE8A9, 0xE7A7, 0xE7A6, 0xE8B1, 0xE946,
                                          0xE73F, 0xE740, 0xE8BB, 0xE8E5, 0xE792, 0xE897, 0xE946};

int iconTheme = THEME_GNOME;
bool menuIcons = true;

// ------------------------------------------------------------ dark mode

// Colours (Change Appearance): follow Windows' app mode, or always light or dark.
enum ColorMode { COLORS_AUTO, COLORS_LIGHT, COLORS_DARK, COLORS_COUNT };
const wchar_t* const COLOR_NAMES[COLORS_COUNT] = {L"Automatic (as Windows)", L"Light", L"Dark"};
int colorMode = COLORS_AUTO;
// Dark: the title bar, toolbar and status bar are dark, with the icon theme's
// dark set. Dark menus as well where Windows can draw them (10 1809 and later);
// elsewhere menus stay light, with the light icons.
bool darkChrome = false, darkMenus = false;
const COLORREF DARK_BAR = RGB(32, 32, 32), DARK_HOT = RGB(62, 62, 62), DARK_PRESSED = RGB(80, 80, 80),
               DARK_TEXT = RGB(240, 240, 240), DARK_GRAYED = RGB(128, 128, 128), DARK_LINE = RGB(56, 56, 56);

// Windows 10 and 11's app mode: AppsUseLightTheme is 0 for dark. Light if the
// value is missing (Windows 8 and earlier, and Windows 10 before 1607).
bool systemUsesDark() {
  DWORD v = 1, sz = sizeof v;
  if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                   L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz) != ERROR_SUCCESS)
    return false;
  return v == 0;
}

DWORD windowsBuild() {
  static DWORD build = [] {
    using Fn = void(WINAPI*)(DWORD*, DWORD*, DWORD*);
    auto fn = (Fn)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetNtVersionNumbers");
    DWORD major = 0, minor = 0, b = 0;
    if (fn) fn(&major, &minor, &b);
    return major >= 10 ? (b & 0xFFFF) : 0;
  }();
  return build;
}

// uxtheme's unnamed functions for dark menus (by ordinal; 10 1809 and later):
// 135 is AllowDarkModeForApp(BOOL) in 1809 and SetPreferredAppMode(mode) from
// 1903, 136 FlushMenuThemes.
bool setDarkMenus(bool dark) {
  if (windowsBuild() < 17763) return false;
  HMODULE ux = GetModuleHandleW(L"uxtheme.dll");
  if (!ux) ux = LoadLibraryW(L"uxtheme.dll");
  if (!ux) return false;
  using AppMode = int(WINAPI*)(int);
  using Flush = void(WINAPI*)();
  auto appMode = (AppMode)(void*)GetProcAddress(ux, MAKEINTRESOURCEA(135));
  auto flush = (Flush)(void*)GetProcAddress(ux, MAKEINTRESOURCEA(136));
  if (!appMode) return false;
  // 1809: TRUE/FALSE. 1903 on: 2 is ForceDark, 3 ForceLight.
  appMode(windowsBuild() < 18362 ? (dark ? 1 : 0) : (dark ? 2 : 3));
  if (flush) flush();
  return dark;
}

// The title bar (DWMWA_USE_IMMERSIVE_DARK_MODE: 20, or 19 before 10 20H1).
void setDarkTitleBar(HWND w, bool dark) {
  if (windowsBuild() < 17763) return;
  static auto setAttr = [] {
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    return dwm ? (Fn)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute") : nullptr;
  }();
  if (!setAttr) return;
  BOOL on = dark;
  if (FAILED(setAttr(w, 20, &on, sizeof on))) setAttr(w, 19, &on, sizeof on);
}

bool wantDark() { return colorMode == COLORS_DARK || (colorMode == COLORS_AUTO && systemUsesDark()); }

int CALLBACK fontFound(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found) {
  *(bool*)found = true;
  return 0;
}

// The icon font's name, or "" before Windows 10.
const wchar_t* windowsIconFont() {
  static std::wstring font = [] {
    std::wstring found;
    HDC dc = GetDC(nullptr);
    for (const wchar_t* name : {L"Segoe Fluent Icons", L"Segoe MDL2 Assets"}) {
      LOGFONTW lf = {};
      lf.lfCharSet = DEFAULT_CHARSET;
      wcscpy(lf.lfFaceName, name);
      bool have = false;
      EnumFontFamiliesExW(dc, &lf, fontFound, (LPARAM)&have, 0);
      if (have) {
        found = name;
        break;
      }
    }
    ReleaseDC(nullptr, dc);
    return found;
  }();
  return font.c_str();
}

bool themeAvailable(int theme) { return theme != THEME_WINDOWS || *windowsIconFont(); }

// An icon from a set of pictures at the size nearest above `size` (kept for the program's run).
Gdiplus::Bitmap* themeBitmap(int set, int icon, int size) {
  static Gdiplus::Bitmap* cache[SET_COUNT][IC_COUNT][4] = {};
  if (set < 0 || set >= SET_COUNT) return nullptr;
  int z = 0;
  while (z < 3 && ICON_SIZES[z] < size) ++z;
  Gdiplus::Bitmap*& b = cache[set][icon][z];
  if (!b) {
    HRSRC r = FindResourceW(hInst, MAKEINTRESOURCEW(2000 + set * 100 + icon * 4 + z), (LPCWSTR)RT_RCDATA);
    if (!r) return nullptr;
    DWORD n = SizeofResource(hInst, r);
    const void* data = LockResource(LoadResource(hInst, r));
    IStream* s = SHCreateMemStream((const BYTE*)data, n);
    if (!s) return nullptr;
    Gdiplus::Bitmap* png = Gdiplus::Bitmap::FromStream(s);
    s->Release();
    if (!png || png->GetLastStatus() != Gdiplus::Ok) {
      delete png;
      return nullptr;
    }
    // A copy, so the bitmap doesn't depend on the stream.
    int w = (int)png->GetWidth(), h = (int)png->GetHeight();
    b = new Gdiplus::Bitmap(w, h, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(b);
    g.DrawImage(png, 0, 0, w, h);
    delete png;
  }
  return b;
}

// Draws `icon` from `theme` in a size x size square, for a dark background if
// `dark`; false if the theme has no such icon.
bool drawThemeIcon(Gdiplus::Graphics& g, int theme, int icon, int size, bool dark = false) {
  using namespace Gdiplus;
  switch (theme) {
    case THEME_GNOME:
    case THEME_ADWAITA:
    case THEME_FAENZA:
    case THEME_PAPIRUS: {
      Bitmap* b = themeBitmap(iconSet(theme, dark), icon, size);
      if (!b) return false;
      g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
      g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
      g.DrawImage(b, RectF(0, 0, (REAL)size, (REAL)size), 0, 0, (REAL)b->GetWidth(), (REAL)b->GetHeight(), UnitPixel);
      return true;
    }
    case THEME_WINDOWS: {
      if (!*windowsIconFont()) return false;
      FontFamily ff(windowsIconFont());
      Font f(&ff, size * 0.75f, FontStyleRegular, UnitPixel);
      SolidBrush ink(dark ? Color(255, 240, 240, 240) : Color(255, 26, 26, 26));
      StringFormat sf;
      sf.SetAlignment(StringAlignmentCenter);
      sf.SetLineAlignment(StringAlignmentCenter);
      g.SetTextRenderingHint(TextRenderingHintAntiAlias);
      wchar_t s[2] = {WINDOWS_GLYPHS[icon], 0};
      g.DrawString(s, 1, &f, RectF(0, 0, (REAL)size, (REAL)size), &sf, &ink);
      return true;
    }
    default:
      if (icon >= TI_COUNT) return false;
      drawToolIcon(g, icon, (float)size, dark);
      return true;
  }
}

// A 32-bit premultiplied bitmap of `icon`, for a toolbar or menu (dark if
// `dark`); nullptr if the theme has none.
HBITMAP iconDib(int theme, int icon, int size, bool dark) {
  BITMAPINFO bi = {};
  bi.bmiHeader.biSize = sizeof bi.bmiHeader;
  bi.bmiHeader.biWidth = size;
  bi.bmiHeader.biHeight = -size;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void* bits = nullptr;
  HBITMAP dib = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!dib) return nullptr;
  memset(bits, 0, (size_t)size * size * 4);
  bool drawn;
  {
    Gdiplus::Bitmap b(size, size, size * 4, PixelFormat32bppPARGB, (BYTE*)bits);
    Gdiplus::Graphics g(&b);
    drawn = drawThemeIcon(g, theme, icon, size, dark);
  }
  if (!drawn) {
    DeleteObject(dib);
    return nullptr;
  }
  return dib;
}

// The toolbar's icons; `disabled` makes them gray and faint. (The toolbar's
// own graying leaves dark one-colour icons, as in the Windows and Adwaita
// themes, looking much as they do when enabled.)
HIMAGELIST toolImages(int size, bool disabled = false) {
  HIMAGELIST il = ImageList_Create(size, size, ILC_COLOR32, TI_COUNT, 0);
  for (int k = 0; k < TI_COUNT; ++k) {
    HBITMAP dib = iconDib(iconTheme, k, size, darkChrome);
    if (!dib) dib = iconDib(THEME_PAINTED, k, size, darkChrome);
    DIBSECTION ds;
    if (disabled && dib && GetObjectW(dib, sizeof ds, &ds) == sizeof ds) {
      auto* px = (uint8_t*)ds.dsBm.bmBits;
      int toward = darkChrome ? 150 : 170;
      for (int i = 0; i < size * size; ++i, px += 4) {
        // The pixels are premultiplied: take the colour's gray, move it
        // toward a middle gray, and draw it at 45% opacity.
        int a = px[3];
        if (a == 0) continue;
        int gray = (px[0] * 11 + px[1] * 59 + px[2] * 30) / 100 * 255 / a;
        int g2 = (std::min(gray, 255) + 2 * toward) / 3;
        int na = a * 45 / 100;
        px[0] = px[1] = px[2] = (uint8_t)(g2 * na / 255);
        px[3] = (uint8_t)na;
      }
    }
    ImageList_Add(il, dib, nullptr);
    DeleteObject(dib);
  }
  return il;
}

// Menu items with an icon, as in AisleRiot's menus.
const struct {
  int id, icon;
} MENU_ICONS[] = {
    {ID_NEW, IC_NEW},   {ID_RESTART, IC_RESTART}, {ID_SELECT, IC_SELECT}, {ID_OPEN, IC_OPEN},
    {ID_SAVE, IC_SAVE}, {ID_EXIT, IC_CLOSE},      {ID_UNDO, IC_UNDO},     {ID_REDO, IC_REDO},
    {ID_DEAL, IC_DEAL}, {ID_HINT, IC_HINT},       {ID_HELP, IC_HELP},     {ID_HELP_GAME, IC_HELP},
    {ID_ABOUT, IC_ABOUT},
};
HBITMAP menuBitmaps[IC_COUNT] = {};
int menuBitmapsTheme = -1;
bool menuBitmapsDark = false;

void applyMenuIcons() {
  if (!hMenu) return;
  if (menuBitmapsTheme != iconTheme || menuBitmapsDark != darkMenus) {
    for (HBITMAP& b : menuBitmaps) {
      if (b) DeleteObject(b);
      b = nullptr;
    }
    int size = GetSystemMetrics(SM_CXSMICON);
    for (int k = 0; k < IC_COUNT; ++k) menuBitmaps[k] = iconDib(iconTheme, k, size, darkMenus);
    menuBitmapsTheme = iconTheme;
    menuBitmapsDark = darkMenus;
  }
  for (const auto& m : MENU_ICONS) {
    MENUITEMINFOW mi = {};
    mi.cbSize = sizeof mi;
    mi.fMask = MIIM_BITMAP;
    mi.hbmpItem = menuIcons ? menuBitmaps[m.icon] : nullptr;
    SetMenuItemInfoW(hMenu, m.id, FALSE, &mi);
  }
}

struct ToolButton {
  int icon, id;
  const wchar_t* tip;
};
const ToolButton TOOL_BUTTONS[] = {
    {TI_NEW, ID_NEW, L"Start a new game"},       {TI_RESTART, ID_RESTART, L"Restart the game"},
    {TI_SELECT, ID_SELECT, L"Play a different game"}, {-1, 0, nullptr},
    {TI_UNDO, ID_UNDO, L"Undo the last move"},   {TI_REDO, ID_REDO, L"Redo the undone move"},
    {TI_DEAL, ID_DEAL, L"Deal next card or cards"}, {TI_HINT, ID_HINT, L"Get a hint for your next move"},
    {-1, 0, nullptr},                            {TI_LEAVE, ID_LEAVE_FULLSCREEN, L"Leave Fullscreen"},
};
HIMAGELIST hToolImages = nullptr, hToolImagesOff = nullptr;
int toolIconSize = 24;

// Shows the toolbar and menus in `theme`, and remembers it.
void refreshIcons();
void setIconTheme(int theme, bool inMenus) {
  if (!themeAvailable(theme)) theme = THEME_PAINTED;
  iconTheme = theme;
  menuIcons = inMenus;
  regSet(L"", L"IconTheme", (DWORD)theme);
  regSet(L"", L"MenuIcons", inMenus ? 1 : 0);
  refreshIcons();
}

// The status bar, drawn in the dark colours when they are on.
LRESULT CALLBACK statusProc(HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
  if (darkChrome && m == WM_ERASEBKGND) return 1;
  if (darkChrome && m == WM_PAINT) {
    static HFONT font = [] {
      NONCLIENTMETRICSW ncm = {};
      ncm.cbSize = sizeof ncm;
      SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
      return CreateFontIndirectW(&ncm.lfStatusFont);
    }();
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT r;
    GetClientRect(h, &r);
    HBRUSH bg = CreateSolidBrush(DARK_BAR), line = CreateSolidBrush(DARK_LINE);
    FillRect(dc, &r, bg);
    RECT top = {r.left, r.top, r.right, r.top + 1};
    FillRect(dc, &top, line);
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, DARK_TEXT);
    int n = (int)SendMessageW(h, SB_GETPARTS, 0, 0);
    for (int k = 0; k < n; ++k) {
      RECT pr;
      SendMessageW(h, SB_GETRECT, k, (LPARAM)&pr);
      int len = LOWORD(SendMessageW(h, SB_GETTEXTLENGTHW, k, 0));
      std::wstring t(len + 1, L'\0');
      SendMessageW(h, SB_GETTEXTW, k, (LPARAM)&t[0]);
      t.resize(len);
      RECT tr = pr;
      tr.left += 6;
      tr.right -= 4;
      DrawTextW(dc, t.c_str(), -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
      if (k < n - 1) {
        RECT sep = {pr.right - 1, pr.top + 3, pr.right, pr.bottom - 3};
        FillRect(dc, &sep, line);
      }
    }
    SelectObject(dc, oldFont);
    DeleteObject(bg);
    DeleteObject(line);
    EndPaint(h, &ps);
    return 0;
  }
  if (m == WM_NCDESTROY) RemoveWindowSubclass(h, statusProc, 1);
  return DefSubclassProc(h, m, wp, lp);
}

// Light or dark, as Change Appearance and Windows' app mode say: the title
// bar, menus, toolbar and status bar, and the icon set to go with them.
void applyColors(bool force = false) {
  bool dark = wantDark();
  bool menus = setDarkMenus(dark);
  if (dark == darkChrome && menus == darkMenus && !force) return;
  darkChrome = dark;
  darkMenus = menus;
  if (!hwnd) return;
  setDarkTitleBar(hwnd, dark);
  if (hToolbar && windowsBuild() >= 17763) {
    HWND tips = (HWND)SendMessageW(hToolbar, TB_GETTOOLTIPS, 0, 0);
    if (tips) SetWindowTheme(tips, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
  }
  refreshIcons();
  if (hStatus) InvalidateRect(hStatus, nullptr, TRUE);
  // The frame, so the title bar and menu bar are drawn again.
  SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  RedrawWindow(hwnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void setColorMode(int mode) {
  colorMode = mode;
  regSet(L"", L"Colors", (DWORD)mode);
  applyColors();
}

// The menu bar in dark colours, through the undocumented messages Windows
// sends to let a program draw it (as Windows' own dark programs do).
const UINT WM_UAHDRAWMENU = 0x0091, WM_UAHDRAWMENUITEM = 0x0092;
struct UahMenu {
  HMENU menu;
  HDC dc;
  DWORD flags;
};
struct UahMenuItem {
  int position;
  DWORD metrics[8];
  DWORD popupMetrics[5];
};
struct UahDrawMenuItem {
  DRAWITEMSTRUCT dis;
  UahMenu um;
  UahMenuItem umi;
};

bool darkMenuBarMessage(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT& result) {
  if (!darkMenus) return false;
  switch (msg) {
    case WM_UAHDRAWMENU: {
      auto* um = (UahMenu*)lp;
      MENUBARINFO mbi = {};
      mbi.cbSize = sizeof mbi;
      if (!GetMenuBarInfo(h, OBJID_MENU, 0, &mbi)) return false;
      RECT wr;
      GetWindowRect(h, &wr);
      RECT r = mbi.rcBar;
      OffsetRect(&r, -wr.left, -wr.top);
      HBRUSH bg = CreateSolidBrush(DARK_BAR);
      FillRect(um->dc, &r, bg);
      DeleteObject(bg);
      result = TRUE;
      return true;
    }
    case WM_UAHDRAWMENUITEM: {
      auto* di = (UahDrawMenuItem*)lp;
      wchar_t text[256] = L"";
      MENUITEMINFOW mii = {};
      mii.cbSize = sizeof mii;
      mii.fMask = MIIM_STRING;
      mii.dwTypeData = text;
      mii.cch = 255;
      GetMenuItemInfoW(di->um.menu, di->umi.position, TRUE, &mii);
      UINT state = di->dis.itemState;
      COLORREF fill = (state & ODS_SELECTED) ? DARK_PRESSED : (state & ODS_HOTLIGHT) ? DARK_HOT : DARK_BAR;
      HBRUSH bg = CreateSolidBrush(fill);
      FillRect(di->um.dc, &di->dis.rcItem, bg);
      DeleteObject(bg);
      SetBkMode(di->um.dc, TRANSPARENT);
      SetTextColor(di->um.dc, (state & (ODS_INACTIVE | ODS_GRAYED | ODS_DISABLED)) ? DARK_GRAYED : DARK_TEXT);
      UINT fmt = DT_CENTER | DT_SINGLELINE | DT_VCENTER | ((state & ODS_NOACCEL) ? DT_HIDEPREFIX : 0);
      DrawTextW(di->um.dc, text, -1, &di->dis.rcItem, fmt);
      result = TRUE;
      return true;
    }
    case WM_NCPAINT:
    case WM_NCACTIVATE: {
      // Windows draws a light line under the menu bar; cover it.
      result = DefWindowProcW(h, msg, wp, lp);
      MENUBARINFO mbi = {};
      mbi.cbSize = sizeof mbi;
      if (!GetMenu(h) || !GetMenuBarInfo(h, OBJID_MENU, 0, &mbi)) return true;
      RECT cr, wr;
      GetClientRect(h, &cr);
      MapWindowPoints(h, nullptr, (POINT*)&cr, 2);
      GetWindowRect(h, &wr);
      OffsetRect(&cr, -wr.left, -wr.top);
      RECT lineR = {cr.left, cr.top - 1, cr.right, cr.top};
      HDC dc = GetWindowDC(h);
      HBRUSH bg = CreateSolidBrush(DARK_BAR);
      FillRect(dc, &lineR, bg);
      DeleteObject(bg);
      ReleaseDC(h, dc);
      return true;
    }
  }
  return false;
}

// The toolbar's and menus' icons again, after the theme or colours change.
void refreshIcons() {
  if (hToolbar) {
    HIMAGELIST old = hToolImages, oldOff = hToolImagesOff;
    hToolImages = toolImages(toolIconSize);
    hToolImagesOff = toolImages(toolIconSize, true);
    SendMessageW(hToolbar, TB_SETIMAGELIST, 0, (LPARAM)hToolImages);
    SendMessageW(hToolbar, TB_SETDISABLEDIMAGELIST, 0, (LPARAM)hToolImagesOff);
    if (old) ImageList_Destroy(old);
    if (oldOff) ImageList_Destroy(oldOff);
    InvalidateRect(hToolbar, nullptr, TRUE);
  }
  applyMenuIcons();
  DrawMenuBar(hwnd);
}

void createToolbar() {
  hToolbar = CreateWindowExW(0, TOOLBARCLASSNAMEW, nullptr,
                             WS_CHILD | TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | TBSTYLE_LIST | CCS_TOP | CCS_NODIVIDER, 0, 0,
                             0, 0, hwnd, (HMENU)2, hInst, nullptr);
  SendMessageW(hToolbar, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
  SendMessageW(hToolbar, TB_SETEXTENDEDSTYLE, 0, TBSTYLE_EX_MIXEDBUTTONS);
  HDC dc = GetDC(nullptr);
  int dpi = GetDeviceCaps(dc, LOGPIXELSY);
  ReleaseDC(nullptr, dc);
  toolIconSize = MulDiv(24, dpi, 96);
  hToolImages = toolImages(toolIconSize);
  hToolImagesOff = toolImages(toolIconSize, true);
  SendMessageW(hToolbar, TB_SETIMAGELIST, 0, (LPARAM)hToolImages);
  SendMessageW(hToolbar, TB_SETDISABLEDIMAGELIST, 0, (LPARAM)hToolImagesOff);
  std::vector<TBBUTTON> bs;
  for (const auto& b : TOOL_BUTTONS) {
    TBBUTTON t = {};
    if (b.icon < 0) {
      t.fsStyle = BTNS_SEP;
    } else {
      t.iBitmap = b.icon;
      t.idCommand = b.id;
      t.fsState = TBSTATE_ENABLED;
      t.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE;
      t.iString = (INT_PTR)tr(b.tip);  // shown as the tooltip (TBSTYLE_EX_MIXEDBUTTONS)
    }
    bs.push_back(t);
  }
  SendMessageW(hToolbar, TB_ADDBUTTONSW, bs.size(), (LPARAM)bs.data());
  SendMessageW(hToolbar, TB_AUTOSIZE, 0, 0);
}

// Re-labels the tooltips after a language change.
void relabelToolbar() {
  if (!hToolbar) return;
  for (const auto& b : TOOL_BUTTONS) {
    if (b.icon < 0) continue;
    TBBUTTONINFOW bi = {};
    bi.cbSize = sizeof bi;
    bi.dwMask = TBIF_TEXT;
    bi.pszText = (LPWSTR)tr(b.tip);
    SendMessageW(hToolbar, TB_SETBUTTONINFOW, b.id, (LPARAM)&bi);
  }
}

void syncToolbar() {
  if (!hToolbar) return;
  auto enable = [](int id, bool on) { SendMessageW(hToolbar, TB_ENABLEBUTTON, id, MAKELONG(on ? 1 : 0, 0)); };
  enable(ID_UNDO, canUndo());
  enable(ID_REDO, canRedo());
  enable(ID_RESTART, canRestart());
  enable(ID_DEAL, canDealNow());
  enable(ID_HINT, game && !over);
  SendMessageW(hToolbar, TB_HIDEBUTTON, ID_DEAL, MAKELONG(!(game && game->stock >= 0), 0));
  SendMessageW(hToolbar, TB_HIDEBUTTON, ID_LEAVE_FULLSCREEN, MAKELONG(!fullscreen, 0));
  // The separator before Leave Fullscreen goes with it.
  int last = (int)SendMessageW(hToolbar, TB_BUTTONCOUNT, 0, 0) - 2;
  TBBUTTON t = {};
  if (last >= 0 && SendMessageW(hToolbar, TB_GETBUTTON, last, (LPARAM)&t) && (t.fsStyle & BTNS_SEP)) {
    TBBUTTONINFOW bi = {};
    bi.cbSize = sizeof bi;
    bi.dwMask = TBIF_STATE | TBIF_BYINDEX;
    bi.fsState = fullscreen ? 0 : TBSTATE_HIDDEN;
    SendMessageW(hToolbar, TB_SETBUTTONINFOW, last, (LPARAM)&bi);
  }
}

// ------------------------------------------------------------ window layout

void layoutStatus(int cw, int chgt) {
  int sh = 0, th = 0;
  if (hStatus) {
    SendMessageW(hStatus, WM_SIZE, 0, 0);
    ShowWindow(hStatus, showStatusbar && !fullscreen ? SW_SHOW : SW_HIDE);
    if (showStatusbar && !fullscreen) {
      RECT sr;
      GetWindowRect(hStatus, &sr);
      sh = sr.bottom - sr.top;
    }
    int parts[4] = {std::max(120, cw - 470), std::max(220, cw - 350), std::max(320, cw - 250), -1};
    SendMessageW(hStatus, SB_SETPARTS, 4, (LPARAM)parts);
  }
  // In fullscreen the toolbar shows if it is on; AisleRiot does the same.
  if (hToolbar) {
    bool on = showToolbar;
    ShowWindow(hToolbar, on ? SW_SHOW : SW_HIDE);
    if (on) {
      SendMessageW(hToolbar, TB_AUTOSIZE, 0, 0);
      RECT tbr;
      GetWindowRect(hToolbar, &tbr);
      MapWindowPoints(nullptr, hwnd, (POINT*)&tbr, 2);  // where it sits, not just its height
      th = std::max(0L, tbr.bottom);
    }
  }
  boardY = th;
  boardW = cw;
  boardH = std::max(1, chgt - sh - th);
  if (game) view.layout(*game, boardW, boardH);
  updateStatus();
}

void relayout() {
  if (!hwnd) return;
  RECT rc;
  GetClientRect(hwnd, &rc);
  layoutStatus(rc.right, rc.bottom);
  InvalidateRect(hwnd, nullptr, FALSE);
}

// Fullscreen: no frame and no menu bar, covering the monitor (F11 or
// Escape leaves it, as does the toolbar's Leave Fullscreen button).
void setFullscreen(bool on) {
  if (on == fullscreen || !hwnd) return;
  fullscreen = on;
  LONG style = GetWindowLongW(hwnd, GWL_STYLE);
  if (on) {
    placeBeforeFullscreen.length = sizeof placeBeforeFullscreen;
    GetWindowPlacement(hwnd, &placeBeforeFullscreen);
    MONITORINFO mi = {};
    mi.cbSize = sizeof mi;
    GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    SetMenu(hwnd, nullptr);
    SetWindowLongW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
    SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                 mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
  } else {
    SetWindowLongW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
    SetMenu(hwnd, hMenu);
    SetWindowPlacement(hwnd, &placeBeforeFullscreen);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
  }
  updateMenu();
  relayout();
}

void paint() {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(hwnd, &ps);
  if (game && boardW > 0 && boardH > 0) {
    if (!memDC || memW != boardW || memH != boardH) {
      if (memDC) {
        SelectObject(memDC, memOld);
        DeleteObject(memBmp);
        DeleteDC(memDC);
      }
      memDC = CreateCompatibleDC(dc);
      memBmp = CreateCompatibleBitmap(dc, boardW, boardH);
      memOld = (HBITMAP)SelectObject(memDC, memBmp);
      memW = boardW;
      memH = boardH;
    }
    {
      Gdiplus::Graphics g(memDC);
      view.render(g, *game);
    }
    BitBlt(dc, 0, boardY, boardW, boardH, memDC, 0, 0, SRCCOPY);
  }
  EndPaint(hwnd, &ps);
}

// ------------------------------------------------------------ dialogs

// Select Game, as in AisleRiot: every game in a list, sorted by name in the
// current language. Returns the chosen game, or -1.
INT_PTR CALLBACK selectGameProc(HWND d, UINT msg, WPARAM wp, LPARAM) {
  switch (msg) {
    case WM_INITDIALOG: {
      SetWindowTextW(d, tr(L"Select Game"));
      SetDlgItemTextW(d, IDOK, tr(L"&Select"));
      SetDlgItemTextW(d, IDCANCEL, tr(L"Cancel"));
      HWND list = GetDlgItem(d, IDC_GAME_LIST);
      const auto& games = gameList();
      std::vector<int> order(games.size());
      for (int k = 0; k < (int)games.size(); ++k) order[k] = k;
      std::sort(order.begin(), order.end(), [&](int a, int b) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, tr(games[a].name), -1, tr(games[b].name),
                               -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
      });
      for (int k : order) {
        int at = (int)SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)tr(games[k].name));
        SendMessageW(list, LB_SETITEMDATA, at, k);
        if (k == gameIdx) SendMessageW(list, LB_SETCURSEL, at, 0);
      }
      SetFocus(list);
      return FALSE;
    }
    case WM_COMMAND:
      if ((LOWORD(wp) == IDC_GAME_LIST && HIWORD(wp) == LBN_DBLCLK) || LOWORD(wp) == IDOK) {
        HWND list = GetDlgItem(d, IDC_GAME_LIST);
        int at = (int)SendMessageW(list, LB_GETCURSEL, 0, 0);
        EndDialog(d, at < 0 ? -1 : (INT_PTR)SendMessageW(list, LB_GETITEMDATA, at, 0));
        return TRUE;
      }
      if (LOWORD(wp) == IDCANCEL) {
        EndDialog(d, -1);
        return TRUE;
      }
      return FALSE;
  }
  return FALSE;
}

void playGame(int gi) {
  if (gi < 0 || gi >= (int)gameList().size()) return;
  abandon();
  startGame(gi, randomSeed());
}

void selectGame() {
  playGame((int)DialogBoxParamW(hInst, MAKEINTRESOURCEW(IDD_SELECT_GAME), hwnd, selectGameProc, 0));
}

// ------------------------------------------------------------ Change Appearance

// Game > Change Appearance, as in the Windows 7 games: a picture of each card
// style, card back and background. The choice applies when OK is pressed.
enum : int {
  IDD_APPEARANCE = 110, IDC_STYLE_LIST = 111, IDC_BACK_LIST = 112, IDC_FELT_LIST = 113,
  IDC_STYLE_LABEL = 114, IDC_BACK_LABEL = 115, IDC_FELT_LABEL = 116, IDC_ADD_PICTURES = 117,
  IDC_ICONS_LABEL = 118, IDC_ICON_THEME = 119, IDC_MENU_ICONS = 120, IDC_COLORS_LABEL = 121, IDC_COLORS = 122
};

std::wstring withoutAmpersand(const wchar_t* s) {
  std::wstring out;
  for (; *s; ++s)
    if (*s != L'&') out += *s;
  return out;
}

// A 32-bit picture for an image list, drawn by `draw`.
HBITMAP makeThumb(int w, int h, const std::function<void(Gdiplus::Graphics&)>& draw) {
  BITMAPINFO bi = {};
  bi.bmiHeader.biSize = sizeof bi.bmiHeader;
  bi.bmiHeader.biWidth = w;
  bi.bmiHeader.biHeight = -h;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void* bits = nullptr;
  HBITMAP dib = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!dib) return nullptr;
  memset(bits, 0, (size_t)w * h * 4);
  Gdiplus::Bitmap b(w, h, w * 4, PixelFormat32bppPARGB, (BYTE*)bits);
  Gdiplus::Graphics g(&b);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
  g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
  draw(g);
  return dib;
}

struct Appearance {
  std::vector<std::wstring> folders;  // picture styles, after the built-in ones
  float cw = 40, ch = 56;             // a thumbnail card
  int style = 0;                      // index: built-in styles, then folders
};
Appearance appearance;

int selectedItem(HWND d, int id) { return ListView_GetNextItem(GetDlgItem(d, id), -1, LVNI_SELECTED); }

// The built-in style that draws what a style leaves out (its back, say).
int drawnStyle(int style) { return style < BUILTIN_STYLES ? style : 0; }

void drawThumbCard(Gdiplus::Graphics& g, int style, const Card& c, float x, float y) {
  const Appearance& a = appearance;
  Gdiplus::GraphicsState st = g.Save();
  g.TranslateTransform(x, y);
  if (style < BUILTIN_STYLES || !DrawImageStyleCard(g, a.folders[style - BUILTIN_STYLES], c, a.cw, a.ch))
    DrawCardFace(g, c, a.cw, a.ch, drawnStyle(style));
  g.Restore(st);
}

HBITMAP backThumb(int back, int style) {
  const Appearance& a = appearance;
  return makeThumb((int)a.cw + 4, (int)a.ch + 4, [&](Gdiplus::Graphics& g) {
    g.TranslateTransform(2, 2);
    DrawCardBack(g, back, a.cw, a.ch, drawnStyle(style));
  });
}

// The backs follow the chosen style; a picture style with its own back has no choice of back.
void refreshBacks(HWND d) {
  int style = selectedItem(d, IDC_STYLE_LIST);
  if (style < 0) style = appearance.style;
  HWND list = GetDlgItem(d, IDC_BACK_LIST);
  HIMAGELIST il = ListView_GetImageList(list, LVSIL_NORMAL);
  for (int k = 0; k < BACK_COUNT; ++k) {
    HBITMAP b = backThumb(k, style);
    ImageList_Replace(il, k, b, nullptr);
    DeleteObject(b);
  }
  bool own = style >= BUILTIN_STYLES && ImageStyleHasBack(appearance.folders[style - BUILTIN_STYLES]);
  EnableWindow(list, !own);
  EnableWindow(GetDlgItem(d, IDC_BACK_LABEL), !own);
  // A disabled list view still looks usable; gray it as other disabled controls are.
  COLORREF bk = GetSysColor(own ? COLOR_BTNFACE : COLOR_WINDOW);
  ListView_SetBkColor(list, bk);
  ListView_SetTextBkColor(list, bk);
  ListView_SetTextColor(list, GetSysColor(own ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT));
  InvalidateRect(list, nullptr, TRUE);
}

void fillList(HWND d, int id, int w, int h, int count, const std::function<HBITMAP(int)>& thumb,
              const std::function<std::wstring(int)>& label, int selected) {
  HWND list = GetDlgItem(d, id);
  SetWindowTheme(list, L"Explorer", nullptr);
  HIMAGELIST il = ImageList_Create(w, h, ILC_COLOR32, count, 1);
  for (int k = 0; k < count; ++k) {
    HBITMAP b = thumb(k);
    ImageList_Add(il, b, nullptr);
    DeleteObject(b);
  }
  ListView_SetImageList(list, il, LVSIL_NORMAL);
  ListView_SetIconSpacing(list, w + (int)(appearance.cw * 0.5f), h + (int)(appearance.cw * 0.75f));
  for (int k = 0; k < count; ++k) {
    std::wstring text = label(k);
    LVITEMW it = {};
    it.mask = LVIF_TEXT | LVIF_IMAGE;
    it.iItem = k;
    it.iImage = k;
    it.pszText = (LPWSTR)text.c_str();
    ListView_InsertItem(list, &it);
  }
  ListView_SetItemState(list, selected, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
  ListView_EnsureVisible(list, selected, FALSE);
}

INT_PTR CALLBACK appearanceProc(HWND d, UINT msg, WPARAM wp, LPARAM lp) {
  Appearance& a = appearance;
  switch (msg) {
    case WM_INITDIALOG: {
      SetWindowTextW(d, L"Change Appearance");
      SetDlgItemTextW(d, IDC_STYLE_LABEL, tr(L"&Card Style"));
      SetDlgItemTextW(d, IDC_BACK_LABEL, tr(L"Card &Back"));
      SetDlgItemTextW(d, IDC_FELT_LABEL, tr(L"Back&ground"));
      SetDlgItemTextW(d, IDC_ADD_PICTURES, tr(L"&Add Card Pictures..."));
      SetDlgItemTextW(d, IDCANCEL, tr(L"Cancel"));
      HDC dc = GetDC(d);
      float scale = GetDeviceCaps(dc, LOGPIXELSX) / 96.0f;
      ReleaseDC(d, dc);
      a.cw = std::floor(40 * scale);
      a.ch = std::floor(a.cw * 1.4f);
      a.folders = findImageStyles();
      a.style = view.style() < STYLE_IMAGES ? view.style() : 0;
      for (int k = 0; k < (int)a.folders.size(); ++k)
        if (view.style() == STYLE_IMAGES && _wcsicmp(a.folders[k].c_str(), styleSetting.c_str()) == 0)
          a.style = BUILTIN_STYLES + k;

      // Styles: the ace of spades and king of hearts, fanned.
      int sw = (int)(a.cw * 1.6f) + 4, sh = (int)a.ch + 6;
      fillList(
          d, IDC_STYLE_LIST, sw, sh, BUILTIN_STYLES + (int)a.folders.size(),
          [&](int k) {
            return makeThumb(sw, sh, [&](Gdiplus::Graphics& g) {
              Card ace, king;
              ace.suit = 3, ace.rank = 1, ace.up = true;
              king.suit = 2, king.rank = 13, king.up = true;
              drawThumbCard(g, k, ace, 2, 2);
              drawThumbCard(g, k, king, 2 + a.cw * 0.6f, 4);
            });
          },
          [&](int k) {
            return k < BUILTIN_STYLES ? withoutAmpersand(tr(STYLE_LABELS[k])) : leafName(a.folders[k - BUILTIN_STYLES]);
          },
          a.style);
      fillList(
          d, IDC_BACK_LIST, (int)a.cw + 4, (int)a.ch + 4, BACK_COUNT, [&](int k) { return backThumb(k, a.style); },
          [](int k) { return withoutAmpersand(tr(BACK_NAMES[k])); }, view.back);
      int fw = (int)(a.cw * 2.2f), fh = (int)(a.cw * 1.3f);
      fillList(
          d, IDC_FELT_LIST, fw, fh, FELT_COUNT,
          [&](int k) {
            return makeThumb(fw, fh, [&](Gdiplus::Graphics& g) {
              DrawFelt(g, k, fw, fh);
              Gdiplus::Pen edge(Gdiplus::Color(90, 0, 0, 0), 1);
              g.DrawRectangle(&edge, 0, 0, fw - 1, fh - 1);
            });
          },
          [](int k) { return withoutAmpersand(tr(FELT_NAMES[k])); }, view.felt);
      refreshBacks(d);
      SetDlgItemTextW(d, IDC_ICONS_LABEL, L"&Icons:");
      SetDlgItemTextW(d, IDC_MENU_ICONS, L"Show icons in &menus");
      HWND combo = GetDlgItem(d, IDC_ICON_THEME);
      for (int k : THEME_ORDER) {
        if (!themeAvailable(k)) continue;
        int at = (int)SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)THEME_NAMES[k]);
        SendMessageW(combo, CB_SETITEMDATA, at, k);
        if (k == iconTheme) SendMessageW(combo, CB_SETCURSEL, at, 0);
      }
      SetDlgItemTextW(d, IDC_COLORS_LABEL, L"&Colours:");
      HWND colors = GetDlgItem(d, IDC_COLORS);
      for (int k = 0; k < COLORS_COUNT; ++k) SendMessageW(colors, CB_ADDSTRING, 0, (LPARAM)COLOR_NAMES[k]);
      SendMessageW(colors, CB_SETCURSEL, colorMode, 0);
      CheckDlgButton(d, IDC_MENU_ICONS, menuIcons ? BST_CHECKED : BST_UNCHECKED);
      SetFocus(GetDlgItem(d, IDC_STYLE_LIST));
      return FALSE;
    }
    case WM_NOTIFY: {
      auto* nm = (NMLISTVIEW*)lp;
      if (nm->hdr.idFrom == IDC_STYLE_LIST && nm->hdr.code == LVN_ITEMCHANGED && (nm->uNewState & LVIS_SELECTED))
        refreshBacks(d);
      if (nm->hdr.code == NM_DBLCLK && ((NMITEMACTIVATE*)lp)->iItem >= 0) SendMessageW(d, WM_COMMAND, IDOK, 0);
      return FALSE;
    }
    case WM_COMMAND:
      switch (LOWORD(wp)) {
        case IDC_ADD_PICTURES:
          addCardStyles();
          return TRUE;
        case IDOK: {
          int style = selectedItem(d, IDC_STYLE_LIST), back = selectedItem(d, IDC_BACK_LIST),
              felt = selectedItem(d, IDC_FELT_LIST);
          if (style >= 0 && style != a.style) {
            std::wstring want = style < BUILTIN_STYLES ? STYLE_NAMES[style] : a.folders[style - BUILTIN_STYLES];
            if (applyStyle(view, want, &styleSetting)) {
              regSetStr(L"CardStyle", styleSetting);
            } else {
              taskDialog(APP_NAME, L"These card pictures could not be loaded",
                         L"Some of the pictures in \"" + want + L"\" are missing or are not PNG, BMP, GIF or JPEG files.",
                         {});
              return TRUE;
            }
          }
          if (back >= 0) {
            view.back = back;
            regSet(L"", L"CardBack", (DWORD)back);
          }
          if (felt >= 0) {
            view.felt = felt;
            regSet(L"", L"Background", (DWORD)felt);
          }
          HWND combo = GetDlgItem(d, IDC_ICON_THEME);
          int at = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
          int theme = at < 0 ? iconTheme : (int)SendMessageW(combo, CB_GETITEMDATA, at, 0);
          bool inMenus = IsDlgButtonChecked(d, IDC_MENU_ICONS) == BST_CHECKED;
          if (theme != iconTheme || inMenus != menuIcons) setIconTheme(theme, inMenus);
          int colors = (int)SendDlgItemMessageW(d, IDC_COLORS, CB_GETCURSEL, 0, 0);
          if (colors >= 0 && colors != colorMode) setColorMode(colors);
          EndDialog(d, IDOK);
          return TRUE;
        }
        case IDCANCEL:
          EndDialog(d, IDCANCEL);
          return TRUE;
      }
      return FALSE;
  }
  return FALSE;
}

void changeAppearance() {
  if (DialogBoxParamW(hInst, MAKEINTRESOURCEW(IDD_APPEARANCE), hwnd, appearanceProc, 0) == IDOK) invalidate();
}

// Help > Contents: how the program works, for every game.
void showContents() {
  std::wstring text = std::to_wstring(gameList().size()) +
                      L" solitaire games, from GNOME AisleRiot. Choose one with Game > Select Game, or from Game > "
                      L"Recently Played. The menu named after the game has its options, and Help > (the game's name) "
                      L"explains its rules.\n\n" +
                      CONTROLS +
                      L"\n\nGame > Save Game As keeps a game to finish later, in your Saved Games folder; Game > Open "
                      L"Saved Game opens it again. Game > Change Appearance (F7) changes how the cards and table "
                      L"look.";
  taskDialog(APP_NAME, L"AisleRiot Solitaire", text, {});
}

void showGameHelp() { taskDialog(APP_NAME, tr(game->name()), game->rules(), {}, CONTROLS); }

// Help > Keyboard Shortcuts, grouped as in AisleRiot's shortcuts window.
void showShortcuts() {
  std::wstring text = std::wstring(L"General\n") +
                      L"    Ctrl+N\tStart a new game\n"
                      L"    Ctrl+O\tSelect Game\n"
                      L"    Ctrl+D\tDeal\n"
                      L"    Ctrl+Z\tUndo\n"
                      L"    Ctrl+Shift+Z\tRedo\n"
                      L"    F11\tFullscreen\n"
                      L"    Ctrl+W\tClose window\n\n"
                      L"Help\n"
                      L"    Ctrl+H\tShow a hint\n"
                      L"    F1\tShow Help\n"
                      L"    Shift+F1\tShow Help for this game\n"
                      L"    Ctrl+F1\tShow Keyboard Shortcuts\n\n"
                      L"Also in this version\n"
                      L"    F3\tMove cards to foundations\n"
                      L"    Ctrl+S\tSave game as\n"
                      L"    Ctrl+Shift+O\tOpen saved game\n"
                      L"    F2, H, Ctrl+Y, F4\tNew game, hint, redo and statistics, as in the Windows games";
  taskDialog(APP_NAME, tr(L"Keyboard Shortcuts"), text, {});
}

void setOption(bool& flag, const wchar_t* name, bool on) {
  flag = on;
  regSet(L"", name, on ? 1 : 0);
  updateMenu();
}

LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  LRESULT handled;
  if (darkMenuBarMessage(h, msg, wp, lp, handled)) return handled;
  switch (msg) {
    case WM_CREATE:
      hwnd = h;
      hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, h,
                                (HMENU)1, hInst, nullptr);
      SetWindowSubclass(hStatus, statusProc, 1, 0);
      createToolbar();
      applyColors(true);
      SetTimer(h, TIMER_CLOCK, 1000, nullptr);
      return 0;
    case WM_SETTINGCHANGE:
      // Windows' light or dark app mode changed.
      if (lp && lstrcmpiW((LPCWSTR)lp, L"ImmersiveColorSet") == 0 && colorMode == COLORS_AUTO) applyColors();
      break;
    case WM_SIZE:
      layoutStatus(LOWORD(lp), HIWORD(lp));
      invalidate();
      return 0;
    case WM_GETMINMAXINFO: {
      auto* mm = (MINMAXINFO*)lp;
      mm->ptMinTrackSize.x = 640;
      mm->ptMinTrackSize.y = 480;
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_NOTIFY: {
      // The toolbar is transparent; paint the band behind it as Windows'
      // themed toolbars (rebars) are painted, instead of leaving it black.
      auto* nm = (NMHDR*)lp;
      if (nm->hwndFrom == hToolbar && nm->code == NM_CUSTOMDRAW) {
        auto* cd = (NMTBCUSTOMDRAW*)lp;
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) {
          RECT r;
          GetClientRect(hToolbar, &r);
          if (darkChrome) {
            HBRUSH bg = CreateSolidBrush(DARK_BAR);
            FillRect(cd->nmcd.hdc, &r, bg);
            DeleteObject(bg);
            return CDRF_NOTIFYITEMDRAW;
          }
          HTHEME th = IsAppThemed() ? OpenThemeData(hToolbar, L"Rebar") : nullptr;
          if (th) {
            DrawThemeBackground(th, cd->nmcd.hdc, RP_BACKGROUND, 0, &r, nullptr);
            CloseThemeData(th);
          } else {
            FillRect(cd->nmcd.hdc, &r, GetSysColorBrush(COLOR_BTNFACE));
          }
          return CDRF_DODEFAULT;
        }
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT && darkChrome) {
          // The light toolbar's highlight would glare on the dark one.
          UINT st = cd->nmcd.uItemState;
          if (st & (CDIS_HOT | CDIS_SELECTED | CDIS_CHECKED)) {
            HBRUSH bg = CreateSolidBrush((st & CDIS_SELECTED) ? DARK_PRESSED : DARK_HOT);
            FillRect(cd->nmcd.hdc, &cd->nmcd.rc, bg);
            DeleteObject(bg);
          }
          return TBCDRF_NOBACKGROUND | TBCDRF_NOEDGES | TBCDRF_NOETCHEDEFFECT;
        }
      }
      return 0;
    }
    case WM_PAINT:
      paint();
      return 0;
    case WM_LBUTTONDOWN:
      onLDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp) - boardY);
      return 0;
    case WM_LBUTTONDBLCLK:
      onDouble(GET_X_LPARAM(lp), GET_Y_LPARAM(lp) - boardY);
      return 0;
    case WM_MOUSEMOVE:
      onMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp) - boardY);
      return 0;
    case WM_LBUTTONUP:
      onLUp(GET_X_LPARAM(lp), GET_Y_LPARAM(lp) - boardY);
      return 0;
    case WM_CAPTURECHANGED:
      if ((HWND)lp != h && mouseDown) {
        mouseDown = dragPending = false;
        view.drag.active = false;
        invalidate();
      }
      return 0;
    case WM_RBUTTONUP:
      autoplay();
      return 0;
    case WM_TIMER:
      if (wp == TIMER_CLOCK && started && !over) {
        ++elapsed;
        updateStatus();
      } else if (wp == TIMER_HINT) {
        clearHint();
        invalidate();
      }
      return 0;
    case WM_COMMAND: {
      int id = LOWORD(wp);
      if (id == ID_APPEARANCE) {
        changeAppearance();
      } else if (id >= ID_LANG0 && id < ID_LANG0 + 2 + TR_LANGUAGE_COUNT && id < ID_LANG_END) {
        languageSetting = id == ID_LANG0 ? "" : id == ID_LANG0 + 1 ? "en" : TR_LANGUAGES[id - ID_LANG0 - 2].locale;
        regSetStr(L"Language", std::wstring(languageSetting.begin(), languageSetting.end()));
        setLanguage(languageSetting == "en" ? "-" : languageSetting.c_str());
        // Rebuild the menus in the new language.
        HMENU old = hMenu;
        buildMenu();
        if (!fullscreen) SetMenu(h, hMenu);
        DestroyMenu(old);
        rebuildOptionsMenu();
        rebuildRecentMenu();
        rebuildControlMenu();
        relabelToolbar();
        updateMenu();
        updateStatus();
        SetWindowTextW(h, (std::wstring(APP_NAME) + L" – " + tr(game->name())).c_str());
      } else if (id == ID_ADD_STYLES) {
        addCardStyles();
      } else if (id >= ID_OPTION0 && id < ID_OPTION0 + (int)game->optionNames().size()) {
        if (id - ID_OPTION0 != game->option) {
          abandon();
          regSet(L"Options", gameList()[gameIdx].name, (DWORD)(id - ID_OPTION0));
          startGame(gameIdx, randomSeed(), id - ID_OPTION0);
        }
      } else if (id >= ID_RECENT0 && id < ID_RECENT0 + MAX_RECENT) {
        playGame(recentGame(id - ID_RECENT0));
      } else {
        switch (id) {
          case ID_NEW: newGame(); break;
          case ID_SAVE: saveGameAs(); break;
          case ID_OPEN: openSavedGame(); break;
          case ID_RESTART: restartGame(); break;
          case ID_UNDO: undo(); break;
          case ID_REDO: redo(); break;
          case ID_DEAL: dealCards(); break;
          case ID_HINT: hint(); break;
          case ID_AUTOPLAY: autoplay(); break;
          case ID_STATS: showStats(); break;
          case ID_SELECT: selectGame(); break;
          case ID_EXIT: SendMessageW(h, WM_CLOSE, 0, 0); break;
          case ID_FULLSCREEN: setFullscreen(!fullscreen); break;
          case ID_LEAVE_FULLSCREEN:
            clearSelection();
            setFullscreen(false);
            break;
          case ID_TOOLBAR:
            setOption(showToolbar, L"ShowToolbar", !showToolbar);
            relayout();
            break;
          case ID_STATUSBAR:
            setOption(showStatusbar, L"ShowStatusbar", !showStatusbar);
            relayout();
            break;
          case ID_CLICKMOVE:
            setOption(clickToMove, L"ClickToMove", !clickToMove);
            clearSelection();
            break;
          case ID_SOUND: setOption(soundOn, L"Sound", !soundOn); break;
          case ID_HELP: showContents(); break;
          case ID_HELP_GAME: showGameHelp(); break;
          case ID_SHORTCUTS: showShortcuts(); break;
          case ID_ABOUT:
            taskDialog(APP_NAME, L"AisleRiot Solitaire for Windows",
                       L"Version 1.0.2\n\nA native Windows collection of patience games, based on the games in "
                       L"GNOME AisleRiot.\n\n" +
                           std::to_wstring(gameList().size()) +
                           L" games included.\n\nFree software under the GNU General Public License, version 3 "
                           L"or later.",
                       {});
            break;
        }
      }
      return 0;
    }
    case WM_CLOSE:
      saveInProgress();
      setFullscreen(false);
      regSet(L"", L"Maximized", IsZoomed(h) ? 1 : 0);
      DestroyWindow(h);
      return 0;
    case WM_DESTROY:
      KillTimer(h, TIMER_CLOCK);
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(h, msg, wp, lp);
}

// ------------------------------------------------------------ command-line tools

std::string utf8(const std::wstring& s) {
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr);
  std::string o(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], n, nullptr, nullptr);
  return o;
}

bool pngEncoder(CLSID* clsid) {
  UINT num = 0, size = 0;
  Gdiplus::GetImageEncodersSize(&num, &size);
  if (!size) return false;
  std::vector<uint8_t> buf(size);
  auto* info = (Gdiplus::ImageCodecInfo*)buf.data();
  Gdiplus::GetImageEncoders(num, size, info);
  for (UINT k = 0; k < num; ++k)
    if (wcscmp(info[k].MimeType, L"image/png") == 0) {
      *clsid = info[k].Clsid;
      return true;
    }
  return false;
}

bool savePng(Gdiplus::Bitmap& bmp, const std::wstring& path) {
  CLSID png;
  return pngEncoder(&png) && bmp.Save(path.c_str(), &png, nullptr) == Gdiplus::Ok;
}

int findGame(const std::wstring& s) {
  const auto& list = gameList();
  for (int k = 0; k < (int)list.size(); ++k)
    if (_wcsicmp(list[k].name, s.c_str()) == 0) return k;
  if (s.empty() || s.find_first_not_of(L"0123456789") != std::wstring::npos) return -1;
  int k = _wtoi(s.c_str());
  return k < (int)list.size() ? k : -1;
}

// --render GAME SEED OUT.png [W H [STEPS [STYLE [BACK [FELT]]]]]
int cliRender(const std::vector<std::wstring>& a) {
  if (a.size() < 5) return 2;
  int gi = findGame(a[2]);
  if (gi < 0) return 3;
  int W = a.size() > 5 ? _wtoi(a[5].c_str()) : 1024, H = a.size() > 6 ? _wtoi(a[6].c_str()) : 720;
  int steps = a.size() > 7 ? _wtoi(a[7].c_str()) : 0;
  auto g = gameList()[gi].make();
  g->newDeal((uint32_t)_wtoi(a[3].c_str()));
  std::unordered_set<uint64_t> seen{g->hash()};
  for (int k = 0; k < steps && greedyStep(*g, seen); ++k) {
  }
  View v;
  if (a.size() > 8 && !applyStyle(v, a[8])) return 5;
  if (a.size() > 9) v.back = _wtoi(a[9].c_str());
  if (a.size() > 10) v.felt = _wtoi(a[10].c_str());
  v.layout(*g, W, H);
  if (steps < 0) {  // show a hint and a drag in progress, for checking the overlays
    auto ms = g->hintMoves();
    if (!ms.empty()) {
      v.hintSrc = ms[0].src;
      v.hintIdx = ms[0].idx;
      v.hintDst = ms[0].dst;
      auto b = v.cardBoxes(*g, ms[0].src);
      v.drag.active = true;
      v.drag.src = ms[0].src;
      v.drag.idx = ms[0].idx;
      v.drag.gx = 10;
      v.drag.gy = 10;
      v.drag.mx = b[ms[0].idx].x + 40;
      v.drag.my = b[ms[0].idx].y + 60;
    }
  }
  Gdiplus::Bitmap bmp(W, H, PixelFormat32bppARGB);
  {
    Gdiplus::Graphics gr(&bmp);
    v.render(gr, *g);
  }
  return savePng(bmp, a[4]) ? 0 : 4;
}

// --cards STYLE OUT.png [CARDW] : every card of a style, with its jokers and backs
int cliCards(const std::vector<std::wstring>& a) {
  if (a.size() < 4) return 2;
  View v;
  if (!applyStyle(v, a[2])) return 5;
  v.cw = a.size() > 4 ? (float)_wtoi(a[4].c_str()) : 100.f;
  if (v.cw < 16) return 2;
  v.ch = std::floor(v.cw * CARD_H);
  const float gap = 8;
  int W = (int)(13 * (v.cw + gap) + gap), H = (int)(5 * (v.ch + gap) + gap);
  v.w = W;
  v.h = H;
  Gdiplus::Bitmap bmp(W, H, PixelFormat32bppARGB);
  {
    Gdiplus::Graphics gr(&bmp);
    gr.Clear(Gdiplus::Color(255, 0, 100, 40));
    auto at = [&](int col, int row, const Card& c) {
      v.drawCard(gr, c, gap + col * (v.cw + gap), gap + row * (v.ch + gap));
    };
    Card c;
    c.up = true;
    for (int s = 0; s < 4; ++s)
      for (int r = 1; r <= 13; ++r) {
        c.suit = (int8_t)s;
        c.rank = (int8_t)r;
        at(r - 1, s, c);
      }
    c.rank = 14;
    c.suit = 0;
    at(0, 4, c);
    c.suit = 2;
    at(1, 4, c);
    c.up = false;
    for (int b = 0; b < BACK_COUNT; ++b) {
      v.back = b;
      at(3 + b, 4, c);
    }
  }
  return savePng(bmp, a[3]) ? 0 : 4;
}

// --savetest DIR : for every game and option, play a few moves, save the game
// to a file in DIR with the real save code, load it back and compare.
int cliSaveTest(const std::vector<std::wstring>& a) {
  if (a.size() < 3) return 2;
  int failures = 0;
  std::wstring out;
  for (int gi = 0; gi < (int)gameList().size(); ++gi) {
    int nopt = std::max<int>(1, (int)gameList()[gi].make()->optionNames().size());
    for (int opt = 0; opt < nopt; ++opt) {
      startGame(gi, 4242, opt);
      std::unordered_set<uint64_t> seen{game->hash()};
      for (int k = 0; k < 15 && greedyStep(*game, seen); ++k) {
      }
      started = true;
      elapsed = 77 + gi;
      movesMade = 15;
      uint64_t h = game->hash();
      std::wstring path = a[2] + L"\\t" + std::to_wstring(gi) + L"_" + std::to_wstring(opt) + L".aisleriot";
      std::wstring err;
      bool ok = writeSaveFile(path);
      startGame((gi + 1) % (int)gameList().size(), 1);  // something else in between
      ok = ok && readSaveFile(path, err);
      ok = ok && gameIdx == gi && game->option == opt && game->hash() == h && elapsed == 77 + gi && movesMade == 15;
      DeleteFileW(path.c_str());
      if (!ok) {
        ++failures;
        out += std::wstring(gameList()[gi].name) + L" option " + std::to_wstring(opt) + L": FAIL " + err + L"\n";
      }
    }
  }
  out += failures ? L"FAILED\n" : L"ALL OK\n";
  std::string u = utf8(out);
  fwrite(u.data(), 1, u.size(), stdout);
  return failures ? 1 : 0;
}

// --menus LOCALE OUT.txt : the menus as built in a language ("en" for English)
void dumpMenu(HMENU m, int depth, std::wstring& out) {
  for (int k = 0; k < GetMenuItemCount(m); ++k) {
    wchar_t text[256] = L"";
    GetMenuStringW(m, k, text, 256, MF_BYPOSITION);
    out += std::wstring(depth * 2, L' ') + (text[0] ? text : L"----") + L"\n";
    if (HMENU sub = GetSubMenu(m, k)) dumpMenu(sub, depth + 1, out);
  }
}

int cliMenus(const std::vector<std::wstring>& a) {
  if (a.size() < 4) return 2;
  std::string loc(a[2].begin(), a[2].end());
  setLanguage(loc == "en" ? "-" : loc.c_str());
  buildMenu();
  startGame(findGame(L"Klondike"), 1);
  std::wstring out;
  dumpMenu(hMenu, 0, out);
  updateStatus();
  out += L"\n" + statsText(Stats()) + L"\n";
  FILE* f = _wfopen(a[3].c_str(), L"wb");
  if (!f) return 4;
  std::string u = utf8(out);
  fwrite(u.data(), 1, u.size(), f);
  fclose(f);
  return 0;
}

// --uitest OUT.txt : the menus' rules and the mouse code, without a window:
// Click to Move and dragging play the first hinted move of some deals, Deal
// is in Control only for games with a stock, and Restart, Hint and the game
// options are enabled when AisleRiot enables them.
int cliUiTest(const std::vector<std::wstring>& a) {
  if (a.size() < 3) return 2;
  std::wstring out;
  int failures = 0;
  auto expect = [&](bool ok, const std::wstring& what) {
    if (!ok) ++failures;
    out += (ok ? L"ok    " : L"FAIL  ") + what + L"\n";
  };
  auto grayed = [](int id) { return (GetMenuState(hMenu, id, MF_BYCOMMAND) & MF_GRAYED) != 0; };
  auto present = [](HMENU m, int id) { return GetMenuState(m, id, MF_BYCOMMAND) != (UINT)-1; };
  boardW = 1000;
  boardH = 700;
  buildMenu();
  int klondike = findGame(L"Klondike"), freecell = findGame(L"FreeCell");

  startGame(klondike, 7);
  wchar_t text[128] = L"";
  GetMenuStringW(hMenu, OPTIONS_MENU_POS, text, 128, MF_BYPOSITION);
  expect(std::wstring(text) == L"Klondike", L"the game's menu is called Klondike");
  expect(present(hControlMenu, ID_DEAL), L"Klondike has Control > Deal");
  expect(present(hMenu, ID_APPEARANCE), L"Game has Change Appearance");
  {
    HMENU viewMenu = GetSubMenu(hMenu, 1);
    bool submenus = false;
    for (int k = 0; k < GetMenuItemCount(viewMenu); ++k)
      if (GetSubMenu(viewMenu, k) && GetSubMenu(viewMenu, k) != hLangMenu) submenus = true;
    expect(!submenus, L"View has no card style, back or background menus");
  }
  expect(grayed(ID_RESTART) && grayed(ID_UNDO), L"Restart and Undo grayed before the first move");
  expect(!grayed(ID_OPTION0), L"options enabled before the first move");
  dealCards();
  expect(undoStack.size() == 1, L"Deal deals");
  expect(!grayed(ID_RESTART) && !grayed(ID_UNDO), L"Restart and Undo enabled after a move");
  expect(grayed(ID_OPTION0), L"options grayed once the game has started");
  {
    std::vector<uint8_t> saved = packGame();
    startGame(freecell, 1);
    expect(unpackGame(klondike, saved), L"a saved Klondike game opens");
    updateMenu();
    expect(undoStack.empty() && !grayed(ID_RESTART), L"Restart enabled in an opened saved game");
    expect(grayed(ID_OPTION0), L"options grayed in an opened saved game");
  }

  startGame(freecell, 7);
  expect(!present(hControlMenu, ID_DEAL), L"FreeCell has no Control > Deal");
  expect(present(hControlMenu, ID_HINT) && present(hControlMenu, ID_CLICKMOVE), L"FreeCell's Control menu is complete");

  // A point on card `i` of pile `p` that isn't covered by the next card.
  auto at = [](int p, int i, int& x, int& y) {
    const Pile& pl = game->piles[p];
    if (pl.cards.empty()) {
      Box b = view.slot(*game, p);
      x = (int)(b.x + b.w / 2);
      y = (int)(b.y + b.h / 2);
      return;
    }
    auto b = view.cardBoxes(*game, p);
    int k = i < 0 ? (int)b.size() - 1 : i;
    x = (int)(b[k].x + b[k].w / 2);
    y = (int)(b[k].y + std::min(b[k].h / 2, view.cw * 0.12f));
  };
  int clickOk = 0, dragOk = 0, deselectOk = 0, tried = 0;
  for (int gi : {klondike, freecell, findGame(L"Spider"), findGame(L"Yukon")})
    for (uint32_t seed = 1; seed <= 15; ++seed) {
      startGame(gi, seed);
      auto ms = game->hintMoves();
      if (ms.empty() || ms[0].src == game->stock) continue;
      Move m = ms[0];
      ++tried;
      uint64_t before = game->hash();
      int sx, sy, dx, dy;
      at(m.src, m.idx, sx, sy);
      at(m.dst, -1, dx, dy);
      // Click to Move: select, click the selected card again, select, move.
      clickToMove = true;
      onLDown(sx, sy);
      onLUp(sx, sy);
      bool selected = view.selSrc == m.src && view.selIdx == m.idx;
      onLDown(sx, sy);
      onLUp(sx, sy);
      if (selected && view.selSrc < 0) ++deselectOk;
      onLDown(sx, sy);
      onLUp(sx, sy);
      onLDown(dx, dy);
      onLUp(dx, dy);
      if (selected && undoStack.size() == 1 && game->hash() != before && view.selSrc < 0) ++clickOk;
      // Dragging, with Click to Move off.
      startGame(gi, seed);
      clickToMove = false;
      onLDown(sx, sy);
      onMove(dx, dy);
      onLUp(dx, dy);
      if (undoStack.size() == 1 && game->hash() != before) ++dragOk;
    }
  clickToMove = false;
  out += L"      " + std::to_wstring(tried) + L" deals tried\n";

  // Every icon of every theme, light and dark, at every size.
  {
    int drawn = 0, wanted = 0;
    for (int t = 0; t < THEME_COUNT; ++t) {
      if (!themeAvailable(t)) continue;
      for (bool dark : {false, true})
        for (int k = 0; k < (t == THEME_PAINTED ? (int)TI_COUNT : (int)IC_COUNT); ++k)
          for (int size : ICON_SIZES) {
            ++wanted;
            Gdiplus::Bitmap b(size, size, PixelFormat32bppPARGB);
            Gdiplus::Graphics g(&b);
            if (drawThemeIcon(g, t, k, size, dark)) ++drawn;
          }
    }
    expect(drawn == wanted, L"every theme draws all its icons, light and dark (" + std::to_wstring(drawn) + L" of " +
                                std::to_wstring(wanted) + L")");
    bool distinct = true;
    for (int t : {THEME_ADWAITA, THEME_FAENZA, THEME_PAPIRUS}) distinct &= iconSet(t, true) != iconSet(t, false);
    expect(distinct && iconSet(THEME_GNOME, true) == SET_GNOME,
           L"Adwaita, Faenza and Papirus have dark sets; Adwaita Legacy uses its colour icons");
  }
  // Light or dark: the setting, else Windows' AppsUseLightTheme (0 is dark).
  {
    int saved = colorMode;
    colorMode = COLORS_LIGHT;
    bool light = !wantDark();
    colorMode = COLORS_DARK;
    bool dark = wantDark();
    colorMode = COLORS_AUTO;
    bool autoOk = wantDark() == systemUsesDark();
    colorMode = saved;
    expect(light && dark && autoOk, std::wstring(L"Light, Dark and Automatic colours (Windows is now in ") +
                                        (systemUsesDark() ? L"dark" : L"light") + L" mode)");
  }
  expect(tried > 20 && clickOk == tried, L"Click to Move plays the hinted move (" + std::to_wstring(clickOk) + L")");
  expect(deselectOk == tried, L"clicking the selected card deselects it (" + std::to_wstring(deselectOk) + L")");
  expect(dragOk == tried, L"dragging plays the hinted move (" + std::to_wstring(dragOk) + L")");
  out += failures ? L"FAILED\n" : L"ALL OK\n";
  FILE* f = _wfopen(a[2].c_str(), L"wb");
  if (!f) return 4;
  std::string u = utf8(out);
  fwrite(u.data(), 1, u.size(), f);
  fclose(f);
  return failures ? 1 : 0;
}

// --icons DIR : app icon PNGs at the standard sizes
int cliIcons(const std::vector<std::wstring>& a) {
  if (a.size() < 3) return 2;
  for (int s : {16, 20, 24, 32, 40, 48, 64, 256}) {
    Gdiplus::Bitmap bmp(s, s, PixelFormat32bppARGB);
    {
      Gdiplus::Graphics g(&bmp);
      DrawAppIcon(g, s);
    }
    if (!savePng(bmp, a[2] + L"\\icon_" + std::to_wstring(s) + L".png")) return 4;
  }
  // Each theme's icons in a row (the toolbar's first), at the sizes used from
  // 96 to 192 dpi: the light sets on a light toolbar, the dark ones on a dark one.
  for (bool dark : {false, true})
    for (int s : {16, 24, 36, 48}) {
      Gdiplus::Bitmap bmp(s * IC_COUNT + 4 * (IC_COUNT + 1), (s + 4) * THEME_COUNT + 4, PixelFormat32bppARGB);
      {
        Gdiplus::Graphics g(&bmp);
        g.Clear(dark ? Gdiplus::Color(255, 32, 32, 32) : Gdiplus::Color(255, 240, 240, 240));
        for (int t = 0; t < THEME_COUNT; ++t)
          for (int k = 0; k < IC_COUNT; ++k) {
            g.ResetTransform();
            g.TranslateTransform((float)(4 + k * (s + 4)), (float)(4 + t * (s + 4)));
            drawThemeIcon(g, THEME_ORDER[t], k, s, dark);
          }
      }
      std::wstring name = dark ? L"\\icons_dark_" : L"\\icons_";
      if (!savePng(bmp, a[2] + name + std::to_wstring(s) + L".png")) return 4;
    }
  return 0;
}

// --selftest OUT.txt [DEALS] : deal, play greedily and check invariants for every game
// --fittest OUT.txt : for every game, the card size at a few window sizes and
// how tightly its fanned columns squeeze while playing (the smallest gap
// between face-up cards, in card widths; 0.27 is no squeeze). Under 0.12 is
// tight but shows the top of each card's corner; under 0.05 fails.
int cliFitTest(const std::vector<std::wstring>& a) {
  if (a.size() < 3) return 2;
  const int sizes[][2] = {{1045, 610}, {1350, 700}, {800, 540}};
  std::wstring out;
  int failures = 0;
  for (const auto& info : gameList()) {
    std::wstring line = info.name;
    line.resize(24, L' ');
    bool bad = false, tight = false;
    for (const auto& sz : sizes) {
      float minGap = 0.27f;
      View v;
      for (int s = 1; s <= 20; ++s) {
        auto g = info.make();
        g->option = g->defaultOption();
        g->newDeal((uint32_t)s);
        v.layout(*g, sz[0], sz[1]);
        std::unordered_set<uint64_t> seen{g->hash()};
        for (int step = 0; step < 400; ++step) {
          for (int p = 0; p < (int)g->piles.size(); ++p) {
            const Pile& pl = g->piles[p];
            if (pl.fan != Fan::Down || pl.cards.size() < 2) continue;
            auto b = v.cardBoxes(*g, p);
            for (size_t k = 0; k + 1 < b.size(); ++k)
              if (pl.cards[k].up) minGap = std::min(minGap, (b[k + 1].y - b[k].y) / v.cw);
          }
          if (g->won() || !greedyStep(*g, seen)) break;
        }
      }
      wchar_t buf[64];
      swprintf(buf, 64, L"  %dx%d: card %3.0f px, gap %.2f", sz[0], sz[1], v.cw, minGap);
      line += buf;
      if (minGap < 0.05f) bad = true;
      if (minGap < 0.12f) tight = true;
    }
    if (bad) ++failures;
    out += (bad ? L"FAIL  " : tight ? L"tight " : L"ok    ") + line + L"\n";
  }
  out += failures ? L"FAILED\n" : L"ALL OK\n";
  std::string u = utf8(out);
  FILE* f = _wfopen(a[2].c_str(), L"wb");
  if (!f) return 3;
  fwrite(u.data(), 1, u.size(), f);
  fclose(f);
  return failures ? 1 : 0;
}

int cliSelfTest(const std::vector<std::wstring>& a) {
  if (a.size() < 3) return 2;
  int deals = a.size() > 3 ? _wtoi(a[3].c_str()) : 50;
  std::wstring out;
  int failures = 0;
  for (const auto& info : gameList())
  for (int opt = 0, nopt = std::max<int>(1, (int)info.make()->optionNames().size()); opt < nopt; ++opt) {
    std::wstring label = info.name;
    if (nopt > 1) label += std::wstring(L" / ") + info.make()->optionNames()[opt];
    int wins = 0, totalSteps = 0;
    std::wstring err;
    for (int s = 1; s <= deals && err.empty(); ++s) {
      auto g = info.make();
      g->option = opt;
      g->newDeal((uint32_t)s);
      if (std::wstring(g->name()) != info.name) err = L"name mismatch";
      if (err.empty() && !g->checkCards(&err)) err = L"deal: " + err;
      if (err.empty() && g->won()) err = L"won at start";
      if (err.empty()) {
        auto bytes = g->serialize();
        uint64_t h = g->hash();
        auto g2 = info.make();
        g2->option = opt;
        g2->newDeal((uint32_t)s);
        if (!g2->deserialize(bytes) || g2->hash() != h) err = L"serialize round-trip";
        auto g3 = info.make();
        g3->option = opt;
        g3->newDeal((uint32_t)s);
        if (g3->hash() != h) err = L"deal not deterministic";
      }
      std::unordered_set<uint64_t> seen{g->hash()};
      int steps = 0;
      while (err.empty() && steps < 5000 && !g->won()) {
        Snapshot before = g->save();
        uint64_t hb = g->hash();
        if (!greedyStep(*g, seen)) break;
        ++steps;
        if (!g->checkCards(&err)) {
          err = L"step " + std::to_wstring(steps) + L": " + err;
          break;
        }
        Snapshot after = g->save();
        uint64_t ha = g->hash();
        g->restore(before);
        if (g->hash() != hb) err = L"undo mismatch";
        g->restore(after);
        if (g->hash() != ha) err = L"redo mismatch";
      }
      if (err.empty()) {
        View v;
        v.layout(*g, 1000, 700);
        Gdiplus::Bitmap bmp(1000, 700, PixelFormat32bppARGB);
        Gdiplus::Graphics gr(&bmp);
        v.render(gr, *g);
        int p, i;
        v.hit(*g, 500, 300, p, i);
      }
      if (g->won()) ++wins;
      totalSteps += steps;
      if (!err.empty()) err = L"deal " + std::to_wstring(s) + L": " + err;
    }
    wchar_t line[256];
    swprintf(line, 256, L"%-38ls %s  greedy wins %3d/%d  avg steps %d  %ls\n", label.c_str(),
             err.empty() ? "ok  " : "FAIL", wins, deals, deals ? totalSteps / deals : 0, err.c_str());
    out += line;
    if (!err.empty()) ++failures;
  }
  out += failures ? L"FAILED\n" : L"ALL OK\n";
  FILE* f = _wfopen(a[2].c_str(), L"wb");
  if (!f) return 4;
  std::string s = utf8(out);
  fwrite(s.data(), 1, s.size(), f);
  fclose(f);
  return failures ? 1 : 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
  hInst = inst;
  Gdiplus::GdiplusStartupInput gsi;
  ULONG_PTR gdipToken;
  Gdiplus::GdiplusStartup(&gdipToken, &gsi, nullptr);

  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  std::vector<std::wstring> args(argv, argv + argc);
  LocalFree(argv);
  if (args.size() > 1) {
    int rc = -1;
    if (args[1] == L"--render") rc = cliRender(args);
    if (args[1] == L"--icons") rc = cliIcons(args);
    if (args[1] == L"--cards") rc = cliCards(args);
    if (args[1] == L"--savetest") rc = cliSaveTest(args);
    if (args[1] == L"--menus") rc = cliMenus(args);
    if (args[1] == L"--uitest") rc = cliUiTest(args);
    if (args[1] == L"--selftest") rc = cliSelfTest(args);
    if (args[1] == L"--fittest") rc = cliFitTest(args);
    if (args[1] == L"--register-gameux") rc = GamesExplorer(true);
    if (args[1] == L"--unregister-gameux") rc = GamesExplorer(false);
    if (rc != -1) {
      Gdiplus::GdiplusShutdown(gdipToken);
      return rc;
    }
  }

  INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_BAR_CLASSES | ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof wc;
  wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
  wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                 GetSystemMetrics(SM_CYSMICON), 0);
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.lpszClassName = L"AisleRiotWindow";
  RegisterClassExW(&wc);

  view.back = (int)std::min<DWORD>(regGet(L"", L"CardBack", 0), BACK_COUNT - 1);
  view.felt = (int)std::min<DWORD>(regGet(L"", L"Background", 0), FELT_COUNT - 1);
  showToolbar = regGet(L"", L"ShowToolbar", 1) != 0;
  showStatusbar = regGet(L"", L"ShowStatusbar", 1) != 0;
  clickToMove = regGet(L"", L"ClickToMove", 0) != 0;
  soundOn = regGet(L"", L"Sound", 0) != 0;
  iconTheme = (int)std::min<DWORD>(regGet(L"", L"IconTheme", THEME_GNOME), THEME_COUNT - 1);
  colorMode = (int)std::min<DWORD>(regGet(L"", L"Colors", COLORS_AUTO), COLORS_COUNT - 1);
  darkChrome = wantDark();
  darkMenus = setDarkMenus(darkChrome);
  if (!themeAvailable(iconTheme)) iconTheme = THEME_PAINTED;
  menuIcons = regGet(L"", L"MenuIcons", 1) != 0;
  std::wstring style = regGetStr(L"CardStyle");
  if (!style.empty()) applyStyle(view, style, &styleSetting);  // stays Standard if the pictures are gone
  {
    std::wstring lang = regGetStr(L"Language");
    languageSetting.assign(lang.begin(), lang.end());
    setLanguage(languageSetting == "en" ? "-" : languageSetting.c_str());
  }
  buildMenu();

  RECT wa;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
  int ww = std::min(1280, (int)((wa.right - wa.left) * 0.8)), wh = std::min(900, (int)((wa.bottom - wa.top) * 0.85));
  CreateWindowExW(0, wc.lpszClassName, APP_NAME, WS_OVERLAPPEDWINDOW, wa.left + (wa.right - wa.left - ww) / 2,
                  wa.top + (wa.bottom - wa.top - wh) / 2, ww, wh, nullptr, hMenu, inst, nullptr);
  if (!hwnd) return 1;

  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  // A saved game file given on the command line (double-clicked in Explorer).
  std::wstring openErr;
  bool opened = false;
  if (args.size() > 1 && GetFileAttributesW(args[1].c_str()) != INVALID_FILE_ATTRIBUTES &&
      !(GetFileAttributesW(args[1].c_str()) & FILE_ATTRIBUTE_DIRECTORY)) {
    opened = readSaveFile(args[1], openErr);
  }
  if (!opened && !resumeSaved()) {
    int idx = std::max(0, findGame(regGetStr(L"GameName")));
    if (args.size() > 1 && findGame(args[1]) >= 0) idx = findGame(args[1]);
    startGame(idx, randomSeed());
  }
  if (regGet(L"", L"Maximized", 0)) show = SW_SHOWMAXIMIZED;
  ShowWindow(hwnd, show);
  UpdateWindow(hwnd);
  if (!openErr.empty()) taskDialog(APP_NAME, L"The saved game could not be opened", openErr, {});

  // AisleRiot's shortcuts, then this version's own, then the Windows games'
  // (F2, H, Ctrl+Y, F4), which still work.
  ACCEL acc[] = {
      {FVIRTKEY | FCONTROL, 'N', ID_NEW},
      {FVIRTKEY | FCONTROL, 'O', ID_SELECT},
      {FVIRTKEY | FCONTROL, 'W', ID_EXIT},
      {FVIRTKEY, VK_F11, ID_FULLSCREEN},
      {FVIRTKEY | FCONTROL, 'Z', ID_UNDO},
      {FVIRTKEY | FCONTROL | FSHIFT, 'Z', ID_REDO},
      {FVIRTKEY | FCONTROL, 'D', ID_DEAL},
      {FVIRTKEY | FCONTROL, 'H', ID_HINT},
      {FVIRTKEY, VK_F1, ID_HELP},
      {FVIRTKEY | FSHIFT, VK_F1, ID_HELP_GAME},
      {FVIRTKEY | FCONTROL, VK_F1, ID_SHORTCUTS},
      {FVIRTKEY | FCONTROL | FSHIFT, VK_OEM_2, ID_SHORTCUTS},  // Ctrl+?
      {FVIRTKEY | FCONTROL, VK_OEM_2, ID_SHORTCUTS},
      {FVIRTKEY, VK_ESCAPE, ID_LEAVE_FULLSCREEN},
      {FVIRTKEY, VK_F3, ID_AUTOPLAY},
      {FVIRTKEY | FCONTROL, 'S', ID_SAVE},
      {FVIRTKEY | FCONTROL | FSHIFT, 'O', ID_OPEN},
      {FVIRTKEY, VK_F2, ID_NEW},
      {FVIRTKEY, 'H', ID_HINT},
      {FVIRTKEY | FCONTROL, 'Y', ID_REDO},
      {FVIRTKEY, VK_F4, ID_STATS},
      {FVIRTKEY, VK_F7, ID_APPEARANCE},
  };
  HACCEL hAcc = CreateAcceleratorTableW(acc, (int)(sizeof acc / sizeof acc[0]));
  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0) > 0) {
    if (!TranslateAcceleratorW(hwnd, hAcc, &m)) {
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
  }
  DestroyAcceleratorTable(hAcc);
  if (memDC) {
    SelectObject(memDC, memOld);
    DeleteObject(memBmp);
    DeleteDC(memDC);
  }
  game.reset();
  view.release();
  Gdiplus::GdiplusShutdown(gdipToken);
  return 0;
}

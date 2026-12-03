// AisleRiot Solitaire for Windows: the Win32 application shell.
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <knownfolders.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

enum : int {
  ID_NEW = 100, ID_RESTART, ID_UNDO, ID_REDO, ID_HINT, ID_AUTOPLAY, ID_STATS, ID_EXIT, ID_HELP, ID_ABOUT,
  ID_ADD_STYLES, ID_SAVE, ID_OPEN, ID_BACK0 = 200, ID_FELT0 = 220, ID_STYLE0 = 240, ID_GAME0 = 300,
  ID_OPTION0 = 400, ID_LANG0 = 420, ID_LANG_END = 520
};
const int MAX_OPTIONS = ID_LANG0 - ID_OPTION0;
enum : UINT_PTR { TIMER_CLOCK = 1, TIMER_HINT = 2 };
enum : int { BTN_PLAY = 1001, BTN_RESTART, BTN_KEEP, BTN_RESET };

const wchar_t* const APP_NAME = L"AisleRiot Solitaire";
const wchar_t* const REG_ROOT = L"Software\\AisleRiot for Windows";
const wchar_t* const BACK_NAMES[BACK_COUNT] = {L"&Blue", L"&Red", L"&Green", L"&Purple"};
const wchar_t* const FELT_NAMES[FELT_COUNT] = {L"&Green", L"&Blue", L"B&urgundy", L"&Slate",
                                                    L"&Classic Green"};
const wchar_t* const STYLE_LABELS[BUILTIN_STYLES] = {L"&Standard", L"&Classic", L"&Glass"};
const int MAX_IMAGE_STYLES = ID_GAME0 - ID_STYLE0 - BUILTIN_STYLES;
const wchar_t* const CONTROLS =
    L"Drag cards to move them. Double-click a card to send it to a foundation; right-click to send every "
    L"card that can go. Press H for a hint, Ctrl+Z to undo, F2 for a new game.";

HINSTANCE hInst;
HWND hwnd, hStatus;
HMENU hMenu, hGamesMenu, hBackMenu, hFeltMenu, hStyleMenu, hOptionsMenu, hLangMenu;
const wchar_t* const SAVE_EXT = L"aisleriot";  // saved game files: *.aisleriot
std::vector<std::wstring> imageStyles;  // folders listed in the Card Style menu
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

void updateMenu() {
  int n = (int)gameList().size();
  CheckMenuRadioItem(hGamesMenu, ID_GAME0, ID_GAME0 + n - 1, ID_GAME0 + gameIdx, MF_BYCOMMAND);
  CheckMenuRadioItem(hBackMenu, ID_BACK0, ID_BACK0 + BACK_COUNT - 1, ID_BACK0 + view.back, MF_BYCOMMAND);
  CheckMenuRadioItem(hFeltMenu, ID_FELT0, ID_FELT0 + FELT_COUNT - 1, ID_FELT0 + view.felt, MF_BYCOMMAND);
  checkLanguageMenu();
  EnableMenuItem(hMenu, ID_UNDO, MF_BYCOMMAND | (!undoStack.empty() && !over ? MF_ENABLED : MF_GRAYED));
  EnableMenuItem(hMenu, ID_REDO, MF_BYCOMMAND | (!redoStack.empty() && !over ? MF_ENABLED : MF_GRAYED));
  EnableMenuItem(hMenu, ID_SAVE, MF_BYCOMMAND | (!over ? MF_ENABLED : MF_GRAYED));
}

// The Options menu lists the current game's variations, if it has any.
void rebuildOptionsMenu() {
  if (!hOptionsMenu || !game) return;
  while (GetMenuItemCount(hOptionsMenu) > 0) DeleteMenu(hOptionsMenu, 0, MF_BYPOSITION);
  auto names = game->optionNames();
  int n = std::min((int)names.size(), MAX_OPTIONS);
  for (int k = 0; k < n; ++k) AppendMenuW(hOptionsMenu, MF_STRING, ID_OPTION0 + k, tr(names[k]));
  if (n > 0) CheckMenuRadioItem(hOptionsMenu, ID_OPTION0, ID_OPTION0 + n - 1, ID_OPTION0 + game->option, MF_BYCOMMAND);
  // Gray the Options item out when the game has nothing to choose.
  HMENU g = GetSubMenu(hMenu, 0);
  for (int k = 0; k < GetMenuItemCount(g); ++k)
    if (GetSubMenu(g, k) == hOptionsMenu) EnableMenuItem(g, k, MF_BYPOSITION | (n > 0 ? MF_ENABLED : MF_GRAYED));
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
  mouseDown = dragPending = false;
  view.layout(*game, boardW, boardH);
  regSetStr(L"GameName", gameList()[idx].name);
  SetWindowTextW(hwnd, (std::wstring(APP_NAME) + L" – " + tr(game->name())).c_str());
  rebuildOptionsMenu();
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
// 1.1) had no option byte.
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
    invalidate();
    return;
  }
  dragPending = false;
  if (downP < 0) return;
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

void rebuildStyleMenu() {
  while (GetMenuItemCount(hStyleMenu) > 0) DeleteMenu(hStyleMenu, 0, MF_BYPOSITION);
  for (int k = 0; k < BUILTIN_STYLES; ++k) AppendMenuW(hStyleMenu, MF_STRING, ID_STYLE0 + k, tr(STYLE_LABELS[k]));
  imageStyles = findImageStyles();
  if (!imageStyles.empty()) AppendMenuW(hStyleMenu, MF_SEPARATOR, 0, nullptr);
  int cur = view.style() < STYLE_IMAGES ? view.style() : -1;
  for (int k = 0; k < (int)imageStyles.size(); ++k) {
    AppendMenuW(hStyleMenu, MF_STRING, ID_STYLE0 + BUILTIN_STYLES + k, menuLabel(leafName(imageStyles[k])).c_str());
    if (view.style() == STYLE_IMAGES && _wcsicmp(imageStyles[k].c_str(), styleSetting.c_str()) == 0)
      cur = BUILTIN_STYLES + k;
  }
  AppendMenuW(hStyleMenu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(hStyleMenu, MF_STRING, ID_ADD_STYLES, tr(L"&Add Card Pictures..."));
  int last = BUILTIN_STYLES + (int)imageStyles.size() - 1;
  if (cur >= 0) CheckMenuRadioItem(hStyleMenu, ID_STYLE0, ID_STYLE0 + last, ID_STYLE0 + cur, MF_BYCOMMAND);
}

const wchar_t* const STYLES_README =
    L"Card pictures for AisleRiot Solitaire\r\n"
    L"=====================================\r\n\r\n"
    L"To add a card style, make a folder here. The folder's name is the style's name in\r\n"
    L"Game > Card Style. Put one picture per card in it, named by rank and suit:\r\n\r\n"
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

void buildMenu() {
  hMenu = CreateMenu();
  HMENU g = CreatePopupMenu();
  AppendMenuW(g, MF_STRING, ID_NEW, tr(L"&New Game\tF2"));
  AppendMenuW(g, MF_STRING, ID_RESTART, tr(L"&Restart This Game"));
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_OPEN, tr(L"&Open Saved Game...\tCtrl+O"));
  AppendMenuW(g, MF_STRING, ID_SAVE, tr(L"&Save Game As...\tCtrl+S"));
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_UNDO, tr(L"&Undo\tCtrl+Z"));
  AppendMenuW(g, MF_STRING, ID_REDO, tr(L"Re&do\tCtrl+Y"));
  AppendMenuW(g, MF_STRING, ID_HINT, tr(L"&Hint\tH"));
  AppendMenuW(g, MF_STRING, ID_AUTOPLAY, tr(L"&Move Cards to Foundations\tF3"));
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_STATS, tr(L"&Statistics\tF4"));
  hStyleMenu = CreatePopupMenu();
  rebuildStyleMenu();
  hBackMenu = CreatePopupMenu();
  for (int k = 0; k < BACK_COUNT; ++k) AppendMenuW(hBackMenu, MF_STRING, ID_BACK0 + k, tr(BACK_NAMES[k]));
  hFeltMenu = CreatePopupMenu();
  for (int k = 0; k < FELT_COUNT; ++k) AppendMenuW(hFeltMenu, MF_STRING, ID_FELT0 + k, tr(FELT_NAMES[k]));
  hOptionsMenu = CreatePopupMenu();
  AppendMenuW(g, MF_POPUP, (UINT_PTR)hOptionsMenu, tr(L"O&ptions"));
  AppendMenuW(g, MF_POPUP, (UINT_PTR)hStyleMenu, tr(L"Card S&tyle"));
  AppendMenuW(g, MF_POPUP, (UINT_PTR)hBackMenu, tr(L"Card &Back"));
  AppendMenuW(g, MF_POPUP, (UINT_PTR)hFeltMenu, tr(L"Back&ground"));
  hLangMenu = CreatePopupMenu();
  AppendMenuW(hLangMenu, MF_STRING, ID_LANG0, tr(L"&Windows Default"));
  AppendMenuW(hLangMenu, MF_STRING, ID_LANG0 + 1, L"English");
  AppendMenuW(hLangMenu, MF_SEPARATOR, 0, nullptr);
  for (int k = 0; k < TR_LANGUAGE_COUNT && ID_LANG0 + 2 + k < ID_LANG_END; ++k)
    AppendMenuW(hLangMenu, MF_STRING, ID_LANG0 + 2 + k, languageName(TR_LANGUAGES[k].locale).c_str());
  AppendMenuW(g, MF_POPUP, (UINT_PTR)hLangMenu, L"&Language");
  AppendMenuW(g, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(g, MF_STRING, ID_EXIT, tr(L"E&xit"));
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)g, tr(L"&Game"));

  hGamesMenu = CreatePopupMenu();
  const auto& list = gameList();
  std::vector<int> order(list.size());
  for (int k = 0; k < (int)list.size(); ++k) order[k] = k;
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, tr(list[a].name), -1, tr(list[b].name), -1,
                           nullptr, nullptr, 0) == CSTR_LESS_THAN;
  });
  for (int k : order) AppendMenuW(hGamesMenu, MF_STRING, ID_GAME0 + k, menuLabel(tr(list[k].name)).c_str());
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hGamesMenu, tr(L"&Variations"));

  HMENU h = CreatePopupMenu();
  AppendMenuW(h, MF_STRING, ID_HELP, tr(L"&How to Play\tF1"));
  AppendMenuW(h, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(h, MF_STRING, ID_ABOUT, tr(L"&About AisleRiot Solitaire"));
  AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)h, tr(L"&Help"));
}

void layoutStatus(int cw, int chgt) {
  SendMessageW(hStatus, WM_SIZE, 0, 0);
  RECT sr;
  GetWindowRect(hStatus, &sr);
  int sh = sr.bottom - sr.top;
  int parts[4] = {std::max(120, cw - 470), std::max(220, cw - 350), std::max(320, cw - 250), -1};
  SendMessageW(hStatus, SB_SETPARTS, 4, (LPARAM)parts);
  boardW = cw;
  boardH = std::max(1, chgt - sh);
  if (game) view.layout(*game, boardW, boardH);
  updateStatus();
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
    BitBlt(dc, 0, 0, boardW, boardH, memDC, 0, 0, SRCCOPY);
  }
  EndPaint(hwnd, &ps);
}

LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_CREATE:
      hwnd = h;
      hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0, 0, 0, 0, h,
                                (HMENU)1, hInst, nullptr);
      SetTimer(h, TIMER_CLOCK, 1000, nullptr);
      return 0;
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
    case WM_PAINT:
      paint();
      return 0;
    case WM_LBUTTONDOWN:
      onLDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
      return 0;
    case WM_LBUTTONDBLCLK:
      onDouble(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
      return 0;
    case WM_MOUSEMOVE:
      onMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
      return 0;
    case WM_LBUTTONUP:
      onLUp(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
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
    case WM_INITMENUPOPUP:
      if ((HMENU)wp == hStyleMenu) rebuildStyleMenu();  // pick up newly added picture folders
      return 0;
    case WM_COMMAND: {
      int id = LOWORD(wp);
      if (id >= ID_STYLE0 && id < ID_STYLE0 + BUILTIN_STYLES + (int)imageStyles.size()) {
        int k = id - ID_STYLE0;
        std::wstring want = k < BUILTIN_STYLES ? STYLE_NAMES[k] : imageStyles[k - BUILTIN_STYLES];
        if (applyStyle(view, want, &styleSetting)) {
          regSetStr(L"CardStyle", styleSetting);
          invalidate();
        } else {
          taskDialog(APP_NAME, L"These card pictures could not be loaded",
                     L"Some of the pictures in \"" + want + L"\" are missing or are not PNG, BMP, GIF or JPEG files.",
                     {});
        }
      } else if (id >= ID_LANG0 && id < ID_LANG0 + 2 + TR_LANGUAGE_COUNT && id < ID_LANG_END) {
        languageSetting = id == ID_LANG0 ? "" : id == ID_LANG0 + 1 ? "en" : TR_LANGUAGES[id - ID_LANG0 - 2].locale;
        regSetStr(L"Language", std::wstring(languageSetting.begin(), languageSetting.end()));
        setLanguage(languageSetting == "en" ? "-" : languageSetting.c_str());
        // Rebuild the menus in the new language.
        HMENU old = hMenu;
        buildMenu();
        SetMenu(h, hMenu);
        DestroyMenu(old);
        rebuildOptionsMenu();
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
      } else if (id >= ID_GAME0 && id < ID_GAME0 + (int)gameList().size()) {
        abandon();
        startGame(id - ID_GAME0, randomSeed());
      } else if (id >= ID_BACK0 && id < ID_BACK0 + BACK_COUNT) {
        view.back = id - ID_BACK0;
        regSet(L"", L"CardBack", (DWORD)view.back);
        updateMenu();
        invalidate();
      } else if (id >= ID_FELT0 && id < ID_FELT0 + FELT_COUNT) {
        view.felt = id - ID_FELT0;
        regSet(L"", L"Background", (DWORD)view.felt);
        updateMenu();
        invalidate();
      } else {
        switch (id) {
          case ID_NEW: newGame(); break;
          case ID_SAVE: saveGameAs(); break;
          case ID_OPEN: openSavedGame(); break;
          case ID_RESTART: restartGame(); break;
          case ID_UNDO: undo(); break;
          case ID_REDO: redo(); break;
          case ID_HINT: hint(); break;
          case ID_AUTOPLAY: autoplay(); break;
          case ID_STATS: showStats(); break;
          case ID_EXIT: SendMessageW(h, WM_CLOSE, 0, 0); break;
          case ID_HELP:
            taskDialog(APP_NAME, tr(game->name()), game->rules(), {}, CONTROLS);
            break;
          case ID_ABOUT:
            taskDialog(APP_NAME, L"AisleRiot Solitaire for Windows",
                       L"Version 1.2\n\nA native Windows collection of patience games, based on the games in "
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
  return 0;
}

// --selftest OUT.txt [DEALS] : deal, play greedily and check invariants for every game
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
    if (args[1] == L"--selftest") rc = cliSelfTest(args);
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

  ACCEL acc[] = {
      {FVIRTKEY, VK_F2, ID_NEW},          {FVIRTKEY | FCONTROL, 'N', ID_NEW}, {FVIRTKEY | FCONTROL, 'Z', ID_UNDO},
      {FVIRTKEY | FCONTROL, 'Y', ID_REDO}, {FVIRTKEY, 'H', ID_HINT},          {FVIRTKEY, VK_F3, ID_AUTOPLAY},
      {FVIRTKEY, VK_F4, ID_STATS},        {FVIRTKEY, VK_F1, ID_HELP},         {FVIRTKEY | FCONTROL, 'S', ID_SAVE},
      {FVIRTKEY | FCONTROL, 'O', ID_OPEN},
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

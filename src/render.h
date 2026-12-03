// Card artwork (drawn procedurally) and board rendering with GDI+.
#pragma once
#include <windows.h>
#include <gdiplus.h>

#include <string>
#include <vector>

#include "game.h"

extern const wchar_t* const RANKS[14];

// Card styles. The built-in ones are drawn procedurally; an image style uses
// a folder of card pictures (AS.png ... KH.png, back.png; see IsImageStyle).
constexpr int BUILTIN_STYLES = 3;
constexpr int STYLE_IMAGES = BUILTIN_STYLES;  // View::style for an image folder
extern const wchar_t* const STYLE_NAMES[BUILTIN_STYLES];

void DrawCardFace(Gdiplus::Graphics& g, const Card& c, float W, float H, int style = 0);
void DrawCardBack(Gdiplus::Graphics& g, int back, float W, float H, int style = 0);
void DrawAppIcon(Gdiplus::Graphics& g, int size);
bool IsImageStyle(const std::wstring& dir);  // folder holds all 52 faces
bool ImageStyleHasBack(const std::wstring& dir);
// One card (face up, or its back if !c.up) from a folder of card pictures; false if missing.
bool DrawImageStyleCard(Gdiplus::Graphics& g, const std::wstring& dir, const Card& c, float W, float H);

constexpr int BACK_COUNT = 4;
constexpr int FELT_COUNT = 5;
void DrawFelt(Gdiplus::Graphics& g, int felt, int w, int h);  // the table's background

struct Box {
  float x = 0, y = 0, w = 0, h = 0;
  bool has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

class View {
 public:
  ~View() { release(); }
  void release();  // free GDI+ objects (call before GdiplusShutdown)
  void layout(const Game& g, int w, int h);
  void render(Gdiplus::Graphics& gr, const Game& g);
  Box slot(const Game& g, int p) const;
  std::vector<Box> cardBoxes(const Game& g, int p) const;
  bool hit(const Game& g, float x, float y, int& p, int& i) const;
  int dropTarget(const Game& g) const;
  void drawCard(Gdiplus::Graphics& g, const Card& c, float x, float y);  // at the current card size
  void setStyle(int builtin);
  bool setImageStyle(const std::wstring& dir);  // false (style unchanged) if the folder is incomplete
  int style() const { return style_; }

  int w = 0, h = 0;
  float cw = 0, ch = 0, ox = 0, oy = 0;
  struct {
    bool active = false;
    int src = -1, idx = -1;
    float gx = 0, gy = 0;  // grab offset inside the first card
    float mx = 0, my = 0;  // mouse
  } drag;
  int hintSrc = -1, hintIdx = -1, hintDst = -1;
  int selSrc = -1, selIdx = -1;  // Click to Move: the picked-up cards
  bool hintStock = false;
  int back = 0, felt = 0;

 private:
  void ensureCache();
  void drawSlot(Gdiplus::Graphics& g, const Game& game, int p);
  void outline(Gdiplus::Graphics& g, const Box& b);
  void freeImages();
  Gdiplus::Bitmap* faces_[54] = {};
  Gdiplus::Bitmap* imgs_[55] = {};  // image style: 52 faces, 2 jokers, back
  int style_ = 0;
  unsigned styleGen_ = 0, cacheGen_ = ~0u;
  Gdiplus::Bitmap* back_ = nullptr;
  Gdiplus::Bitmap* bg_ = nullptr;
  int cacheW_ = 0, cacheH_ = 0, cacheBack_ = -1;
  int bgW_ = 0, bgH_ = 0, bgFelt_ = -1;
};

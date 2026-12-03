#include "render.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

using namespace Gdiplus;

const wchar_t* const RANKS[14] = {L"", L"A", L"2", L"3", L"4", L"5", L"6", L"7",
                                  L"8", L"9", L"10", L"J", L"Q", L"K"};
const wchar_t* const STYLE_NAMES[BUILTIN_STYLES] = {L"Standard", L"Classic", L"Glass"};

namespace {

const wchar_t* pickFont(const wchar_t* want, const wchar_t* fallback) {
  FontFamily ff(want);
  return ff.IsAvailable() ? want : fallback;
}

const wchar_t* sansFace() {
  static const wchar_t* f = pickFont(L"Segoe UI", L"Arial");
  return f;
}

const wchar_t* serifFace() {
  static const wchar_t* f = pickFont(L"Georgia", L"Times New Roman");
  return f;
}

const wchar_t* semiboldFace() {
  static const wchar_t* f = pickFont(L"Segoe UI Semibold", L"");
  return f;
}

void addRound(GraphicsPath& p, REAL x, REAL y, REAL w, REAL h, REAL r) {
  REAL d = r * 2;
  if (d < 1) {
    p.AddRectangle(RectF(x, y, w, h));
    return;
  }
  p.AddArc(x, y, d, d, 180, 90);
  p.AddArc(x + w - d, y, d, d, 270, 90);
  p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  p.AddArc(x, y + h - d, d, d, 90, 90);
  p.CloseFigure();
}

BYTE mixc(BYTE a, BYTE b, float t) { return (BYTE)std::lround(a + (b - a) * t); }
Color mix(const Color& a, const Color& b, float t) {
  return Color(mixc(a.GetA(), b.GetA(), t), mixc(a.GetR(), b.GetR(), t), mixc(a.GetG(), b.GetG(), t),
               mixc(a.GetB(), b.GetB(), t));
}
Color lighten(const Color& c, float t) { return mix(c, Color(c.GetA(), 255, 255, 255), t); }
Color darken(const Color& c, float t) { return mix(c, Color(c.GetA(), 0, 0, 0), t); }

// Suit symbol filling the unit box centred on the origin.
void suitShape(Graphics& g, int suit, const Brush* b) {
  switch (suit) {
    case 0: {  // clubs
      g.FillEllipse(b, -0.23f, -0.5f, 0.46f, 0.46f);
      g.FillEllipse(b, -0.5f, -0.16f, 0.46f, 0.46f);
      g.FillEllipse(b, 0.04f, -0.16f, 0.46f, 0.46f);
      g.FillEllipse(b, -0.13f, -0.16f, 0.26f, 0.26f);
      PointF s[3] = {PointF(0.f, -0.02f), PointF(0.17f, 0.5f), PointF(-0.17f, 0.5f)};
      g.FillPolygon(b, s, 3);
      break;
    }
    case 1: {  // diamonds
      PointF d[4] = {PointF(0.f, -0.5f), PointF(0.38f, 0.f), PointF(0.f, 0.5f), PointF(-0.38f, 0.f)};
      g.FillPolygon(b, d, 4);
      break;
    }
    case 2: {  // hearts
      GraphicsPath p;
      p.AddBezier(0.f, 0.5f, -0.12f, 0.33f, -0.5f, 0.12f, -0.5f, -0.14f);
      p.AddBezier(-0.5f, -0.14f, -0.5f, -0.42f, -0.12f, -0.52f, 0.f, -0.26f);
      p.AddBezier(0.f, -0.26f, 0.12f, -0.52f, 0.5f, -0.42f, 0.5f, -0.14f);
      p.AddBezier(0.5f, -0.14f, 0.5f, 0.12f, 0.12f, 0.33f, 0.f, 0.5f);
      p.CloseFigure();
      g.FillPath(b, &p);
      break;
    }
    default: {  // spades
      GraphicsPath p;
      p.AddBezier(0.f, -0.5f, -0.12f, -0.32f, -0.5f, -0.12f, -0.5f, 0.1f);
      p.AddBezier(-0.5f, 0.1f, -0.5f, 0.34f, -0.14f, 0.38f, 0.f, 0.18f);
      p.AddBezier(0.f, 0.18f, 0.14f, 0.38f, 0.5f, 0.34f, 0.5f, 0.1f);
      p.AddBezier(0.5f, 0.1f, 0.5f, -0.12f, 0.12f, -0.32f, 0.f, -0.5f);
      p.CloseFigure();
      g.FillPath(b, &p);
      PointF s[3] = {PointF(0.f, 0.1f), PointF(0.17f, 0.5f), PointF(-0.17f, 0.5f)};
      g.FillPolygon(b, s, 3);
      break;
    }
  }
}

// Suit symbol centred on (cx, cy), `size` pixels across, shaded from `top`
// to `bot` (a flat colour when they are equal). `flip` turns it upside down.
void paintSuit(Graphics& g, int suit, REAL cx, REAL cy, REAL size, bool flip, Color top, Color bot) {
  GraphicsState st = g.Save();
  g.TranslateTransform(cx, cy);
  g.ScaleTransform(size, size);
  if (flip) g.RotateTransform(180);
  if (top.GetValue() == bot.GetValue()) {
    SolidBrush b(top);
    suitShape(g, suit, &b);
  } else {
    // Rotated, local +y points up the screen, so the colours swap.
    LinearGradientBrush b(PointF(0.f, -0.55f), PointF(0.f, 0.55f), flip ? bot : top, flip ? top : bot);
    b.SetWrapMode(WrapModeTileFlipXY);
    suitShape(g, suit, &b);
  }
  g.Restore(st);
}

void fillSuit(Graphics& g, int suit, REAL cx, REAL cy, REAL size, bool flip, const Color& c) {
  paintSuit(g, suit, cx, cy, size, flip, c, c);
}

struct Pip {
  float x, y;
};

std::vector<Pip> pips(int r) {
  const float L = 0.31f, M = 0.5f, R = 0.69f;
  switch (r) {
    case 2: return {{M, .2f}, {M, .8f}};
    case 3: return {{M, .2f}, {M, .5f}, {M, .8f}};
    case 4: return {{L, .2f}, {R, .2f}, {L, .8f}, {R, .8f}};
    case 5: return {{L, .2f}, {R, .2f}, {M, .5f}, {L, .8f}, {R, .8f}};
    case 6: return {{L, .2f}, {R, .2f}, {L, .5f}, {R, .5f}, {L, .8f}, {R, .8f}};
    case 7: return {{L, .2f}, {R, .2f}, {M, .35f}, {L, .5f}, {R, .5f}, {L, .8f}, {R, .8f}};
    case 8: return {{L, .2f}, {R, .2f}, {M, .35f}, {L, .5f}, {R, .5f}, {M, .65f}, {L, .8f}, {R, .8f}};
    case 9:
      return {{L, .2f}, {R, .2f}, {L, .4f}, {R, .4f}, {M, .5f}, {L, .6f}, {R, .6f}, {L, .8f}, {R, .8f}};
    case 10:
      return {{L, .2f}, {R, .2f}, {M, .3f}, {L, .4f}, {R, .4f}, {L, .6f}, {R, .6f}, {M, .7f}, {L, .8f}, {R, .8f}};
  }
  return {};
}

const Color BACK_DARK[BACK_COUNT] = {Color(255, 30, 76, 152), Color(255, 156, 30, 38), Color(255, 26, 100, 56),
                                     Color(255, 86, 42, 130)};
const Color BACK_LIGHT[BACK_COUNT] = {Color(255, 74, 118, 196), Color(255, 204, 82, 86), Color(255, 72, 150, 100),
                                      Color(255, 134, 92, 180)};
// The last background is a flat green, as card tables were drawn on older Windows.
const Color FELT_LIGHT[FELT_COUNT] = {Color(255, 52, 136, 70), Color(255, 54, 104, 170), Color(255, 150, 52, 66),
                                      Color(255, 104, 112, 122), Color(255, 0, 128, 0)};
const Color FELT_DARK[FELT_COUNT] = {Color(255, 18, 78, 34), Color(255, 18, 46, 92), Color(255, 80, 18, 30),
                                     Color(255, 40, 46, 54), Color(255, 0, 128, 0)};

void blit(Graphics& g, Bitmap* b, float x, float y) {
  INT w = (INT)b->GetWidth(), h = (INT)b->GetHeight();
  g.DrawImage(b, Rect((INT)std::lround(x), (INT)std::lround(y), w, h), 0, 0, w, h, UnitPixel);
}

int faceIndex(const Card& c) { return c.rank == 14 ? (c.red() ? 53 : 52) : c.suit * 13 + c.rank - 1; }

void fillStar(Graphics& g, REAL cx, REAL cy, REAL r, const Brush* b) {
  PointF pts[10];
  for (int k = 0; k < 10; ++k) {
    double a = -3.14159265358979 / 2 + k * 3.14159265358979 / 5;
    REAL rr = k % 2 ? r * 0.42f : r;
    pts[k] = PointF(cx + rr * (REAL)std::cos(a), cy + rr * (REAL)std::sin(a));
  }
  g.FillPolygon(b, pts, 10);
}

// Jokers: a star in the corners and a large star with the word JOKER.
void drawJoker(Graphics& g, float W, float H, const Brush* br) {
  for (int k = 0; k < 2; ++k) {
    GraphicsState st = g.Save();
    if (k) {
      g.TranslateTransform(W, H);
      g.RotateTransform(180);
    }
    fillStar(g, W * 0.13f, W * 0.15f, W * 0.1f, br);
    g.Restore(st);
  }
  fillStar(g, W / 2, H * 0.42f, W * 0.3f, br);
  Font f(serifFace(), W * 0.17f, FontStyleBold, UnitPixel);
  StringFormat cf;
  cf.SetAlignment(StringAlignmentCenter);
  cf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
  g.DrawString(L"JOKER", -1, &f, RectF(0, H * 0.66f, W, W * 0.3f), &cf, br);
}

// ------------------------------------------------------------ card styles

// Everything that differs between the drawn styles. Sizes are in card widths.
struct Look {
  float radius, borderW;
  Color paperTop, paperBot, border;
  Color redTop, redBot, blackTop, blackBot;
  const wchar_t* font;
  INT fontStyle;
  float rankSize, tenSize;
  float rankX, rankY, rankW, rankH;
  float suitX, suitY, suitSize;
  float pipSize, aceSize, spadeAce;
  float colL, colR, rowT, rowB;
  int court;  // 0: monogram panel, 1: flat figure (Classic), 2: shaded figure (Glass)
};

Look lookFor(int style) {
  switch (style) {
    case 1:  // Classic: crisp, flat and bright, like the cards of the early 2000s
      return {0.045f, 1 / 80.f,
              Color(255, 255, 255, 255), Color(255, 255, 255, 255), Color(255, 0, 0, 0),
              Color(255, 222, 0, 0), Color(255, 222, 0, 0), Color(255, 0, 0, 0), Color(255, 0, 0, 0),
              L"Arial", FontStyleBold, 0.2f, 0.17f,
              -0.075f, 0.01f, 0.32f, 0.28f,
              0.085f, 0.3f, 0.11f,
              0.165f, 0.3f, 0.48f,
              0.3f, 0.7f, 0.19f, 0.81f, 1};
    case 2: {  // Glass: soft gradients and rounded corners, like the cards of 2009
      bool semi = *semiboldFace() != 0;
      return {0.085f, 1 / 120.f,
              Color(255, 255, 255, 255), Color(255, 233, 237, 243), Color(255, 136, 142, 154),
              Color(255, 238, 64, 64), Color(255, 168, 12, 26), Color(255, 96, 102, 116), Color(255, 12, 14, 20),
              semi ? semiboldFace() : sansFace(), semi ? FontStyleRegular : FontStyleBold, 0.21f, 0.18f,
              -0.04f, 0.025f, 0.34f, 0.3f,
              0.13f, 0.345f, 0.13f,
              0.18f, 0.44f, 0.52f,
              0.34f, 0.66f, 0.2f, 0.8f, 2};
    }
    default:  // Standard
      return {0.07f, 1 / 110.f,
              Color(255, 255, 255, 255), Color(255, 255, 255, 255), Color(255, 112, 112, 112),
              Color(255, 198, 26, 36), Color(255, 198, 26, 36), Color(255, 26, 26, 32), Color(255, 26, 26, 32),
              sansFace(), FontStyleBold, 0.2f, 0.175f,
              -0.05f, 0.02f, 0.35f, 0.3f,
              0.125f, 0.34f, 0.13f,
              0.18f, 0.42f, 0.5f,
              0.31f, 0.69f, 0.2f, 0.8f, 0};
  }
}

// Paints the parts of a court figure: flat with a black outline, or shaded.
struct Painter {
  Graphics& g;
  bool shaded;
  REAL ow;  // outline width in figure units

  void fill(GraphicsPath& p, const Color& c) {
    if (shaded) {
      RectF r;
      p.GetBounds(&r);
      r.Inflate(0.01f, 0.01f);
      LinearGradientBrush b(r, lighten(c, 0.4f), darken(c, 0.22f), LinearGradientModeVertical);
      b.SetWrapMode(WrapModeTileFlipXY);
      g.FillPath(&b, &p);
      Color e = darken(c, 0.45f);
      Pen pen(Color(150, e.GetR(), e.GetG(), e.GetB()), ow * 0.8f);
      pen.SetLineJoin(LineJoinRound);
      g.DrawPath(&pen, &p);
    } else {
      SolidBrush b(c);
      g.FillPath(&b, &p);
      Pen pen(Color(255, 0, 0, 0), ow);
      pen.SetLineJoin(LineJoinRound);
      g.DrawPath(&pen, &p);
    }
  }
  void ellipse(REAL x, REAL y, REAL w, REAL h, const Color& c) {
    GraphicsPath p;
    p.AddEllipse(x, y, w, h);
    fill(p, c);
  }
  void poly(std::initializer_list<PointF> pts, const Color& c) {
    GraphicsPath p;
    p.AddPolygon(pts.begin(), (INT)pts.size());
    fill(p, c);
  }
  void rect(REAL x, REAL y, REAL w, REAL h, const Color& c) {
    poly({PointF(x, y), PointF(x + w, y), PointF(x + w, y + h), PointF(x, y + h)}, c);
  }
  void dot(REAL cx, REAL cy, REAL r, const Color& c) {
    SolidBrush b(c);
    g.FillEllipse(&b, cx - r, cy - r, 2 * r, 2 * r);
  }
};

// One half of a court card: a king, queen or jack from the waist up, in a
// box one unit wide and `hh` tall, cut off at the bottom by the centre line.
void drawFigure(Painter& P, const Card& c, REAL hh, Color inkTop, Color inkBot) {
  const Color red(255, 204, 34, 40), blue(255, 38, 74, 172), gold(255, 246, 198, 46), skin(255, 252, 226, 200);
  const Color dark(255, 28, 24, 24), white(255, 244, 244, 240), steel(255, 206, 212, 222);
  const Color hair = c.rank == 13 ? white : c.rank == 12 ? Color(255, 226, 168, 40) : Color(255, 140, 84, 38);
  bool alt = (c.suit + c.rank) % 2 != 0;
  Color robe = alt ? red : blue, trim = alt ? blue : red;
  REAL bot = hh + 0.1f;

  if (c.rank == 12) P.ellipse(0.25f, 0.15f, 0.5f, 0.52f, hair);  // long hair behind

  GraphicsPath body;
  body.AddLine(0.02f, bot, 0.06f, 0.64f);
  body.AddBezier(0.06f, 0.64f, 0.08f, 0.54f, 0.2f, 0.5f, 0.32f, 0.5f);
  body.AddLine(0.32f, 0.5f, 0.68f, 0.5f);
  body.AddBezier(0.68f, 0.5f, 0.8f, 0.5f, 0.92f, 0.54f, 0.94f, 0.64f);
  body.AddLine(0.94f, 0.64f, 0.98f, bot);
  body.CloseFigure();
  P.fill(body, robe);
  P.rect(0.41f, 0.56f, 0.18f, bot - 0.56f, trim);
  P.poly({PointF(0.5f, 0.64f), PointF(0.56f, 0.71f), PointF(0.5f, 0.78f), PointF(0.44f, 0.71f)}, gold);
  P.poly({PointF(0.5f, 0.82f), PointF(0.56f, 0.89f), PointF(0.5f, 0.96f), PointF(0.44f, 0.89f)}, gold);
  P.poly({PointF(0.29f, 0.5f), PointF(0.71f, 0.5f), PointF(0.5f, 0.69f)}, gold);  // collar
  P.poly({PointF(0.38f, 0.5f), PointF(0.62f, 0.5f), PointF(0.5f, 0.6f)}, trim);
  P.rect(0.45f, 0.42f, 0.1f, 0.1f, skin);  // neck

  // What each one holds, on the left.
  if (c.rank == 13) {  // sceptre
    P.rect(0.15f, 0.36f, 0.045f, bot - 0.36f, gold);
    P.ellipse(0.12f, 0.27f, 0.105f, 0.105f, gold);
  } else if (c.rank == 12) {  // flower
    P.rect(0.165f, 0.42f, 0.03f, bot - 0.42f, Color(255, 46, 130, 60));
    for (int k = 0; k < 5; ++k) {
      double a = k * 2 * 3.14159265358979 / 5 - 3.14159265358979 / 2;
      P.ellipse(0.18f + 0.06f * (REAL)std::cos(a) - 0.045f, 0.36f + 0.06f * (REAL)std::sin(a) - 0.045f, 0.09f,
                0.09f, trim);
    }
    P.ellipse(0.145f, 0.325f, 0.07f, 0.07f, gold);
  } else {  // sword
    P.poly({PointF(0.16f, 0.2f), PointF(0.18f, 0.12f), PointF(0.2f, 0.2f), PointF(0.2f, bot), PointF(0.16f, bot)},
           steel);
    P.rect(0.1f, 0.46f, 0.16f, 0.04f, gold);
  }

  if (c.rank != 12) P.ellipse(0.33f, 0.18f, 0.34f, 0.3f, hair);
  P.ellipse(0.36f, 0.19f, 0.28f, 0.31f, skin);  // face
  if (c.rank == 13) {                          // beard
    GraphicsPath b;
    b.AddBezier(0.37f, 0.36f, 0.38f, 0.54f, 0.45f, 0.62f, 0.5f, 0.64f);
    b.AddBezier(0.5f, 0.64f, 0.55f, 0.62f, 0.62f, 0.54f, 0.63f, 0.36f);
    b.AddBezier(0.63f, 0.36f, 0.58f, 0.44f, 0.42f, 0.44f, 0.37f, 0.36f);
    b.CloseFigure();
    P.fill(b, hair);
  }
  P.dot(0.445f, 0.315f, 0.02f, dark);
  P.dot(0.555f, 0.315f, 0.02f, dark);
  if (c.rank != 13) P.dot(0.5f, 0.415f, 0.016f, red);

  if (c.rank == 13) {  // crown
    P.poly({PointF(0.34f, 0.24f), PointF(0.34f, 0.1f), PointF(0.4f, 0.16f), PointF(0.45f, 0.05f), PointF(0.5f, 0.13f),
            PointF(0.55f, 0.05f), PointF(0.6f, 0.16f), PointF(0.66f, 0.1f), PointF(0.66f, 0.24f)},
           gold);
    P.dot(0.5f, 0.2f, 0.025f, trim);
  } else if (c.rank == 12) {  // tiara
    P.poly({PointF(0.37f, 0.23f), PointF(0.37f, 0.14f), PointF(0.43f, 0.18f), PointF(0.5f, 0.1f), PointF(0.57f, 0.18f),
            PointF(0.63f, 0.14f), PointF(0.63f, 0.23f)},
           gold);
    P.ellipse(0.475f, 0.055f, 0.05f, 0.05f, gold);
  } else {  // cap with a feather
    GraphicsPath f;
    f.AddBezier(0.6f, 0.17f, 0.68f, 0.06f, 0.78f, 0.02f, 0.88f, 0.03f);
    f.AddBezier(0.88f, 0.03f, 0.8f, 0.08f, 0.72f, 0.14f, 0.64f, 0.2f);
    f.CloseFigure();
    P.fill(f, trim);
    GraphicsPath cap;
    cap.AddArc(0.33f, 0.08f, 0.34f, 0.26f, 180, 180);
    cap.CloseFigure();
    P.fill(cap, robe);
    P.rect(0.31f, 0.19f, 0.38f, 0.05f, gold);
  }
  paintSuit(P.g, c.suit, 0.84f, 0.22f, 0.2f, false, inkTop, inkBot);
}

// Court cards of the Classic and Glass styles: a framed, two-headed figure.
void drawCourtFigure(Graphics& g, const Card& c, float W, float H, const Look& L, Color inkTop, Color inkBot) {
  bool shaded = L.court == 2;
  RectF fr = shaded ? RectF(W * 0.21f, H * 0.12f, W * 0.58f, H * 0.76f) : RectF(W * 0.2f, H * 0.1f, W * 0.6f, H * 0.8f);
  GraphicsPath panel;
  addRound(panel, fr.X, fr.Y, fr.Width, fr.Height, shaded ? W * 0.035f : 0.f);
  if (shaded) {
    LinearGradientBrush pb(fr, Color(255, 255, 251, 238), Color(255, 240, 226, 190), LinearGradientModeVertical);
    pb.SetWrapMode(WrapModeTileFlipXY);
    g.FillPath(&pb, &panel);
  } else {
    SolidBrush pb(Color(255, 255, 255, 255));
    g.FillPath(&pb, &panel);
  }
  REAL px = std::max(1.0f, W * 0.008f);
  Painter P{g, shaded, px / fr.Width};
  for (int k = 0; k < 2; ++k) {
    GraphicsState st = g.Save();
    if (k) {
      g.TranslateTransform(W, H);
      g.RotateTransform(180);
    }
    g.SetClip(&panel, CombineModeReplace);
    g.SetClip(RectF(fr.X, fr.Y, fr.Width, fr.Height / 2), CombineModeIntersect);
    g.TranslateTransform(fr.X, fr.Y);
    g.ScaleTransform(fr.Width, fr.Width);
    drawFigure(P, c, fr.Height / 2 / fr.Width, inkTop, inkBot);
    g.Restore(st);
  }
  Pen line(shaded ? Color(255, 190, 146, 58) : Color(255, 0, 0, 0), shaded ? std::max(1.0f, W * 0.012f) : px);
  g.DrawLine(&line, fr.X, H / 2, fr.X + fr.Width, H / 2);
  g.DrawPath(&line, &panel);
}

// The monogram court cards of the Standard style.
void drawCourtPanel(Graphics& g, const Card& c, float W, float H, const Color& ink) {
  SolidBrush br(ink);
  RectF fr(W * 0.23f, H * 0.15f, W * 0.54f, H * 0.70f);
  GraphicsPath fp;
  addRound(fp, fr.X, fr.Y, fr.Width, fr.Height, W * 0.04f);
  SolidBrush tint(c.red() ? Color(255, 253, 236, 232) : Color(255, 234, 238, 248));
  g.FillPath(&tint, &fp);
  float lw = std::max(1.0f, W * 0.012f);
  SolidBrush gold(Color(255, 236, 188, 76));
  g.FillRectangle(&gold, fr.X + lw, H * 0.5f - W * 0.11f, fr.Width - 2 * lw, W * 0.22f);
  Pen fpen(ink, lw);
  g.DrawPath(&fpen, &fp);
  g.DrawLine(&fpen, fr.X, H * 0.5f - W * 0.11f, fr.X + fr.Width, H * 0.5f - W * 0.11f);
  g.DrawLine(&fpen, fr.X, H * 0.5f + W * 0.11f, fr.X + fr.Width, H * 0.5f + W * 0.11f);
  fillSuit(g, c.suit, W / 2, H / 2, W * 0.16f, false, ink);
  Font big(serifFace(), W * 0.3f, FontStyleBold, UnitPixel);
  StringFormat cf;
  cf.SetAlignment(StringAlignmentCenter);
  cf.SetLineAlignment(StringAlignmentCenter);
  cf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
  for (int k = 0; k < 2; ++k) {
    GraphicsState st = g.Save();
    if (k) {
      g.TranslateTransform(W, H);
      g.RotateTransform(180);
    }
    RectF tr(fr.X, fr.Y, fr.Width, H * 0.5f - W * 0.11f - fr.Y);
    g.DrawString(RANKS[c.rank], -1, &big, tr, &cf, &br);
    g.Restore(st);
  }
}

// ------------------------------------------------------------ card backs

void backStandard(Graphics& g, int back, float W, float H) {
  GraphicsPath o;
  addRound(o, 0.5f, 0.5f, W - 1, H - 1, W * 0.07f);
  SolidBrush white(Color(255, 255, 255, 255));
  g.FillPath(&white, &o);
  Pen edge(Color(255, 112, 112, 112), std::max(1.0f, W / 110));
  g.DrawPath(&edge, &o);

  float in = W * 0.06f;
  GraphicsPath ip;
  addRound(ip, in, in, W - 2 * in, H - 2 * in, W * 0.045f);
  SolidBrush dark(BACK_DARK[back]);
  g.FillPath(&dark, &ip);
  {
    GraphicsState st = g.Save();
    g.SetClip(&ip, CombineModeReplace);
    Pen lp(BACK_LIGHT[back], std::max(1.0f, W * 0.022f));
    float step = W * 0.1f;
    for (float t = -H; t < W + H; t += step) {
      g.DrawLine(&lp, t, 0.f, t + H, H);
      g.DrawLine(&lp, t + H, 0.f, t, H);
    }
    g.Restore(st);
  }
  Pen wp(Color(255, 255, 255, 255), std::max(1.0f, W * 0.02f));
  float r = W * 0.17f;
  g.FillEllipse(&dark, W / 2 - r, H / 2 - r, 2 * r, 2 * r);
  g.DrawEllipse(&wp, W / 2 - r, H / 2 - r, 2 * r, 2 * r);
  fillSuit(g, 1, W / 2, H / 2, r * 1.15f, false, Color(255, 255, 255, 255));
  g.DrawPath(&wp, &ip);
}

// Classic: a white border around a finely patterned field; each colour has
// its own pattern.
void backClassic(Graphics& g, int back, float W, float H) {
  GraphicsPath o;
  addRound(o, 0.5f, 0.5f, W - 1, H - 1, W * 0.045f);
  SolidBrush white(Color(255, 255, 255, 255));
  g.FillPath(&white, &o);
  Pen edge(Color(255, 0, 0, 0), std::max(1.0f, W / 80));
  g.DrawPath(&edge, &o);

  float in = W * 0.075f;
  GraphicsPath field;
  addRound(field, in, in, W - 2 * in, H - 2 * in, W * 0.02f);
  SolidBrush dark(BACK_DARK[back]);
  g.FillPath(&dark, &field);
  GraphicsState st = g.Save();
  g.SetClip(&field, CombineModeReplace);
  SolidBrush light(BACK_LIGHT[back]);
  Pen lp(BACK_LIGHT[back], std::max(1.0f, W * 0.014f));
  float s = W * 0.075f;
  switch (back) {
    case 0:  // lattice
      for (float t = -H; t < W + H; t += s) {
        g.DrawLine(&lp, t, 0.f, t + H, H);
        g.DrawLine(&lp, t + H, 0.f, t, H);
      }
      break;
    case 1:  // dots
      for (int row = 0; row * s * 0.6f < H + s; ++row)
        for (float x = (row % 2) * s / 2; x < W + s; x += s) {
          float r = s * 0.22f;
          g.FillEllipse(&light, x - r, row * s * 0.6f - r, 2 * r, 2 * r);
        }
      break;
    case 2:  // checks
      for (int row = 0; row * s * 0.5f < H; ++row)
        for (int col = row % 2; col * s * 0.5f < W; col += 2)
          g.FillRectangle(&light, col * s * 0.5f, row * s * 0.5f, s * 0.5f, s * 0.5f);
      break;
    default:  // waves
      for (float y = 0; y < H + s; y += s * 0.7f)
        for (float x = -s; x < W + s; x += s)
          g.DrawBezier(&lp, x, y, x + s * 0.5f, y - s * 0.4f, x + s * 0.5f, y + s * 0.4f, x + s, y);
  }
  g.Restore(st);
  GraphicsPath inner;
  float i2 = in + W * 0.035f;
  addRound(inner, i2, i2, W - 2 * i2, H - 2 * i2, W * 0.015f);
  Pen wp(Color(255, 255, 255, 255), std::max(1.0f, W * 0.012f));
  g.DrawPath(&wp, &inner);
}

// Glass: a glowing field with a rosette and a sheen across the top.
void backGlass(Graphics& g, int back, float W, float H) {
  GraphicsPath o;
  addRound(o, 0.5f, 0.5f, W - 1, H - 1, W * 0.085f);
  SolidBrush white(Color(255, 255, 255, 255));
  g.FillPath(&white, &o);
  Pen edge(Color(255, 120, 126, 138), std::max(1.0f, W / 120));
  g.DrawPath(&edge, &o);

  float in = W * 0.05f;
  GraphicsPath field;
  addRound(field, in, in, W - 2 * in, H - 2 * in, W * 0.06f);
  {
    PathGradientBrush pb(&field);
    pb.SetCenterPoint(PointF(W / 2, H * 0.46f));
    pb.SetCenterColor(lighten(BACK_LIGHT[back], 0.15f));
    Color sc[1] = {darken(BACK_DARK[back], 0.25f)};
    INT n = 1;
    pb.SetSurroundColors(sc, &n);
    g.FillPath(&pb, &field);
  }
  GraphicsState st = g.Save();
  g.SetClip(&field, CombineModeReplace);
  REAL lw = std::max(1.0f, W * 0.012f);
  Pen petal(Color(80, 255, 255, 255), lw);
  for (int k = 0; k < 12; ++k) {
    GraphicsState s2 = g.Save();
    g.TranslateTransform(W / 2, H / 2);
    g.RotateTransform(k * 15.f);
    g.DrawEllipse(&petal, -W * 0.34f, -W * 0.1f, W * 0.68f, W * 0.2f);
    g.Restore(s2);
  }
  Pen ring(Color(70, 255, 255, 255), lw);
  for (float r : {W * 0.13f, W * 0.4f, W * 0.48f}) g.DrawEllipse(&ring, W / 2 - r, H / 2 - r, 2 * r, 2 * r);
  paintSuit(g, (back + 2) % 4, W / 2, H / 2, W * 0.16f, false, Color(235, 255, 255, 255), Color(150, 255, 255, 255));
  GraphicsPath sheen;
  sheen.AddEllipse(-W * 0.35f, -H * 0.62f, W * 1.7f, H * 1.0f);
  LinearGradientBrush sb(RectF(0, in, W, H * 0.42f), Color(110, 255, 255, 255), Color(8, 255, 255, 255),
                         LinearGradientModeVertical);
  sb.SetWrapMode(WrapModeTileFlipXY);
  g.FillPath(&sb, &sheen);
  g.Restore(st);
  Pen hl(Color(150, 255, 255, 255), std::max(1.0f, W * 0.01f));
  g.DrawPath(&hl, &field);
}

// ------------------------------------------------------------ image styles

const wchar_t* const IMAGE_EXTS[] = {L".png", L".bmp", L".gif", L".jpg", L".jpeg"};

std::wstring findImage(const std::wstring& dir, const std::wstring& base) {
  for (const wchar_t* e : IMAGE_EXTS) {
    std::wstring p = dir + L"\\" + base + e;
    DWORD a = GetFileAttributesW(p.c_str());
    if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) return p;
  }
  return L"";
}

// AS, 2S ... 10S, JS, QS, KS and the same for C, D and H.
std::wstring cardFileBase(int suit, int rank) {
  std::wstring s = RANKS[rank];
  s += L"CDHS"[suit];
  return s;
}

// Loads a picture into memory, so the file is not kept locked.
Bitmap* loadImage(const std::wstring& path) {
  if (path.empty()) return nullptr;
  Bitmap* src = Bitmap::FromFile(path.c_str());
  if (!src || src->GetLastStatus() != Ok || src->GetWidth() == 0) {
    delete src;
    return nullptr;
  }
  INT w = (INT)src->GetWidth(), h = (INT)src->GetHeight();
  Bitmap* copy = new Bitmap(w, h, PixelFormat32bppARGB);
  {
    Graphics g(copy);
    g.DrawImage(src, Rect(0, 0, w, h), 0, 0, w, h, UnitPixel);
  }
  delete src;
  return copy;
}

void drawImageCard(Graphics& g, Bitmap* img, float W, float H) {
  g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
  ImageAttributes ia;
  ia.SetWrapMode(WrapModeTileFlipXY);
  g.DrawImage(img, RectF(0, 0, W, H), 0, 0, (REAL)img->GetWidth(), (REAL)img->GetHeight(), UnitPixel, &ia);
}

}  // namespace

bool IsImageStyle(const std::wstring& dir) {
  for (int s = 0; s < 4; ++s)
    for (int r = 1; r <= 13; ++r)
      if (findImage(dir, cardFileBase(s, r)).empty()) return false;
  return true;
}

bool ImageStyleHasBack(const std::wstring& dir) { return !findImage(dir, L"back").empty(); }

bool DrawImageStyleCard(Graphics& g, const std::wstring& dir, const Card& c, float W, float H) {
  Bitmap* b = loadImage(c.up ? findImage(dir, cardFileBase(c.suit, c.rank)) : findImage(dir, L"back"));
  if (!b) return false;
  drawImageCard(g, b, W, H);
  delete b;
  return true;
}

void DrawFelt(Graphics& g, int felt, int w, int h) {
  int f = std::max(0, std::min(FELT_COUNT - 1, felt));
  g.Clear(FELT_DARK[f]);
  if (FELT_LIGHT[f].GetValue() == FELT_DARK[f].GetValue()) return;  // flat
  GraphicsPath ell;
  ell.AddEllipse(-w * 0.3f, -h * 0.45f, w * 1.6f, h * 1.8f);
  PathGradientBrush pb(&ell);
  pb.SetCenterPoint(PointF(w * 0.5f, h * 0.35f));
  pb.SetCenterColor(FELT_LIGHT[f]);
  Color sc[1] = {FELT_DARK[f]};
  INT n = 1;
  pb.SetSurroundColors(sc, &n);
  g.FillPath(&pb, &ell);
}

void DrawCardFace(Graphics& g, const Card& c, float W, float H, int style) {
  const Look L = lookFor(style);
  GraphicsPath o;
  addRound(o, 0.5f, 0.5f, W - 1, H - 1, W * L.radius);
  if (L.paperTop.GetValue() == L.paperBot.GetValue()) {
    SolidBrush paper(L.paperTop);
    g.FillPath(&paper, &o);
  } else {
    LinearGradientBrush paper(RectF(0, 0, W, H), L.paperTop, L.paperBot, LinearGradientModeVertical);
    paper.SetWrapMode(WrapModeTileFlipXY);
    g.FillPath(&paper, &o);
  }
  Pen edge(L.border, std::max(1.0f, W * L.borderW));
  g.DrawPath(&edge, &o);

  Color top = c.red() ? L.redTop : L.blackTop, bot = c.red() ? L.redBot : L.blackBot;
  if (c.rank == 14) {
    SolidBrush br(mix(top, bot, 0.6f));
    drawJoker(g, W, H, &br);
    return;
  }
  Font f(L.font, W * (c.rank == 10 ? L.tenSize : L.rankSize), L.fontStyle, UnitPixel);
  StringFormat sf;
  sf.SetAlignment(StringAlignmentCenter);
  sf.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsNoClip);
  sf.SetTrimming(StringTrimmingNone);
  for (int k = 0; k < 2; ++k) {
    GraphicsState st = g.Save();
    if (k) {
      g.TranslateTransform(W, H);
      g.RotateTransform(180);
    }
    RectF rb(L.rankX * W, L.rankY * W, L.rankW * W, L.rankH * W);
    LinearGradientBrush ib(RectF(rb.X, rb.Y + rb.Height * 0.15f, rb.Width, rb.Height * 0.75f), top, bot,
                           LinearGradientModeVertical);
    ib.SetWrapMode(WrapModeTileFlipXY);
    g.DrawString(RANKS[c.rank], -1, &f, rb, &sf, &ib);
    paintSuit(g, c.suit, L.suitX * W, L.suitY * W, L.suitSize * W, false, top, bot);
    g.Restore(st);
  }

  if (c.rank == 1) {
    float size = W * (c.suit == 3 ? L.spadeAce : L.aceSize);
    paintSuit(g, c.suit, W / 2, H / 2, size, false, top, bot);
    if (c.suit == 3 && L.court == 1) {  // the traditional decorated ace of spades
      fillSuit(g, 3, W / 2, H / 2 - size * 0.03f, size * 0.62f, false, Color(255, 255, 255, 255));
      fillSuit(g, 3, W / 2, H / 2 - size * 0.04f, size * 0.5f, false, top);
    }
  } else if (c.rank <= 10) {
    for (const Pip& p : pips(c.rank)) {
      float x = L.colL + (p.x - 0.31f) / 0.38f * (L.colR - L.colL);
      float y = L.rowT + (p.y - 0.2f) / 0.6f * (L.rowB - L.rowT);
      paintSuit(g, c.suit, W * x, H * y, W * L.pipSize, p.y > 0.5f, top, bot);
    }
  } else if (L.court == 0) {
    drawCourtPanel(g, c, W, H, top);
  } else {
    drawCourtFigure(g, c, W, H, L, top, bot);
  }
}

void DrawCardBack(Graphics& g, int back, float W, float H, int style) {
  back = std::max(0, std::min(BACK_COUNT - 1, back));
  if (style == 1)
    backClassic(g, back, W, H);
  else if (style == 2)
    backGlass(g, back, W, H);
  else
    backStandard(g, back, W, H);
}

void DrawAppIcon(Graphics& g, int S) {
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetTextRenderingHint(TextRenderingHintAntiAlias);
  g.Clear(Color(0, 0, 0, 0));
  float H = S * 0.80f, W = H / CARD_H;
  GraphicsState st = g.Save();
  g.TranslateTransform(S * 0.42f, S * 0.94f);
  g.RotateTransform(-14);
  g.TranslateTransform(-W / 2, -H);
  DrawCardBack(g, 0, W, H);
  g.Restore(st);
  st = g.Save();
  g.TranslateTransform(S * 0.60f, S * 0.94f);
  g.RotateTransform(10);
  g.TranslateTransform(-W / 2, -H);
  Card c;
  c.rank = 1;
  c.suit = 2;
  c.up = true;
  DrawCardFace(g, c, W, H);
  g.Restore(st);
}

// ---------------------------------------------------------------- View

void View::freeImages() {
  for (auto*& b : imgs_) {
    delete b;
    b = nullptr;
  }
}

void View::release() {
  freeImages();
  for (auto*& b : faces_) {
    delete b;
    b = nullptr;
  }
  delete back_;
  delete bg_;
  back_ = bg_ = nullptr;
  cacheW_ = cacheH_ = bgW_ = bgH_ = 0;
  cacheBack_ = bgFelt_ = -1;
  cacheGen_ = ~0u;
}

void View::setStyle(int builtin) {
  freeImages();
  style_ = std::max(0, std::min(BUILTIN_STYLES - 1, builtin));
  ++styleGen_;
}

bool View::setImageStyle(const std::wstring& dir) {
  if (!IsImageStyle(dir)) return false;
  Bitmap* loaded[55] = {};
  for (int s = 0; s < 4; ++s)
    for (int r = 1; r <= 13; ++r) {
      Bitmap*& b = loaded[s * 13 + r - 1];
      b = loadImage(findImage(dir, cardFileBase(s, r)));
      if (!b) {  // present but unreadable
        for (Bitmap* x : loaded) delete x;
        return false;
      }
    }
  loaded[52] = loadImage(findImage(dir, L"joker_black"));  // optional: drawn if missing
  loaded[53] = loadImage(findImage(dir, L"joker_red"));
  loaded[54] = loadImage(findImage(dir, L"back"));
  freeImages();
  std::copy(loaded, loaded + 55, imgs_);
  style_ = STYLE_IMAGES;
  ++styleGen_;
  return true;
}

void View::drawCard(Graphics& g, const Card& c, float x, float y) {
  ensureCache();
  Bitmap* b = c.up ? faces_[faceIndex(c)] : back_;
  if (b) blit(g, b, x, y);
}

// Room left below a fanned column for its spread cards, in card widths: a
// share of the room the game's layout leaves for it (layoutH, enough for its
// longest column in full), but at least about nine face-up cards.
constexpr float FAN_SHARE = 0.55f;
constexpr float FAN_MIN = 9 * 0.27f;

// The nearest pile below pile `p` that overlaps it sideways, or -1.
static int pileBelow(const Game& g, int p) {
  const Pile& a = g.piles[p];
  int best = -1;
  for (int q = 0; q < (int)g.piles.size(); ++q) {
    const Pile& b = g.piles[q];
    if (q == p || b.y <= a.y + 0.01f || std::fabs(b.x - a.x) >= 0.99f) continue;
    if (best < 0 || b.y < g.piles[best].y) best = q;
  }
  return best;
}

void View::layout(const Game& g, int W, int H) {
  w = W;
  h = H;
  const float m = 0.35f;
  // A game's layoutH leaves room for its longest column spread out in full,
  // which makes the cards small. Columns squeeze to fit (cardBoxes), so leave
  // less room below each column (FAN_SHARE).
  float needH = 0, fixedH = 0;
  for (int p = 0; p < (int)g.piles.size(); ++p) {
    const Pile& pl = g.piles[p];
    float bottom = pl.y + CARD_H;
    fixedH = std::max(fixedH, bottom);
    if (pl.fan == Fan::Down && pileBelow(g, p) < 0) bottom += std::max(FAN_MIN, FAN_SHARE * (g.layoutH - bottom));
    needH = std::max(needH, bottom);
  }
  needH = std::max(fixedH, std::min(needH, g.layoutH));
  float s1 = W / (g.layoutW + 2 * m);
  float s2 = H / (needH + 1.6f * m);
  cw = std::floor(std::max(24.0f, std::min(std::min(s1, s2), 320.0f)));
  ch = std::floor(cw * CARD_H);
  ox = std::floor((W - g.layoutW * cw) / 2);
  oy = std::floor(m * 0.8f * cw);
}

void View::ensureCache() {
  int W = (int)cw, H = (int)ch;
  if (W <= 0 || H <= 0) return;
  int drawn = style_ == STYLE_IMAGES ? 0 : style_;  // drawn style, for anything an image style lacks
  if (W != cacheW_ || H != cacheH_ || cacheGen_ != styleGen_) {
    for (int k = 0; k < 54; ++k) {
      delete faces_[k];
      faces_[k] = new Bitmap(W, H, PixelFormat32bppPARGB);
      Graphics g(faces_[k]);
      g.SetSmoothingMode(SmoothingModeAntiAlias);
      g.SetTextRenderingHint(TextRenderingHintAntiAlias);
      g.Clear(Color(0, 0, 0, 0));
      Card c;
      c.suit = (int8_t)(k < 52 ? k / 13 : (k == 52 ? 0 : 2));
      c.rank = (int8_t)(k < 52 ? k % 13 + 1 : 14);
      c.up = true;
      if (imgs_[k])
        drawImageCard(g, imgs_[k], (float)W, (float)H);
      else
        DrawCardFace(g, c, (float)W, (float)H, drawn);
    }
    cacheW_ = W;
    cacheH_ = H;
    cacheGen_ = styleGen_;
    cacheBack_ = -1;
  }
  if (cacheBack_ != back) {
    delete back_;
    back_ = new Bitmap(W, H, PixelFormat32bppPARGB);
    Graphics g(back_);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    if (imgs_[54])
      drawImageCard(g, imgs_[54], (float)W, (float)H);
    else
      DrawCardBack(g, back, (float)W, (float)H, drawn);
    cacheBack_ = back;
  }
  if (bgW_ != w || bgH_ != h || bgFelt_ != felt) {
    delete bg_;
    bg_ = new Bitmap(std::max(1, w), std::max(1, h), PixelFormat32bppPARGB);
    Graphics g(bg_);
    DrawFelt(g, felt, w, h);
    bgW_ = w;
    bgH_ = h;
    bgFelt_ = felt;
  }
}

Box View::slot(const Game& g, int p) const {
  const Pile& pl = g.piles[p];
  return Box{ox + pl.x * cw, oy + pl.y * cw, cw, ch};
}

std::vector<Box> View::cardBoxes(const Game& g, int p) const {
  const Pile& pl = g.piles[p];
  Box s = slot(g, p);
  int n = (int)pl.cards.size();
  std::vector<Box> out(n, s);
  if (n < 2) return out;
  if (pl.fan == Fan::Down) {
    float up = cw * 0.27f, dn = cw * 0.11f;
    int nUp = 0, nDn = 0;
    for (int k = 0; k < n - 1; ++k) ++(pl.cards[k].up ? nUp : nDn);
    // Down to the window's bottom, or to the pile below this one.
    int below = pileBelow(g, p);
    float limit = below >= 0 ? slot(g, below).y - cw * 0.1f : (float)h;
    float avail = std::max(0.0f, limit - s.y - ch - cw * 0.08f);
    // Too long to fit: close up the face-down cards first (down to a sliver
    // each), then the face-up ones.
    if (nUp * up + nDn * dn > avail) {
      float dnMin = cw * 0.04f;
      if (nUp * up + nDn * dnMin <= avail) {
        dn = (avail - nUp * up) / std::max(1, nDn);
      } else {
        dn = std::min(dn, dnMin);
        up = nUp > 0 ? std::max(0.0f, avail - nDn * dn) / nUp : up;
        if (nUp == 0) dn = avail / std::max(1, nDn);
      }
    }
    float y = s.y;
    for (int k = 0; k < n; ++k) {
      out[k].y = y;
      y += pl.cards[k].up ? up : dn;
    }
  } else if (pl.fan == Fan::Right) {
    int first = pl.showLimit > 0 ? std::max(0, n - pl.showLimit) : 0;
    float step = cw * 0.24f, need = (n - 1 - first) * step;
    float avail = w - s.x - cw - 4;
    float f = (need > avail && need > 0) ? std::max(0.0f, avail) / need : 1.0f;
    for (int k = 0; k < n; ++k) out[k].x = s.x + (k > first ? (k - first) * step * f : 0);
  }
  return out;
}

bool View::hit(const Game& g, float x, float y, int& P, int& I) const {
  for (int p = (int)g.piles.size() - 1; p >= 0; --p) {
    const Pile& pl = g.piles[p];
    int n = (int)pl.cards.size();
    if (n > 0) {
      auto b = cardBoxes(g, p);
      for (int k = n - 1; k >= 0; --k) {
        if (pl.fan == Fan::None && k < n - 1) break;
        if (b[k].has(x, y)) {
          P = p;
          I = k;
          return true;
        }
      }
    } else if ((pl.slotVisible || pl.kind == Kind::Stock) && slot(g, p).has(x, y)) {
      P = p;
      I = -1;
      return true;
    }
  }
  return false;
}

int View::dropTarget(const Game& g) const {
  if (!drag.active) return -1;
  Box d{drag.mx - drag.gx, drag.my - drag.gy, cw, ch};
  int best = -1;
  float bestA = 0;
  for (int p = 0; p < (int)g.piles.size(); ++p) {
    if (p == drag.src) continue;
    const Pile& pl = g.piles[p];
    Box t;
    if (pl.cards.empty()) {
      if (!pl.slotVisible) continue;
      t = slot(g, p);
    } else {
      t = cardBoxes(g, p).back();
    }
    float ix = std::min(d.x + d.w, t.x + t.w) - std::max(d.x, t.x);
    float iy = std::min(d.y + d.h, t.y + t.h) - std::max(d.y, t.y);
    if (ix <= 0 || iy <= 0) continue;
    float a = ix * iy;
    if (a > bestA && g.canDrop(drag.src, drag.idx, p)) {
      best = p;
      bestA = a;
    }
  }
  return best;
}

void View::drawSlot(Graphics& g, const Game& game, int p) {
  Box s = slot(game, p);
  const Pile& pl = game.piles[p];
  GraphicsPath sp;
  addRound(sp, s.x + 1, s.y + 1, s.w - 2, s.h - 2, cw * 0.07f);
  SolidBrush fill(Color(28, 255, 255, 255));
  g.FillPath(&fill, &sp);
  Pen pen(Color(90, 255, 255, 255), std::max(1.0f, cw * 0.015f));
  g.DrawPath(&pen, &sp);

  const wchar_t* label = nullptr;
  if (pl.kind == Kind::Foundation && pl.empty == Empty::Ace) label = L"A";
  if (pl.kind == Kind::Foundation && pl.empty == Empty::Base) label = RANKS[std::max(0, std::min(13, game.base()))];
  if (pl.kind == Kind::Tableau && pl.empty == Empty::King) label = L"K";
  if (label) {
    Font font(sansFace(), cw * 0.36f, FontStyleBold, UnitPixel);
    SolidBrush tb(Color(64, 255, 255, 255));
    StringFormat cf;
    cf.SetAlignment(StringAlignmentCenter);
    cf.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(label, -1, &font, RectF(s.x, s.y, s.w, s.h), &cf, &tb);
  }
  if (pl.kind == Kind::Stock && game.canDeal()) {
    float r = cw * 0.22f, cx = s.x + s.w / 2, cy = s.y + s.h / 2;
    Pen arc(Color(130, 255, 255, 255), std::max(2.0f, cw * 0.06f));
    g.DrawArc(&arc, cx - r, cy - r, 2 * r, 2 * r, -60.f, 300.f);
  }
}

void View::outline(Graphics& g, const Box& b) {
  GraphicsPath p;
  addRound(p, b.x - 1, b.y - 1, b.w + 2, b.h + 2, cw * 0.08f);
  Pen pen(Color(235, 255, 214, 0), std::max(2.0f, cw * 0.035f));
  g.DrawPath(&pen, &p);
}

void View::render(Graphics& g, const Game& game) {
  ensureCache();
  g.SetCompositingQuality(CompositingQualityHighSpeed);
  g.SetInterpolationMode(InterpolationModeNearestNeighbor);
  g.SetPixelOffsetMode(PixelOffsetModeHalf);
  if (bg_) blit(g, bg_, 0, 0);
  g.SetSmoothingMode(SmoothingModeAntiAlias);

  for (int p = 0; p < (int)game.piles.size(); ++p) {
    const Pile& pl = game.piles[p];
    int n = (int)pl.cards.size();
    int limit = (drag.active && drag.src == p) ? drag.idx : n;
    if (limit == 0) {
      if (pl.slotVisible || pl.kind == Kind::Stock) drawSlot(g, game, p);
      continue;
    }
    auto b = cardBoxes(game, p);
    int start = pl.fan == Fan::None ? std::max(0, limit - 2) : 0;
    for (int k = start; k < limit; ++k) {
      const Card& c = pl.cards[k];
      blit(g, c.up ? faces_[faceIndex(c)] : back_, b[k].x, b[k].y);
    }
  }

  // Click to Move: the selected cards, tinted with a highlight colour.
  if (selSrc >= 0 && selSrc < (int)game.piles.size() && selIdx >= 0 &&
      selIdx < (int)game.piles[selSrc].cards.size()) {
    auto b = cardBoxes(game, selSrc);
    Box u = b[selIdx];
    for (size_t k = selIdx; k < b.size(); ++k) {
      float x2 = std::max(u.x + u.w, b[k].x + b[k].w), y2 = std::max(u.y + u.h, b[k].y + b[k].h);
      u.w = x2 - u.x;
      u.h = y2 - u.y;
    }
    GraphicsPath p;
    addRound(p, u.x, u.y, u.w, u.h, cw * 0.07f);
    SolidBrush tint(Color(110, 52, 101, 164));
    g.FillPath(&tint, &p);
    Pen edge(Color(230, 52, 101, 164), std::max(2.0f, cw * 0.03f));
    g.DrawPath(&edge, &p);
  }

  if (hintStock && game.stock >= 0) outline(g, slot(game, game.stock));
  if (hintSrc >= 0 && hintSrc < (int)game.piles.size() && hintIdx >= 0 &&
      hintIdx < (int)game.piles[hintSrc].cards.size()) {
    auto b = cardBoxes(game, hintSrc);
    Box u = b[hintIdx];
    for (size_t k = hintIdx; k < b.size(); ++k) {
      float x2 = std::max(u.x + u.w, b[k].x + b[k].w), y2 = std::max(u.y + u.h, b[k].y + b[k].h);
      u.w = x2 - u.x;
      u.h = y2 - u.y;
    }
    outline(g, u);
    if (hintDst >= 0) {
      const Pile& d = game.piles[hintDst];
      outline(g, d.cards.empty() ? slot(game, hintDst) : cardBoxes(game, hintDst).back());
    }
  }

  if (drag.active && drag.src >= 0) {
    const Pile& pl = game.piles[drag.src];
    auto b = cardBoxes(game, drag.src);
    float dx = drag.mx - drag.gx - b[drag.idx].x, dy = drag.my - drag.gy - b[drag.idx].y;
    SolidBrush shadow(Color(60, 0, 0, 0));
    GraphicsPath sp;
    Box last = b.back();
    addRound(sp, b[drag.idx].x + dx + 3, b[drag.idx].y + dy + 4, last.x - b[drag.idx].x + cw,
             last.y - b[drag.idx].y + ch, cw * 0.07f);
    g.FillPath(&shadow, &sp);
    for (int k = drag.idx; k < (int)pl.cards.size(); ++k) {
      const Card& c = pl.cards[k];
      blit(g, c.up ? faces_[faceIndex(c)] : back_, b[k].x + dx, b[k].y + dy);
    }
  }
}

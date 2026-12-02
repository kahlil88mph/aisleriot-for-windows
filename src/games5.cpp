// Fifth batch of games (rules checked against AisleRiot's own help pages).
#include <algorithm>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

Pile& discardRules(Pile& p) {
  p.build = Build::None;
  p.empty = Empty::None;
  p.pick = Pick::None;
  return p;
}

// ------------------------------------------------------------------ Westhaven
class Westhaven : public Game {
 public:
  const wchar_t* name() const override { return L"Westhaven"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Ten piles of three cards are dealt, the top one face up. Build the tableau down in alternating "
           L"colors. You can move either the top card or the complete face-up part of a pile. Any card or "
           L"group can fill an empty pile. Click the stock to turn one card; there is only one pass.";
  }
  bool canPick(int p, int i) const override {
    if (!Game::canPick(p, i)) return false;
    if (piles[p].kind != Kind::Tableau) return true;
    return i == (int)piles[p].cards.size() - 1 || i == 0 || !piles[p].cards[i - 1].up;
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(SX, 0);
    float w = 10 * SX - 0.15f;
    for (int j = 0; j < 4; ++j) addFoundation(w - (4 - j) * SX + 0.15f, 0);
    for (int i = 0; i < 10; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 10; ++i) {
      put(6 + i, d, 2, false);
      put(6 + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = w;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }
};

// --------------------------------------------------------------------- Kansas
class Kansas : public Game {
 public:
  const wchar_t* name() const override { return L"Kansas"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"The foundations are built up in suit from the rank of the first card dealt there, playing Aces "
           L"on Kings; the other foundations must start with that same rank. Build the three tableau piles "
           L"down regardless of suit; groups can be moved together. Gaps are filled automatically from the "
           L"reserve; once it is empty, a gap can be filled from the waste. Click the stock to turn one "
           L"card; there is no redeal.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d >= T && piles[d].cards.empty() && s != waste) return false;
    return Game::canDrop(s, i, d);
  }
  void settle() override {
    for (int t = T; t < T + 3; ++t)
      if (piles[t].cards.empty() && !piles[R].cards.empty()) moveTop(R, t, true);
    Game::settle();
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((3 + j) * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
    }
    Pile r = mk(Kind::Reserve, 0, ROW2);
    r.pick = Pick::Top;
    add(r);
    for (int i = 0; i < 3; ++i) addTableau((4 + i) * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    put(R, d, 12, false);
    put(2, d, 1, true);
    vars[1] = piles[2].cards[0].rank;
    for (int i = 0; i < 3; ++i) put(T + i, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }

 private:
  static constexpr int R = 6, T = 7;
};

// ----------------------------------------------------------------- Eagle Wing
class EagleWing : public Game {
 public:
  const wchar_t* name() const override { return L"Eagle Wing"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"The foundations are built up in suit from the rank of the first card dealt there, playing Aces "
           L"on Kings; the other foundations must start with that same rank. Build the eight tableau piles "
           L"down in the same suit, one card at a time; each pile holds at most three cards. Gaps are "
           L"filled automatically from the reserve. When only one reserve card is left it turns face up and "
           L"can be played; once the reserve is empty, gaps can be filled from the waste or the tableau. "
           L"Click the stock to turn one card; you can go through the stock three times.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d >= T && d < T + 8 && piles[d].cards.size() >= 3) return false;
    return Game::canDrop(s, i, d);
  }
  void settle() override {
    for (int t = T; t < T + 8; ++t)
      if (piles[t].cards.empty() && !piles[R].cards.empty()) moveTop(R, t, true);
    Game::settle();
    if (piles[R].cards.size() == 1) piles[R].cards.back().up = true;
  }
  std::wstring info() const override {
    return Game::info() + L"    Reserve: " + std::to_wstring(piles[R].cards.size());
  }

 protected:
  void setup() override {
    vars[0] = 2;
    addStock(0, 0);
    addWaste(SX, 0);
    float w = 9 * SX - 0.15f;
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(w - (4 - j) * SX + 0.15f, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
    }
    Pile r = mk(Kind::Reserve, 4 * SX, ROW2 + 0.6f);
    r.pick = Pick::Top;
    r.flip = false;
    add(r);
    for (int i = 0; i < 8; ++i) {
      int t = addTableau((i < 4 ? i : i + 1) * SX, ROW2, Build::Down, SuitRule::Same, Empty::Any, Pick::Top);
      piles[t].wrap = true;
    }
    auto d = shuffled(1);
    put(R, d, 13, false);
    put(2, d, 1, true);
    vars[1] = piles[2].cards[0].rank;
    for (int i = 0; i < 8; ++i) put(T + i, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = w;
    layoutH = ROW2 + 0.6f + CARD_H + 0.6f;
  }

 private:
  static constexpr int R = 6, T = 7;
};

// ----------------------------------------------------------------- Lady Jane
class LadyJane : public Game {
 public:
  const wchar_t* name() const override { return L"Lady Jane"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"The foundations are built up in suit from the rank of the first card dealt there, playing Aces "
           L"on Kings. Build the tableau down in alternating colors; groups can be moved together. An empty "
           L"tableau pile can only be filled with a card one rank below the base card (or a group starting "
           L"with one). The top card of each of the seven reserve piles can be played to the tableau or the "
           L"foundations. Click the stock to deal one card onto each reserve pile.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int r = 0; r < 7 && !piles[stock].cards.empty(); ++r) moveTop(stock, R + r, true);
  }
  bool canDrop(int s, int i, int d) const override {
    if (d >= T && d < T + 7 && piles[d].cards.empty())
      return s != d && Game::canPick(s, i) && piles[s].cards[i].rank == (base() + 11) % 13 + 1;
    return Game::canDrop(s, i, d);
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((3 + j) * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
    }
    for (int i = 0; i < 7; ++i) {
      int t = addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::None, Pick::Sequence);
      piles[t].wrap = true;
    }
    for (int r = 0; r < 7; ++r) {
      Pile p = mk(Kind::Reserve, 7 * SX + 0.35f + (r % 2) * SX, (r / 2) * 1.6f);
      p.pick = Pick::Top;
      add(p);
    }
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) {
      put(T + i, d, i, false);
      put(T + i, d, 1, true);
    }
    for (int r = 0; r < 7; ++r) put(R + r, d, 1, true);
    put(1, d, 1, true);
    vars[1] = piles[1].cards[0].rank;
    put(stock, d, (int)d.size(), false);
    layoutW = 9 * SX + 0.35f - 0.15f;
    layoutH = 3 * 1.6f + CARD_H + 0.6f;
  }

 private:
  static constexpr int T = 5, R = 12;
};

// ---------------------------------------------------------------- Royal East
class RoyalEast : public Game {
 public:
  const wchar_t* name() const override { return L"Royal East"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four corner foundations.\n\n"
           L"The foundations are built up in suit from the rank of the first card dealt there, playing Aces "
           L"on Kings; the other corners must start with that same rank. Build the five piles of the cross "
           L"down regardless of suit, one card at a time; a King can go on an Ace. Any card can fill an "
           L"empty pile. Click the stock to turn one card; there is no redeal.";
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(0, ROW2);
    const float gx = 1.6f;
    int cells[9];
    for (int k = 0; k < 9; ++k) {
      float x = gx + (k % 3) * SX, y = (k / 3) * 1.6f;
      bool corner = k == 0 || k == 2 || k == 6 || k == 8;
      if (corner) {
        cells[k] = addFoundation(x, y);
        piles[cells[k]].empty = Empty::Base;
        piles[cells[k]].wrap = true;
      } else {
        cells[k] = addTableau(x, y, Build::Down, SuitRule::Any, Empty::Any, Pick::Top, Fan::None);
        piles[cells[k]].wrap = true;
      }
    }
    auto d = shuffled(1);
    put(cells[0], d, 1, true);
    vars[1] = piles[cells[0]].cards[0].rank;
    for (int k : {1, 3, 4, 5, 7}) put(cells[k], d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = gx + 3 * SX - 0.15f;
    layoutH = 2 * 1.6f + CARD_H;
  }
};

// ----------------------------------------------------------------- Ten Across
class TenAcross : public Game {
 public:
  const wchar_t* name() const override { return L"Ten Across"; }
  const wchar_t* rules() const override {
    return L"Goal: form four piles, each running from King down to Ace in a single suit.\n\n"
           L"A card can be moved onto the next higher card of the same suit, taking every card on top of it "
           L"along, whatever they are. Only a King (with anything on top of it) can fill an empty pile. The "
           L"two temporary spots each hold one card.";
  }
  bool won() const override {
    for (int p = 0; p < (int)piles.size(); ++p) {
      const auto& c = piles[p].cards;
      if (c.empty()) continue;
      if (piles[p].kind != Kind::Tableau || c.size() != 13) return false;
      for (int k = 0; k < 13; ++k)
        if (!c[k].up || c[k].rank != 13 - k || c[k].suit != c[0].suit) return false;
    }
    return true;
  }

 protected:
  void setup() override {
    addCell(4 * SX, 0);
    addCell(5 * SX, 0);
    for (int i = 0; i < 10; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::King, Pick::AnyUp);
    auto d = shuffled(1);
    for (int pass = 0; pass < 5; ++pass)
      for (int k = 0; k < 10; ++k) {
        int x = pass % 2 ? 9 - k : k;
        put(2 + x, d, 1, x <= pass || x >= 9 - pass);
      }
    put(0, d, 1, true);
    put(1, d, 1, true);
    layoutW = 10 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 18 * 0.27f;
  }
};

// --------------------------------------------------------- Thirteen and Treize
// Pyramid games where the waste takes part in the pairing.
class PyramidWaste : public Game {
 public:
  // The second waste card is "picked" only to pair it with the top card.
  bool canPick(int p, int i) const override { return avail(p, i) || (p == waste && canDrop(p, i, p)); }
  bool canDrop(int s, int i, int d) const override {
    int n = (int)piles[waste].cards.size();
    if (s == waste && d == waste) {  // pair within the waste
      if (n < 2 || i < 0 || i >= n - 1) return false;
      bool second = i == n - 2, bottom = bottomPlays_ && i == 0;
      return (second || bottom) && piles[waste].cards[i].rank + piles[waste].cards[n - 1].rank == 13;
    }
    if (!avail(s, i)) return false;
    int r = piles[s].cards[i].rank;
    if (d == discard_) return r == 13;
    if (d < 28) return !piles[d].cards.empty() && piles[d].cards[0].up && !covered(d) && piles[d].cards[0].rank + r == 13;
    if (d == waste) return n > 0 && piles[d].cards.back().rank + r == 13;
    return false;
  }
  void applyMove(const Move& m) override {
    auto take = [this](int p, int idx) {
      auto& c = piles[p].cards;
      Card x = c[idx];
      c.erase(c.begin() + idx);
      x.up = true;
      piles[discard_].cards.push_back(x);
    };
    if (m.src == m.dst) {
      take(m.src, (int)piles[m.src].cards.size() - 1);
      take(m.src, m.idx);
      return;
    }
    if (m.dst != discard_) take(m.dst, (int)piles[m.dst].cards.size() - 1);
    take(m.src, m.idx);
  }
  bool click(int p, int i) override {
    if (avail(p, i) && piles[p].cards[i].rank == 13) {
      applyMove({p, i, discard_});
      return true;
    }
    if (p == waste) {
      int n = (int)piles[p].cards.size();
      for (int j : {n - 2, 0})
        if (j >= 0 && j < n - 1 && canDrop(waste, j, waste)) {
          applyMove({waste, j, waste});
          return true;
        }
    }
    return false;
  }
  void settle() override {
    for (int k = 0; k < 28; ++k)
      if (!piles[k].cards.empty() && !covered(k)) piles[k].cards[0].up = true;
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  void table(bool faceDown, bool bottomPlays) {
    bottomPlays_ = bottomPlays;
    for (int r = 0; r < 7; ++r)
      for (int c = 0; c <= r; ++c) {
        Pile p = mk(Kind::Tableau, (6 - r) * SX / 2 + c * SX, r * 0.55f);
        p.slotVisible = false;
        add(p);
      }
    addStock(0, 5.15f);
    addWaste(SX + 0.2f, 5.15f, Fan::Right, bottomPlays ? 0 : 2);
    discard_ = addFoundation(6 * SX, 0);  // top right, clear of the fanned waste
    discardRules(piles[discard_]);
    auto d = shuffled(1);
    for (int k = 0; k < 28; ++k) put(k, d, 1, !faceDown || k >= 21);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = 5.15f + CARD_H;
  }

 private:
  bool avail(int p, int i) const {
    if (p < 28) return !piles[p].cards.empty() && i == 0 && piles[p].cards[0].up && !covered(p);
    if (p == waste) {
      int n = (int)piles[p].cards.size();
      return i >= 0 && i < n && (i == n - 1 || (bottomPlays_ && i == 0));
    }
    return false;
  }
  bool covered(int k) const {
    int r = 0;
    while ((r + 1) * (r + 2) / 2 <= k) ++r;
    if (r == 6) return false;
    int child = (r + 1) * (r + 2) / 2 + (k - r * (r + 1) / 2);
    return !piles[child].cards.empty() || !piles[child + 1].cards.empty();
  }
  int discard_ = 0;
  bool bottomPlays_ = false;
};

class Thirteen : public PyramidWaste {
 public:
  const wchar_t* name() const override { return L"Thirteen"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"The pyramid is dealt face down except for the bottom row; a card turns face up once nothing "
           L"overlaps it. Remove pairs of exposed cards that add up to 13 by dragging one onto the other "
           L"(Jack = 11, Queen = 12); Kings are removed alone with a click. The top card of the waste can "
           L"be paired with a pyramid card, or with the card beneath it by clicking the waste. Click the "
           L"stock to turn one card; there is no redeal.";
  }

 protected:
  void setup() override { table(true, false); }
};

class Treize : public PyramidWaste {
 public:
  const wchar_t* name() const override { return L"Treize"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"The pyramid is dealt face up. Remove pairs of exposed cards that add up to 13 by dragging one "
           L"onto the other (Jack = 11, Queen = 12); Kings are removed alone with a click. Both the top and "
           L"the bottom card of the waste are available, and the top card can be paired with the card "
           L"beneath it by clicking the waste. Click the stock to turn one card; there is no redeal.";
  }

 protected:
  void setup() override { table(false, true); }
};

// ------------------------------------------------------------ Napoleon's Tomb
class NapoleonsTomb : public Game {
 public:
  const wchar_t* name() const override { return L"Napoleon's Tomb"; }
  const wchar_t* rules() const override {
    return L"Goal: move every card to the foundations, regardless of suit.\n\n"
           L"The four corners are built up from 7 to King. The centre is built down from 6 to Ace, then "
           L"starts again at 6, four times over. The four other spaces each hold one card. Click the stock "
           L"to turn one card; there is no redeal.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind != Kind::Foundation) return Game::canDrop(s, i, d);
    if (s == d || i != (int)piles[s].cards.size() - 1) return false;
    int r = piles[s].cards[i].rank;
    const auto& f = piles[d].cards;
    if (d == centre_) return f.empty() ? r == 6 : (f.back().rank == 1 ? r == 6 : r == f.back().rank - 1);
    return f.empty() ? r == 7 : (f.back().rank < 13 && r == f.back().rank + 1);
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(0, ROW2);
    const float gx = 1.6f;
    for (int k = 0; k < 9; ++k) {
      float x = gx + (k % 3) * SX, y = (k / 3) * 1.6f;
      if (k == 0 || k == 2 || k == 6 || k == 8 || k == 4) {
        int f = add(mk(Kind::Foundation, x, y));
        if (k == 4) centre_ = f;
      } else {
        addCell(x, y);
      }
    }
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = gx + 3 * SX - 0.15f;
    layoutH = 2 * 1.6f + CARD_H;
  }

 private:
  int centre_ = 0;
};

// ------------------------------------------------------------------ Accordion
class Accordion : public Game {
 public:
  const wchar_t* name() const override { return L"Accordion"; }
  const wchar_t* rules() const override {
    return L"Goal: squeeze the whole deck onto a single pile.\n\n"
           L"Read the cards as one line, left to right and row by row. A card can be moved onto the card "
           L"immediately to its left, or three places to its left, if they match in suit or rank; the "
           L"covered card is removed and the line closes up. Click a card to move it three places if "
           L"possible, otherwise one place; or drag it.";
  }
  bool canPick(int p, int i) const override { return p < 52 && i == 0 && !piles[p].cards.empty(); }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i) || d >= 52 || (d != s - 1 && d != s - 3) || d < 0 || piles[d].cards.empty()) return false;
    const Card &a = piles[s].cards[0], &b = piles[d].cards[0];
    return a.rank == b.rank || a.suit == b.suit;
  }
  void applyMove(const Move& m) override {
    moveTop(m.dst, discard_, true);
    moveTop(m.src, m.dst, true);
    for (int k = m.src; k + 1 < 52 && !piles[k + 1].cards.empty(); ++k) moveTop(k + 1, k, true);
  }
  bool click(int p, int i) override {
    for (int d : {p - 3, p - 1})
      if (canDrop(p, i, d)) {
        applyMove({p, i, d});
        return true;
      }
    return false;
  }
  bool won() const override { return piles[discard_].cards.size() == 51; }
  std::wstring info() const override { return L"Cards left: " + std::to_wstring(52 - piles[discard_].cards.size()); }

 protected:
  void setup() override {
    const float step = 1.06f;
    for (int k = 0; k < 52; ++k) {
      Pile p = mk(Kind::Tableau, (k % 9) * step, (k / 9) * 1.5f);
      p.slotVisible = false;
      add(p);
    }
    discard_ = addFoundation(8 * step, 5 * 1.5f);
    discardRules(piles[discard_]);
    auto d = shuffled(1);
    for (int k = 0; k < 52; ++k) put(k, d, 1, true);
    layoutW = 9 * step - 0.06f;
    layoutH = 5 * 1.5f + CARD_H;
  }

 private:
  int discard_ = 0;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch5(std::vector<GameInfo>& list) {
  list.push_back({L"Accordion", make<Accordion>});
  list.push_back({L"Eagle Wing", make<EagleWing>});
  list.push_back({L"Kansas", make<Kansas>});
  list.push_back({L"Lady Jane", make<LadyJane>});
  list.push_back({L"Napoleon's Tomb", make<NapoleonsTomb>});
  list.push_back({L"Royal East", make<RoyalEast>});
  list.push_back({L"Ten Across", make<TenAcross>});
  list.push_back({L"Thirteen", make<Thirteen>});
  list.push_back({L"Treize", make<Treize>});
  list.push_back({L"Westhaven", make<Westhaven>});
}

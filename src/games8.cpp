// Eighth batch of games (rules checked against AisleRiot's own help pages
// and rule files).
#include <algorithm>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

void noPlay(Pile& p) {
  p.build = Build::None;
  p.empty = Empty::None;
  p.pick = Pick::None;
}

// ------------------------------------------------------------------- Backbone
class Backbone : public Game {
 public:
  const wchar_t* name() const override { return L"Backbone"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: build all eight foundations up by suit from Ace to King.\n\n"
           L"Build the eight tableau piles down in the same suit, one card at a time. The reserve is two "
           L"columns of nine cards with a single card (the backbone) on top of both: the columns can only "
           L"be played once the backbone card has gone. Reserve cards can go to the foundations or onto "
           L"tableau cards, but not into an empty tableau pile; any other card can fill one. Click the "
           L"stock to turn one card; there is one redeal.";
  }
  bool canPick(int p, int i) const override {
    if ((p == L || p == R) && !piles[S].cards.empty()) return false;
    return Game::canPick(p, i);
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind == Kind::Tableau && piles[d].cards.empty() && piles[s].kind == Kind::Reserve) return false;
    return Game::canDrop(s, i, d);
  }

 protected:
  void setup() override {
    vars[0] = 1;
    for (int j = 0; j < 8; ++j) {
      int f = addFoundation((4 + j % 4) * SX, (j / 4) * 1.6f);
      piles[f].pick = Pick::None;
    }
    for (int k = 0; k < 8; ++k)
      addTableau((k < 4 ? 0 : 3) * SX, (k % 4) * 1.6f, Build::Down, SuitRule::Same, Empty::Any, Pick::Top, Fan::None);
    Pile s = mk(Kind::Reserve, 1.5f * SX, 0);
    s.pick = Pick::Top;
    add(s);
    for (int k = 0; k < 2; ++k) {
      Pile r = mk(Kind::Reserve, (1 + k) * SX, 1.6f, Fan::Down);
      r.pick = Pick::Top;
      add(r);
    }
    addStock(5 * SX, 3.2f);
    addWaste(6 * SX, 3.2f);
    auto d = shuffled(2);
    for (int k = 0; k < 8; ++k) put(8 + k, d, 1, true);
    put(L, d, 9, true);
    put(R, d, 9, true);
    put(S, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 8 * SX - 0.15f;
    layoutH = 3 * 1.6f + CARD_H;
  }

 private:
  static constexpr int S = 16, L = 17, R = 18;
};

// -------------------------------------------------------------------- Camelot
class Camelot : public Game {
 public:
  const wchar_t* name() const override { return L"Camelot"; }
  const wchar_t* rules() const override {
    return L"Goal: clear every card except the court cards, leaving Kings in the corners, Queens in the "
           L"middle of the top and bottom rows and Jacks in the middle of the outer columns.\n\n"
           L"Phase one: click the stock to turn a card, then place it on the grid. Kings may only go in a "
           L"corner, Queens only in the middle of the top or bottom row, and Jacks only in the middle of the "
           L"left or right column; other cards can go in any empty space. Phase two starts once the grid "
           L"is full: remove tens with a click, and pairs that add up to ten by dragging one onto the "
           L"other. You can go back to phase one at any time by turning another card. The game is lost if "
           L"a court card has nowhere to go, or the grid is full and nothing can be removed.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty() && piles[waste].cards.empty(); }
  void deal() override {
    moveTop(stock, waste, true);
    vars[2] = 0;
  }
  bool canPick(int p, int i) const override {
    int n = (int)piles[p].cards.size();
    if (i < 0 || i != n - 1) return false;
    if (p == waste) return true;
    return p < 16 && vars[2] == 1 && piles[p].cards[i].rank <= 10;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    const Card& c = piles[s].cards[i];
    if (s == waste) return d < 16 && piles[d].cards.empty() && fits(d, c.rank);
    if (d == discard_) return c.rank == 10;
    return d < 16 && !piles[d].cards.empty() && c.rank <= 9 && piles[d].cards.back().rank + c.rank == 10;
  }
  void applyMove(const Move& m) override {
    if (m.src == waste) {
      Game::applyMove(m);
      return;
    }
    if (m.dst != discard_) moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool click(int p, int i) override {
    if (p == waste) {
      for (int d = 0; d < 16; ++d)
        if (canDrop(p, i, d)) {
          applyMove({p, i, d});
          return true;
        }
      return false;
    }
    if (!canDrop(p, i, discard_)) return false;
    applyMove({p, i, discard_});
    return true;
  }
  void settle() override {
    int filled = 0;
    for (int k = 0; k < 16; ++k) filled += !piles[k].cards.empty();
    if (filled == 16 || (piles[stock].cards.empty() && piles[waste].cards.empty())) vars[2] = 1;
  }
  bool won() const override {
    return piles[discard_].cards.size() == 40 && piles[stock].cards.empty() && piles[waste].cards.empty();
  }
  std::wstring info() const override {
    return std::wstring(vars[2] ? L"Phase two: remove cards" : L"Phase one: place cards") +
           L"    Stock: " + std::to_wstring(piles[stock].cards.size());
  }

 protected:
  void setup() override {
    for (int k = 0; k < 16; ++k) {
      Pile p = mk(Kind::Tableau, 1.5f + (k % 4) * SX, (k / 4) * 1.55f);
      noPlay(p);
      add(p);
    }
    addStock(0, 0);
    addWaste(0, 1.6f);
    discard_ = addFoundation(0, 3.25f);
    noPlay(piles[discard_]);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.5f + 4 * SX - 0.15f;
    layoutH = 3 * 1.55f + CARD_H;
  }

 private:
  static bool fits(int k, int rank) {
    bool corner = k == 0 || k == 3 || k == 12 || k == 15;
    bool queenSpot = k == 1 || k == 2 || k == 13 || k == 14;
    bool jackSpot = k == 4 || k == 8 || k == 7 || k == 11;
    if (rank == 13) return corner;
    if (rank == 12) return queenSpot;
    if (rank == 11) return jackSpot;
    return true;
  }
  int discard_ = 0;
};

// ----------------------------------------------------------------- Eliminator
class Eliminator : public Game {
 public:
  const wchar_t* name() const override { return L"Eliminator"; }
  const wchar_t* rules() const override {
    return L"Goal: move every card to the foundations.\n\n"
           L"The whole deck is dealt into four piles of thirteen; only the top cards can be played. Any "
           L"card can start a foundation, and each foundation is built up or down by one, regardless of "
           L"suit; King and Ace are next to each other.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind != Kind::Foundation) return false;
    if (s == d || !canPick(s, i) || i != (int)piles[s].cards.size() - 1) return false;
    if (piles[d].cards.empty()) return true;
    int diff = std::abs(piles[d].cards.back().rank - piles[s].cards[i].rank);
    return diff == 1 || diff == 12;
  }

 protected:
  void setup() override {
    for (int j = 0; j < 6; ++j) {
      int f = addFoundation(j * SX, 0);
      piles[f].empty = Empty::Any;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 4; ++i)
      addTableau((1 + i) * SX, ROW2, Build::None, SuitRule::Any, Empty::None, Pick::Top);
    auto d = shuffled(1);
    for (int i = 0; i < 4; ++i) put(6 + i, d, 13, true);
    layoutW = 6 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 12 * 0.27f;
  }
};

// ------------------------------------------------------------------ First Law
class FirstLaw : public Game {
 public:
  const wchar_t* name() const override { return L"First Law"; }
  const wchar_t* rules() const override {
    return L"Goal: remove every card. This is a game of pure luck: everything happens when you click the "
           L"stock.\n\n"
           L"Each click deals one card onto each of the four piles. Cards showing the same rank are moved "
           L"onto the leftmost pile that shows it. If all four cards showing are the same rank, they are "
           L"removed. When the stock runs out, the piles are gathered up, right on left, and dealt again "
           L"without shuffling. The game is over if three passes go by without removing anything.";
  }
  bool canDeal() const override {
    if (won() || vars[3] >= 3) return false;
    return true;
  }
  void deal() override {
    if (!piles[stock].cards.empty()) {
      for (int t = 1; t <= 4 && !piles[stock].cards.empty(); ++t) moveTop(stock, t, true);
      return;
    }
    std::vector<Card> all;
    for (int t = 1; t <= 4; ++t) {
      for (auto& c : piles[t].cards) all.push_back(c);
      piles[t].cards.clear();
    }
    for (auto it = all.rbegin(); it != all.rend(); ++it) {
      Card c = *it;
      c.up = false;
      piles[stock].cards.push_back(c);
    }
    vars[3] = vars[2] == 0 ? vars[3] + 1 : 0;  // passes without a removal
    vars[2] = 0;
  }
  void settle() override {
    for (bool changed = true; changed;) {
      changed = false;
      bool four = true;
      for (int t = 1; t <= 4; ++t)
        four = four && !piles[t].cards.empty() && piles[t].cards.back().rank == piles[1].cards.back().rank;
      if (four) {
        for (int t = 1; t <= 4; ++t) moveTop(t, discard_, true);
        vars[2] = 1;
        changed = true;
        continue;
      }
      for (int p = 2; p <= 4 && !changed; ++p) {
        if (piles[p].cards.empty()) continue;
        for (int q = 1; q < p; ++q)
          if (!piles[q].cards.empty() && piles[q].cards.back().rank == piles[p].cards.back().rank) {
            moveTop(p, q, true);
            changed = true;
            break;
          }
      }
    }
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }
  std::wstring info() const override {
    return L"Stock: " + std::to_wstring(piles[stock].cards.size()) + L"    Removed: " +
           std::to_wstring(piles[discard_].cards.size());
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int t = 0; t < 4; ++t) {
      int p = addTableau(1.4f + t * SX, 0, Build::None, SuitRule::Any, Empty::None, Pick::None);
      piles[p].slotVisible = true;
    }
    discard_ = addFoundation(1.4f + 4 * SX + 0.3f, 0);
    noPlay(piles[discard_]);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.4f + 5 * SX + 0.3f - 0.15f;
    layoutH = CARD_H + 16 * 0.27f;
  }

 private:
  int discard_ = 0;
};

// ------------------------------------------------------------------- Hamilton
class Hamilton : public Game {
 public:
  const wchar_t* name() const override { return L"Hamilton"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"First choose the starting card: click the stock to turn a card into the chooser, then either "
           L"play it to a foundation or click the stock again to put it back and try the next one. If none "
           L"of the first three cards is chosen, the game is over. The foundations are built up in suit "
           L"from the starting rank, wrapping from King to Ace.\n\n"
           L"Build the tableau down in the same color. Runs that are in order and in one suit can be moved "
           L"together, and any card or such run can fill an empty pile. After the start card is chosen, "
           L"each click on the stock deals one card onto every tableau pile.";
  }
  bool canDeal() const override {
    if (base() == 0) return vars[2] < 3;
    return !piles[stock].cards.empty();
  }
  void deal() override {
    if (base() == 0) {
      if (!piles[1].cards.empty()) {
        Card c = piles[1].cards.back();
        piles[1].cards.pop_back();
        c.up = false;
        piles[stock].cards.insert(piles[stock].cards.begin(), c);
      }
      moveTop(stock, 1, true);
      ++vars[2];
      return;
    }
    for (int t = T; t < T + 7 && !piles[stock].cards.empty(); ++t) moveTop(stock, t, true);
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind == Kind::Foundation && base() == 0)
      return s == 1 && piles[d].cards.empty() && i == (int)piles[s].cards.size() - 1;
    if (s == 1) return false;
    return Game::canDrop(s, i, d);
  }
  void applyMove(const Move& m) override {
    if (piles[m.dst].kind == Kind::Foundation && base() == 0) vars[1] = piles[m.src].cards[m.idx].rank;
    Game::applyMove(m);
  }
  std::wstring info() const override {
    return base() ? Game::info() : L"Choose a starting card (" + std::to_wstring(3 - vars[2]) + L" chances left)";
  }

 protected:
  void setup() override {
    addStock(0, 0);
    Pile ch = mk(Kind::Waste, SX, 0);
    ch.pick = Pick::Top;
    add(ch);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((3 + j) * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 7; ++i) {
      int t = addTableau(i * SX, ROW2, Build::Down, SuitRule::Color, Empty::Any, Pick::Sequence);
      piles[t].seqSuit = (int)SuitRule::Same;
      piles[t].wrap = true;
    }
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) put(T + i, d, i + 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 18 * 0.27f;
  }

 private:
  static constexpr int T = 6;
};

// ------------------------------------------------------------- King's Audience
class KingsAudience : public Game {
 public:
  const wchar_t* name() const override { return L"King's Audience"; }
  const wchar_t* rules() const override {
    return L"Goal: move every card into the audience chamber.\n\n"
           L"The sixteen cards around the edge (the antechamber) and the top card of the waste are "
           L"available. When a King and Queen of the same suit are both available, drag one onto the other "
           L"(or click either) to seat them on a throne. A Jack and Ace of the same suit go to a "
           L"foundation the same way, with the Jack on top; the foundation is then built down in suit from "
           L"10 to 2. Gaps in the antechamber are refilled from the waste, or from the stock if the waste "
           L"is empty. Click the stock to turn one card; there is no redeal.";
  }
  bool canPick(int p, int i) const override { return avail(p, i); }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !avail(s, i)) return false;
    const Card& c = piles[s].cards[i];
    if (d < 16 || d == waste) {
      if (!avail(d, (int)piles[d].cards.size() - 1)) return false;
      return partner(c, piles[d].cards.back());
    }
    if (d >= F && d < F + 4 && !piles[d].cards.empty()) {
      const Card& t = piles[d].cards.back();
      return c.rank >= 2 && c.rank <= 10 && t.suit == c.suit && t.rank == c.rank + 1;
    }
    return false;
  }
  void applyMove(const Move& m) override {
    if (m.dst >= 16 && m.dst != waste) {
      Game::applyMove(m);
      return;
    }
    Card a = piles[m.src].cards.back(), b = piles[m.dst].cards.back();
    piles[m.src].cards.pop_back();
    piles[m.dst].cards.pop_back();
    bool court = a.rank >= 12;
    int base = court ? TH : F;
    int slot = base;
    while (!piles[slot].cards.empty()) ++slot;
    // Queen under King; Ace under Jack.
    if ((court && a.rank == 13) || (!court && a.rank == 11)) std::swap(a, b);
    a.up = b.up = true;
    piles[slot].cards.push_back(a);
    piles[slot].cards.push_back(b);
  }
  bool click(int p, int i) override {
    if (!avail(p, i)) return false;
    for (int d = 0; d < 18; ++d)
      if ((d < 16 || d == waste) && canDrop(p, i, d)) {
        applyMove({p, i, d});
        return true;
      }
    return false;
  }
  void settle() override {
    for (int r = 0; r < 16; ++r) {
      if (!piles[r].cards.empty()) continue;
      if (!piles[waste].cards.empty())
        moveTop(waste, r, true);
      else if (!piles[stock].cards.empty())
        moveTop(stock, r, true);
    }
  }

 protected:
  void setup() override {
    const float gx = 1.45f, gy = 1.55f;
    // The antechamber: a 6 x 4 ring, clockwise from the top left.
    int ring[16][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {5, 1}, {5, 2},
                       {5, 3}, {4, 3}, {3, 3}, {2, 3}, {1, 3}, {0, 3}, {0, 2}, {0, 1}};
    for (auto& rc : ring) {
      Pile p = mk(Kind::Reserve, gx + rc[0] * SX, rc[1] * gy);
      p.pick = Pick::Top;
      add(p);
    }
    addStock(0, 0);
    addWaste(0, gy);
    for (int k = 0; k < 4; ++k) {
      int t = addFoundation(gx + (1 + k) * SX, gy);
      noPlay(piles[t]);
    }
    for (int k = 0; k < 4; ++k) {
      int f = addFoundation(gx + (1 + k) * SX, 2 * gy);
      noPlay(piles[f]);
    }
    auto d = shuffled(1);
    for (int r = 0; r < 16; ++r) put(r, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = gx + 6 * SX - 0.15f;
    layoutH = 3 * gy + CARD_H;
  }

 private:
  bool avail(int p, int i) const {
    return (p < 16 || p == waste) && i >= 0 && i == (int)piles[p].cards.size() - 1;
  }
  static bool partner(const Card& a, const Card& b) {
    if (a.suit != b.suit) return false;
    int lo = std::min(a.rank, b.rank), hi = std::max(a.rank, b.rank);
    return (lo == 12 && hi == 13) || (lo == 1 && hi == 11);
  }
  static constexpr int TH = 18, F = 22;
};

// ------------------------------------------------------------------ Labyrinth
class Labyrinth : public Game {
 public:
  const wchar_t* name() const override { return L"Labyrinth"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"The Aces start on the foundations. The first and last card of each of the eight piles can be "
           L"played to a foundation; there is no building on the piles. At first, gaps are filled "
           L"automatically from the stock. When you are stuck, click the stock to deal a card onto every "
           L"pile; after that, gaps are no longer filled. There is no redeal.";
  }
  bool canPick(int p, int i) const override {
    const auto& c = piles[p].cards;
    return p >= T && p < T + 8 && !c.empty() && (i == 0 || i == (int)c.size() - 1);
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind != Kind::Foundation || !canPick(s, i)) return false;
    return accepts(d, piles[s].cards[i], 1);
  }
  void applyMove(const Move& m) override {
    auto& c = piles[m.src].cards;
    Card x = c[m.idx];
    c.erase(c.begin() + m.idx);
    piles[m.dst].cards.push_back(x);
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    vars[2] = 1;
    for (int t = T; t < T + 8 && !piles[stock].cards.empty(); ++t) moveTop(stock, t, true);
  }
  void settle() override {
    if (vars[2]) return;
    for (int t = T; t < T + 8; ++t)
      if (piles[t].cards.empty() && !piles[stock].cards.empty()) moveTop(stock, t, true);
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((4 + j) * SX, 0);
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::None, SuitRule::Any, Empty::None, Pick::None);
    auto d = shuffled(1);
    std::vector<Card> rest;
    int f = 1;
    for (Card c : d) {
      c.up = true;
      if (c.rank == 1)
        piles[f++].cards.push_back(c);
      else
        rest.push_back(c);
    }
    for (int i = 0; i < 8; ++i) put(T + i, rest, 1, true);
    put(stock, rest, (int)rest.size(), false);
    layoutW = 8 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 6 * 0.27f;
  }

 private:
  static constexpr int T = 5;
};

// ----------------------------------------------------------------------- Maze
class Maze : public Game {
 public:
  const wchar_t* name() const override { return L"Maze"; }
  const wchar_t* rules() const override {
    return L"Goal: arrange the cards, read left to right and row by row, into four runs from Ace to Queen "
           L"(one per suit), starting in the top left corner. Gaps between cards don't matter.\n\n"
           L"The Kings are removed, leaving six gaps. A card can be moved into a gap just after the card "
           L"one rank lower of its suit, or just before the card one rank higher. An Ace can follow any "
           L"Queen or go in the top left space; a Queen can come just before any Ace or go in the bottom "
           L"right space. Click a card to move it to the first gap it fits, or drag it.";
  }
  bool canPick(int p, int i) const override { return p < 54 && i == 0 && !piles[p].cards.empty(); }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i) || d >= 54 || d == s || !piles[d].cards.empty()) return false;
    const Card& c = piles[s].cards[0];
    if (d == 0 && c.rank == 1) return true;
    if (d == 53 && c.rank == 12) return true;
    if (d > 0 && d - 1 != s && !piles[d - 1].cards.empty() && next(piles[d - 1].cards[0], c)) return true;
    if (d < 53 && d + 1 != s && !piles[d + 1].cards.empty() && next(c, piles[d + 1].cards[0])) return true;
    return false;
  }
  bool click(int p, int i) override {
    if (!canPick(p, i)) return false;
    for (int d = 0; d < 54; ++d)
      if (canDrop(p, i, d)) {
        applyMove({p, i, d});
        return true;
      }
    return false;
  }
  bool won() const override { return score() == 48; }
  std::wstring info() const override { return L"Cards in sequence: " + std::to_wstring(score()) + L" of 48"; }

 protected:
  void setup() override {
    singleCardGaps = true;
    const float step = 1.06f;
    for (int k = 0; k < 54; ++k) add(mk(Kind::Tableau, (k % 9) * step, (k / 9) * 1.5f));
    kings_ = addFoundation(9 * step + 0.25f, 0);
    noPlay(piles[kings_]);
    auto d = shuffled(1);
    int at = 0;
    for (Card c : d) {
      c.up = true;
      if (c.rank == 13) {
        piles[kings_].cards.push_back(c);
        continue;
      }
      if (at % 9 == 8) ++at;
      piles[at++].cards.push_back(c);
    }
    layoutW = 10 * step + 0.25f;
    layoutH = 5 * 1.5f + CARD_H;
  }

 private:
  static bool next(const Card& lo, const Card& hi) {
    return (hi.rank == 1 && lo.rank == 12) || (hi.suit == lo.suit && hi.rank == lo.rank + 1);
  }
  int score() const {
    int s = 0;
    const Card* prev = nullptr;
    for (int k = 0; k < 54; ++k) {
      if (piles[k].cards.empty()) continue;
      const Card& c = piles[k].cards[0];
      if (prev ? next(*prev, c) : c.rank == 1) ++s;
      prev = &c;
    }
    return s;
  }
  int kings_ = 0;
};

// -------------------------------------------------------------------- Scuffle
class Scuffle : public Game {
 public:
  const wchar_t* name() const override { return L"Scuffle"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up from Ace to King, regardless of suit.\n\n"
           L"The Aces start on the foundations. Click the stock to deal one card onto each of the four "
           L"reserve piles; their top cards can only be played to the foundations. When the stock runs "
           L"out, clicking it gathers the reserve cards, shuffles them and turns them back into the stock. "
           L"There are two redeals.";
  }
  bool canDeal() const override {
    if (!piles[stock].cards.empty()) return true;
    if (vars[0] <= 0) return false;
    for (int r = 5; r < 9; ++r)
      if (!piles[r].cards.empty()) return true;
    return false;
  }
  void deal() override {
    if (!piles[stock].cards.empty()) {
      for (int r = 5; r < 9 && !piles[stock].cards.empty(); ++r) moveTop(stock, r, true);
      return;
    }
    std::vector<Card> all;
    for (int r = 5; r < 9; ++r) {
      for (auto& c : piles[r].cards) all.push_back(c);
      piles[r].cards.clear();
    }
    for (int i = (int)all.size() - 1; i > 0; --i) std::swap(all[i], all[rng.below(i + 1)]);
    for (Card c : all) {
      c.up = false;
      piles[stock].cards.push_back(c);
    }
    --vars[0];
  }
  bool canDrop(int s, int i, int d) const override {
    return piles[d].kind == Kind::Foundation && Game::canDrop(s, i, d);
  }

 protected:
  void setup() override {
    vars[0] = 2;
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(1.4f + j * SX, 0);
      piles[f].suit = SuitRule::Any;
      piles[f].pick = Pick::None;
    }
    for (int r = 0; r < 4; ++r) {
      Pile p = mk(Kind::Reserve, 1.4f + r * SX, ROW2, Fan::Down);
      p.pick = Pick::Top;
      add(p);
    }
    auto d = shuffled(1);
    std::vector<Card> rest;
    int f = 1;
    for (Card c : d) {
      if (c.rank == 1) {
        c.up = true;
        piles[f++].cards.push_back(c);
      } else {
        rest.push_back(c);
      }
    }
    put(stock, rest, (int)rest.size(), false);
    layoutW = 1.4f + 4 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 12 * 0.27f;
  }
};

// ---------------------------------------------------------------- Straight Up
class StraightUp : public Game {
 public:
  const wchar_t* name() const override { return L"Straight Up"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from 2 to Ace (Aces are high).\n\n"
           L"The 2s start on the foundations. Build the four tableau piles down in the same suit; runs can "
           L"be moved together. Gaps are filled automatically from the reserve; once it is empty, a gap can "
           L"be filled from the waste. Click the stock to turn one card; there are two redeals.";
  }
  bool canPick(int p, int i) const override {
    if (p < T || p >= T + 4) return Game::canPick(p, i);
    const auto& c = piles[p].cards;
    if (i < 0 || i >= (int)c.size()) return false;
    for (int k = i; k + 1 < (int)c.size(); ++k)
      if (!down(c[k], c[k + 1])) return false;
    return true;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    if (d < T || d >= T + 4) return Game::canDrop(s, i, d);
    const auto& dc = piles[d].cards;
    if (dc.empty()) return s == waste && piles[R].cards.empty();
    return down(dc.back(), piles[s].cards[i]);
  }
  void settle() override {
    for (int t = T; t < T + 4; ++t)
      if (piles[t].cards.empty() && !piles[R].cards.empty()) moveTop(R, t, true);
    Game::settle();
  }

 protected:
  void setup() override {
    vars[0] = 2;
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((3 + j) * SX, 0);
      piles[f].wrap = true;
      piles[f].empty = Empty::None;
      piles[f].pick = Pick::None;
    }
    Pile r = mk(Kind::Reserve, 0, ROW2);
    r.pick = Pick::Top;
    add(r);
    for (int i = 0; i < 4; ++i) addTableau((3 + i) * SX, ROW2, Build::Down, SuitRule::Same, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    std::vector<Card> rest;
    int f = 2;
    for (Card c : d) {
      if (c.rank == 2) {
        c.up = true;
        piles[f++].cards.push_back(c);
      } else {
        rest.push_back(c);
      }
    }
    put(R, rest, 13, false);
    for (int i = 0; i < 4; ++i) put(T + i, rest, 1, true);
    put(stock, rest, (int)rest.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }

 private:
  static int val(int r) { return r == 1 ? 14 : r; }
  static bool down(const Card& lo, const Card& hi) { return lo.suit == hi.suit && val(hi.rank) == val(lo.rank) - 1; }
  static constexpr int R = 6, T = 7;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch8(std::vector<GameInfo>& list) {
  list.push_back({L"Backbone", make<Backbone>});
  list.push_back({L"Camelot", make<Camelot>});
  list.push_back({L"Eliminator", make<Eliminator>});
  list.push_back({L"First Law", make<FirstLaw>});
  list.push_back({L"Hamilton", make<Hamilton>});
  list.push_back({L"King's Audience", make<KingsAudience>});
  list.push_back({L"Labyrinth", make<Labyrinth>});
  list.push_back({L"Maze", make<Maze>});
  list.push_back({L"Scuffle", make<Scuffle>});
  list.push_back({L"Straight Up", make<StraightUp>});
}

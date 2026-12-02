// Seventh batch of games (rules checked against AisleRiot's own help pages
// and rule files).
#include <algorithm>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

// Games where pairs of available cards are removed to a discard pile.
// Subclasses say which cards are available and which pairs match.
class PairGame : public Game {
 public:
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !avail(s, i)) return false;
    const Card& c = piles[s].cards[i];
    if (d == discard_) return single(c);
    if (!avail(d, (int)piles[d].cards.size() - 1)) return false;
    return pairs(c, piles[d].cards.back(), s, d);
  }
  bool canPick(int p, int i) const override { return avail(p, i); }
  void applyMove(const Move& m) override {
    if (m.dst != discard_) moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool click(int p, int i) override {
    if (!canDrop(p, i, discard_)) return false;
    applyMove({p, i, discard_});
    return true;
  }
  bool canDeal() const override { return false; }

 protected:
  virtual bool avail(int p, int i) const {
    return p < nPlay_ && i >= 0 && i == (int)piles[p].cards.size() - 1 && piles[p].cards[i].up;
  }
  virtual bool pairs(const Card& a, const Card& b, int s, int d) const = 0;
  virtual bool single(const Card&) const { return false; }
  // Fill empty play piles from the stock.
  void refill() {
    for (int k = 0; k < nPlay_; ++k)
      if (piles[k].cards.empty() && !piles[stock].cards.empty()) moveTop(stock, k, true);
  }
  void makeDiscard(float x, float y) {
    discard_ = addFoundation(x, y);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
  }
  int discard_ = 0;
  int nPlay_ = 0;  // piles 0..nPlay_-1 hold the playable cards
};

// ---------------------------------------------------------------------- Cover
class Cover : public PairGame {
 public:
  const wchar_t* name() const override { return L"Cover"; }
  const wchar_t* rules() const override {
    return L"Goal: use up the whole stock.\n\n"
           L"Remove any two cards of the same suit from the four piles by dragging one onto the other. The "
           L"gaps are filled straight away from the stock. The game is lost when the four cards showing are "
           L"all different suits.";
  }
  void settle() override { refill(); }
  bool won() const override { return piles[stock].cards.empty(); }

 protected:
  bool pairs(const Card& a, const Card& b, int, int) const override { return a.suit == b.suit; }
  void setup() override {
    nPlay_ = 4;
    for (int k = 0; k < 4; ++k) add(mk(Kind::Tableau, (1.4f + k * SX), 0));
    addStock(0, 0);
    makeDiscard(1.4f + 4 * SX + 0.3f, 0);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.4f + 5 * SX + 0.3f - 0.15f;
    layoutH = CARD_H + 0.6f;
  }
};

// -------------------------------------------------------------------- Helsinki
class Helsinki : public PairGame {
 public:
  const wchar_t* name() const override { return L"Helsinki"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"Remove pairs of cards that add up to 13 by dragging one onto the other (Ace = 1, Jack = 11, "
           L"Queen = 12). Kings are removed alone with a click. Gaps are filled straight away from the "
           L"stock.";
  }
  void settle() override { refill(); }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  bool pairs(const Card& a, const Card& b, int, int) const override { return a.rank + b.rank == 13; }
  bool single(const Card& c) const override { return c.rank == 13; }
  void setup() override {
    nPlay_ = 10;
    for (int k = 0; k < 10; ++k) add(mk(Kind::Tableau, 1.4f + (k % 5) * SX, (k / 5) * 1.6f));
    addStock(0, 0);
    makeDiscard(1.4f + 5 * SX + 0.3f, 0);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.4f + 6 * SX + 0.3f - 0.15f;
    layoutH = 1.6f + CARD_H;
  }
};

// ------------------------------------------------------------------- Jamestown
class Jamestown : public PairGame {
 public:
  const wchar_t* name() const override { return L"Jamestown"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"Remove two cards of the same rank from the 3×3 grid by dragging one onto the other. Gaps "
           L"are filled straight away from the stock.";
  }
  void settle() override { refill(); }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  bool pairs(const Card& a, const Card& b, int, int) const override { return a.rank == b.rank; }
  void setup() override {
    nPlay_ = 9;
    for (int k = 0; k < 9; ++k) add(mk(Kind::Tableau, 1.4f + (k % 3) * SX, (k / 3) * 1.55f));
    addStock(0, 0);
    makeDiscard(1.4f + 3 * SX + 0.3f, 0);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.4f + 4 * SX + 0.3f - 0.15f;
    layoutH = 2 * 1.55f + CARD_H;
  }
};

// ----------------------------------------------------------------- Gay Gordons
class GayGordons : public PairGame {
 public:
  const wchar_t* name() const override { return L"Gay Gordons"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"Remove pairs of top cards by dragging one onto the other: two cards that add up to eleven "
           L"(Ace = 1), a King with a Queen, or two Jacks. The top card of the two-card reserve can be "
           L"used too. Empty piles are not refilled.";
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  bool pairs(const Card& a, const Card& b, int, int) const override {
    if (a.rank <= 10 && b.rank <= 10) return a.rank + b.rank == 11;
    if (a.rank == 11 || b.rank == 11) return a.rank == b.rank;
    return a.rank + b.rank == 25;  // King and Queen
  }
  void setup() override {
    nPlay_ = 11;
    for (int k = 0; k < 10; ++k) add(mk(Kind::Tableau, 1.4f + k * SX, 0, Fan::Down));
    Pile r = mk(Kind::Reserve, 0, 0);
    add(r);
    makeDiscard(0, 1.9f);
    auto d = shuffled(1);
    for (int k = 0; k < 10; ++k) put(k, d, 5, true);
    put(10, d, 2, true);
    layoutW = 1.4f + 10 * SX - 0.15f;
    layoutH = CARD_H + 4 * 0.27f + 1.9f;
  }
};

// -------------------------------------------------------------------- Quatorze
class Quatorze : public PairGame {
 public:
  const wchar_t* name() const override { return L"Quatorze"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"Remove two cards in the same row or column whose ranks add up to 14 by dragging one onto the "
           L"other (Ace = 1, Jack = 11, Queen = 12, King = 13). Gaps are filled from the stock. Once the "
           L"stock is empty, the cards close up instead: each one slides left, wrapping to the end of the "
           L"row above, so all the gaps end up at the bottom.";
  }
  void settle() override {
    refill();
    if (!piles[stock].cards.empty()) return;
    std::vector<Card> all;
    for (int k = 0; k < 25; ++k) {
      for (auto& c : piles[k].cards) all.push_back(c);
      piles[k].cards.clear();
    }
    for (size_t k = 0; k < all.size(); ++k) piles[k].cards.push_back(all[k]);
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  bool pairs(const Card& a, const Card& b, int s, int d) const override {
    return a.rank + b.rank == 14 && (s / 5 == d / 5 || s % 5 == d % 5);
  }
  void setup() override {
    nPlay_ = 25;
    for (int k = 0; k < 25; ++k) add(mk(Kind::Tableau, 1.4f + (k % 5) * SX, (k / 5) * 1.5f));
    addStock(0, 0);
    makeDiscard(0, 1.75f);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.4f + 5 * SX - 0.15f;
    layoutH = 4 * 1.5f + CARD_H;
  }
};

// -------------------------------------------------------------------- Fortunes
class Fortunes : public Game {
 public:
  const wchar_t* name() const override { return L"Fortunes"; }
  const wchar_t* rules() const override {
    return L"Goal: finish with only the four Aces left, one in each pile.\n\n"
           L"Click the stock to deal one card onto each of the four piles. When two top cards are the same "
           L"suit, click the lower one to discard it (Aces are high). Any group of cards from the top of a "
           L"pile can be moved into an empty pile.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 4 && !piles[stock].cards.empty(); ++i) moveTop(stock, i, true);
  }
  bool canDrop(int s, int i, int d) const override {
    if (d != discard_) return Game::canDrop(s, i, d);
    if (s >= 4 || i != (int)piles[s].cards.size() - 1) return false;
    const Card& c = piles[s].cards[i];
    for (int q = 0; q < 4; ++q) {
      if (q == s || piles[q].cards.empty()) continue;
      const Card& t = piles[q].cards.back();
      if (t.suit == c.suit && val(t.rank) > val(c.rank)) return true;
    }
    return false;
  }
  bool click(int p, int i) override {
    if (p >= 4 || !canDrop(p, i, discard_)) return false;
    applyMove({p, i, discard_});
    return true;
  }
  bool won() const override {
    if (!piles[stock].cards.empty()) return false;
    for (int i = 0; i < 4; ++i)
      if (piles[i].cards.size() != 1) return false;
    return true;
  }

 protected:
  void setup() override {
    for (int i = 0; i < 4; ++i) addTableau(i * SX, 0, Build::None, SuitRule::Any, Empty::Any, Pick::AnyUp);
    addStock(4 * SX + 0.4f, 0);
    discard_ = addFoundation(4 * SX + 0.4f, ROW2);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
    auto d = shuffled(1);
    put(stock, d, 52, false);
    deal();
    layoutW = 4 * SX + 1.4f;
    layoutH = CARD_H + 12 * 0.27f;
  }

 private:
  static int val(int r) { return r == 1 ? 14 : r; }
  int discard_ = 0;
};

// ---------------------------------------------------------------------- Odessa
class Odessa : public Game {
 public:
  const wchar_t* name() const override { return L"Odessa"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the tableau down in the same suit. Any face-up card can be moved together with all the "
           L"cards on top of it, as long as it goes onto the next higher card of its suit. Only a King (or a "
           L"group with a King at the bottom) can fill an empty pile.";
  }

 protected:
  void setup() override {
    for (int j = 0; j < 4; ++j) addFoundation(0, j * 1.6f);
    for (int i = 0; i < 7; ++i)
      addTableau(1.45f + i * SX, 0, Build::Down, SuitRule::Same, Empty::King, Pick::AnyUp);
    auto d = shuffled(1);
    for (int row = 0; row < 8; ++row)
      for (int i = 0; i < 7; ++i)
        if (row < 6 || (i >= 1 && i <= 5)) put(4 + i, d, 1, row >= 3);
    layoutW = 1.45f + 7 * SX - 0.15f;
    layoutH = 3 * 1.6f + CARD_H + 0.8f;
  }
};

// ------------------------------------------------------------------------ Peek
class Peek : public Game {
 public:
  const wchar_t* name() const override { return L"Peek"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards onto the four foundation rows.\n\n"
           L"An open version of Osmosis. Each row holds one suit, in any order. The first row starts with "
           L"a dealt card and takes any card of that suit. Each lower row starts with a card of the same "
           L"rank as the first row's starting card, and can only take a card whose rank is already in the "
           L"row above it. Play from the tops of the four face-up reserves and from the waste. Click the "
           L"stock to turn one card; you can go through the stock three times.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d < F || d >= F + 4) return false;
    if (s == d || i != (int)piles[s].cards.size() - 1) return false;
    const Card& c = piles[s].cards[i];
    const auto& row = piles[d].cards;
    if (d == F) return !row.empty() && row[0].suit == c.suit;
    if (row.empty()) return c.rank == base();
    if (row[0].suit != c.suit) return false;
    for (const Card& x : piles[d - 1].cards)
      if (x.rank == c.rank) return true;
    return false;
  }

 protected:
  void setup() override {
    vars[0] = 2;
    for (int k = 0; k < 4; ++k) {
      Pile r = mk(Kind::Reserve, 0, k * 1.6f, Fan::Right);
      r.pick = Pick::Top;
      add(r);
    }
    for (int k = 0; k < 4; ++k) {
      Pile f = mk(Kind::Foundation, 2.2f, k * 1.6f, Fan::Right);
      f.empty = Empty::Base;
      add(f);
    }
    addStock(7.3f, 0);
    addWaste(7.3f, 1.6f);
    auto d = shuffled(1);
    for (int k = 0; k < 4; ++k) put(k, d, 4, true);
    put(F, d, 1, true);
    vars[1] = piles[F].cards[0].rank;
    put(stock, d, (int)d.size(), false);
    layoutW = 8.3f;
    layoutH = 3 * 1.6f + CARD_H;
  }

 private:
  static constexpr int F = 4;
};

// -------------------------------------------------------------------- Saratoga
class Saratoga : public Game {
 public:
  const wchar_t* name() const override { return L"Saratoga"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Klondike with every card dealt face up. Build the tableau down in alternating colors; runs "
           L"can be moved together and only a King (or a run starting with one) can fill an empty pile. "
           L"Cards can be moved back off the foundations. Click the stock to turn one card; you can go "
           L"through the stock three times.";
  }

 protected:
  void setup() override {
    vars[0] = 2;
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation((3 + j) * SX, 0);
    for (int i = 0; i < 7; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::King, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) put(6 + i, d, i + 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 18 * 0.27f;
  }
};

// ----------------------------------------------------------------------- Zebra
class Zebra : public Game {
 public:
  const wchar_t* name() const override { return L"Zebra"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: build all eight foundations up to King.\n\n"
           L"The Aces start on the foundations, which are built up in alternating colors. Build the "
           L"tableau down in alternating colors; only the top card of each pile can be moved. Gaps are "
           L"filled straight away from the waste, or from the stock if the waste is empty. Click the stock "
           L"to turn one card; there is one redeal.";
  }
  void settle() override {
    for (int t = T; t < T + 8; ++t) {
      if (!piles[t].cards.empty()) continue;
      if (!piles[waste].cards.empty())
        moveTop(waste, t, true);
      else if (!piles[stock].cards.empty())
        moveTop(stock, t, true);
    }
  }

 protected:
  void setup() override {
    vars[0] = 1;
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 8; ++j) {
      int f = addFoundation(2.45f + j * 1.04f, 0);
      piles[f].suit = SuitRule::Alt;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::None, Pick::Top);
    auto d = shuffled(2);
    std::vector<Card> rest;
    int f = 2;
    for (Card c : d) {
      if (c.rank == 1) {
        c.up = true;
        piles[f++].cards.push_back(c);
      } else {
        rest.push_back(c);
      }
    }
    for (int i = 0; i < 8; ++i) put(T + i, rest, 1, true);
    put(stock, rest, (int)rest.size(), false);
    layoutW = 2.45f + 7 * 1.04f + 1;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }

 private:
  static constexpr int T = 10;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch7(std::vector<GameInfo>& list) {
  list.push_back({L"Cover", make<Cover>});
  list.push_back({L"Fortunes", make<Fortunes>});
  list.push_back({L"Gay Gordons", make<GayGordons>});
  list.push_back({L"Helsinki", make<Helsinki>});
  list.push_back({L"Jamestown", make<Jamestown>});
  list.push_back({L"Odessa", make<Odessa>});
  list.push_back({L"Peek", make<Peek>});
  list.push_back({L"Quatorze", make<Quatorze>});
  list.push_back({L"Saratoga", make<Saratoga>});
  list.push_back({L"Zebra", make<Zebra>});
}

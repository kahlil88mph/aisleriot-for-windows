// Fourth batch of games.
#include <algorithm>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

// ------------------------------------------------- Klondike-style variants
// Stock and waste top left, foundations top right, tableau below.
class KlondikeVariant : public Game {
 protected:
  // Lays out the table; returns the index of the first tableau pile.
  int table(int decks, int cols, float fstep = SX) {
    addStock(0, 0);
    addWaste(SX, 0, draw > 1 ? Fan::Right : Fan::None, draw > 1 ? 3 : 0);
    int nf = 4 * decks;
    float fx = std::max(2 * SX + (draw > 1 ? 0.5f : 0.f), cols * SX - 0.15f - ((nf - 1) * fstep + 1));
    for (int j = 0; j < nf; ++j) addFoundation(fx + j * fstep, 0);
    int t = (int)piles.size();
    for (int i = 0; i < cols; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::King, Pick::Sequence);
    layoutW = std::max(cols * SX - 0.15f, fx + (nf - 1) * fstep + 1);
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
    return t;
  }
};

class Athena : public KlondikeVariant {
 public:
  const wchar_t* name() const override { return L"Athena"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Like Klondike, but the tableau is dealt alternately face down and face up. Build down in "
           L"alternating colors; runs can be moved together and only a King can fill an empty pile. Click "
           L"the stock to turn one card, as often as you like.";
  }

 protected:
  void setup() override {
    vars[0] = -1;
    int t = table(1, 7);
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i)
      for (int k = 0; k < 4; ++k) put(t + i, d, 1, k % 2 == 1);
    put(stock, d, (int)d.size(), false);
  }
};

class AuntMary : public KlondikeVariant {
 public:
  const wchar_t* name() const override { return L"Aunt Mary"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Six piles of six cards; the first pile has no face-down cards, the last has five. Build down in "
           L"alternating colors; runs can be moved together and only a King can fill an empty pile. Click "
           L"the stock to turn one card; there is only one pass through the stock.";
  }

 protected:
  void setup() override {
    int t = table(1, 6);
    auto d = shuffled(1);
    for (int i = 0; i < 6; ++i) {
      put(t + i, d, i, false);
      put(t + i, d, 6 - i, true);
    }
    put(stock, d, (int)d.size(), false);
  }
};

class Jumbo : public KlondikeVariant {
 public:
  const wchar_t* name() const override { return L"Jumbo"; }
  const wchar_t* rules() const override {
    return L"Klondike with two decks. Goal: build all eight foundations up by suit from Ace to King.\n\n"
           L"Nine piles are dealt as in Klondike. Build down in alternating colors; runs can be moved "
           L"together and only a King can fill an empty pile. Click the stock to turn one card; you can "
           L"go through the stock twice.";
  }

 protected:
  void setup() override {
    vars[0] = 1;
    int t = table(2, 9, 1.04f);
    auto d = shuffled(2);
    for (int i = 0; i < 9; ++i) {
      put(t + i, d, i, false);
      put(t + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
  }
};

// ---------------------------------------------------------------------- Giant
class Giant : public Game {
 public:
  const wchar_t* name() const override { return L"Giant"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: build all eight foundations up by suit from Ace to King.\n\n"
           L"Build the tableau down in alternating colors. Runs can be moved together, any card can fill "
           L"an empty pile, and cards can be moved back off the foundations. Click the stock to deal one "
           L"card onto each pile.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 8 && !piles[stock].cards.empty(); ++i) moveTop(stock, 9 + i, true);
  }

 protected:
  void setup() override {
    for (int j = 0; j < 8; ++j) addFoundation(j * SX, 0);
    addStock(8 * SX + 0.35f, 0);
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
    auto d = shuffled(2);
    for (int i = 0; i < 8; ++i) put(9 + i, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 8 * SX + 1.35f;
    layoutH = ROW2 + CARD_H + 20 * 0.27f;
  }
};

// ---------------------------------------------------------- Will o' the Wisp
class WillOTheWisp : public Game {
 public:
  const wchar_t* name() const override { return L"Will o' the Wisp"; }
  const wchar_t* rules() const override {
    return L"Goal: assemble four runs from King down to Ace, each in a single suit.\n\n"
           L"Seven piles of three cards are dealt, the top one face up. Build down regardless of suit, but "
           L"only runs of a single suit can be moved together. Any card or run can fill an empty pile. "
           L"Completed runs are removed automatically. Click the stock to deal one card onto every pile.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 7 && !piles[stock].cards.empty(); ++i) moveTop(stock, 5 + i, true);
  }
  void settle() override {
    Game::settle();
    removeRuns();
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((3 + j) * SX, 0);
      piles[f].build = Build::None;
      piles[f].empty = Empty::None;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 7; ++i) {
      int t = addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Sequence);
      piles[t].seqSuit = (int)SuitRule::Same;
    }
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) {
      put(5 + i, d, 2, false);
      put(5 + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 18 * 0.27f;
  }
};

// --------------------------------------------------------------------- Isabel
class Isabel : public Game {
 public:
  const wchar_t* name() const override { return L"Isabel"; }
  const wchar_t* rules() const override {
    return L"Goal: discard the whole deck.\n\n"
           L"Thirteen piles of four cards are dealt with the top card face up. Remove two top cards of the "
           L"same rank by dragging one onto the other. The card underneath is then turned up.";
  }
  bool canPick(int p, int i) const override {
    return p < 13 && i >= 0 && i == (int)piles[p].cards.size() - 1 && piles[p].cards[i].up;
  }
  bool canDrop(int s, int i, int d) const override {
    return canPick(s, i) && d < 13 && d != s && !piles[d].cards.empty() &&
           piles[d].cards.back().rank == piles[s].cards[i].rank;
  }
  void applyMove(const Move& m) override {
    moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  void setup() override {
    for (int i = 0; i < 13; ++i) {
      Pile p = mk(Kind::Tableau, (i < 7 ? i : i - 7) * SX, i < 7 ? 0 : 2.05f, Fan::Down);
      p.slotVisible = false;
      add(p);
    }
    discard_ = addFoundation(7 * SX + 0.3f, 0);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
    auto d = shuffled(1);
    for (int i = 0; i < 13; ++i) {
      put(i, d, 3, false);
      put(i, d, 1, true);
    }
    layoutW = 8 * SX + 0.15f;
    layoutH = 2.05f + CARD_H + 3 * 0.11f + 0.2f;
  }

 private:
  int discard_ = 0;
};

// ------------------------------------------------------------------ Block Ten
class BlockTen : public Game {
 public:
  const wchar_t* name() const override { return L"Block Ten"; }
  const wchar_t* rules() const override {
    return L"Goal: discard the whole deck.\n\n"
           L"Remove two cards from the grid by dragging one onto the other when their ranks add up to ten "
           L"(Ace counts one), or when they are a pair of tens, Jacks, Queens or Kings. The gaps are refilled "
           L"from the stock.";
  }
  bool canPick(int p, int i) const override { return p < 9 && i == 0 && !piles[p].cards.empty(); }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i) || d >= 9 || d == s || piles[d].cards.empty()) return false;
    int a = piles[s].cards[0].rank, b = piles[d].cards[0].rank;
    return a + b == 10 || (a == b && a >= 10);
  }
  void applyMove(const Move& m) override {
    moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool canDeal() const override { return false; }
  void settle() override {
    for (int k = 0; k < 9; ++k)
      if (piles[k].cards.empty() && !piles[stock].cards.empty()) moveTop(stock, k, true);
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  void setup() override {
    for (int k = 0; k < 9; ++k) add(mk(Kind::Tableau, (k % 3) * SX, (k / 3) * 1.55f));
    addStock(3 * SX + 0.4f, 0);
    discard_ = addFoundation(3 * SX + 0.4f, ROW2);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 4 * SX + 0.4f;
    layoutH = 2 * 1.55f + CARD_H;
  }

 private:
  int discard_ = 0;
};

// ------------------------------------------------------------------- Elevator
class Elevator : public Game {
 public:
  const wchar_t* name() const override { return L"Elevator"; }
  const wchar_t* rules() const override {
    return L"Goal: clear the pyramid onto the waste pile.\n\n"
           L"Only the bottom row starts face up; a card is turned up once nothing overlaps it. Click (or "
           L"drag) an exposed card to play it on the waste if it is one rank higher or lower, regardless of "
           L"suit; a King and an Ace are next to each other. When you are stuck, click the stock to turn a "
           L"new card. There is only one pass through the stock.";
  }
  bool canPick(int p, int i) const override { return p < 28 && !piles[p].cards.empty() && i == 0 && !covered(p); }
  bool canDrop(int s, int i, int d) const override {
    if (d != waste || !canPick(s, i) || piles[waste].cards.empty()) return false;
    int diff = std::abs(piles[waste].cards.back().rank - piles[s].cards[i].rank);
    return diff == 1 || diff == 12;
  }
  bool click(int p, int i) override {
    if (!canDrop(p, i, waste)) return false;
    applyMove({p, i, waste});
    return true;
  }
  void settle() override {
    for (int k = 0; k < 28; ++k)
      if (!piles[k].cards.empty() && !covered(k)) piles[k].cards.back().up = true;
  }
  bool won() const override {
    for (int k = 0; k < 28; ++k)
      if (!piles[k].cards.empty()) return false;
    return true;
  }

 protected:
  void setup() override {
    for (int r = 0; r < 7; ++r)
      for (int c = 0; c <= r; ++c) {
        Pile p = mk(Kind::Tableau, (6 - r) * SX / 2 + c * SX, r * 0.55f);
        p.slotVisible = false;
        add(p);
      }
    addStock(2 * SX, 5.15f);
    addWaste(3.5f * SX, 5.15f);
    piles[waste].pick = Pick::None;
    auto d = shuffled(1);
    for (int k = 0; k < 28; ++k) put(k, d, 1, k >= 21);
    put(stock, d, (int)d.size(), false);
    Game::deal();
    layoutW = 7 * SX - 0.15f;
    layoutH = 5.15f + CARD_H;
  }

 private:
  bool covered(int k) const {
    int r = 0;
    while ((r + 1) * (r + 2) / 2 <= k) ++r;
    if (r == 6) return false;
    int child = (r + 1) * (r + 2) / 2 + (k - r * (r + 1) / 2);
    return !piles[child].cards.empty() || !piles[child + 1].cards.empty();
  }
};

// ------------------------------------------------------------------- Neighbor
class Neighbor : public Game {
 public:
  const wchar_t* name() const override { return L"Neighbor"; }
  const wchar_t* rules() const override {
    return L"Goal: discard the whole deck.\n\n"
           L"Remove two neighboring cards (across, up and down, or diagonally) whose ranks add up to 13 by "
           L"dragging one onto the other (Jack = 11, Queen = 12). Kings are removed alone with a click. "
           L"Then click the stock to close up the gaps: the remaining cards slide up in order and new cards "
           L"fill the end.";
  }
  bool canPick(int p, int i) const override { return p < 25 && !piles[p].cards.empty() && i == 0; }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i)) return false;
    int a = piles[s].cards[0].rank;
    if (d == discard_) return a == 13;
    if (d >= 25 || d == s || piles[d].cards.empty()) return false;
    int dr = std::abs(s / 5 - d / 5), dc = std::abs(s % 5 - d % 5);
    return std::max(dr, dc) == 1 && a + piles[d].cards[0].rank == 13;
  }
  void applyMove(const Move& m) override {
    if (m.dst != discard_) moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool click(int p, int i) override {
    if (!canDrop(p, i, discard_)) return false;
    applyMove({p, i, discard_});
    return true;
  }
  bool canDeal() const override {
    bool gap = false;
    for (int k = 0; k < 25; ++k) {
      if (piles[k].cards.empty())
        gap = true;
      else if (gap)
        return true;
    }
    return gap && !piles[stock].cards.empty();
  }
  void deal() override {
    std::vector<Card> left;
    for (int k = 0; k < 25; ++k) {
      for (auto& c : piles[k].cards) left.push_back(c);
      piles[k].cards.clear();
    }
    for (int k = 0; k < 25; ++k) {
      if (k < (int)left.size())
        piles[k].cards.push_back(left[k]);
      else if (!piles[stock].cards.empty())
        moveTop(stock, k, true);
    }
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  void setup() override {
    for (int r = 0; r < 5; ++r)
      for (int c = 0; c < 5; ++c) add(mk(Kind::Tableau, c * SX, r * 1.5f));
    addStock(5 * SX + 0.4f, 0);
    discard_ = addFoundation(5 * SX + 0.4f, ROW2);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
    auto d = shuffled(1);
    for (int k = 0; k < 25; ++k) put(k, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 6 * SX + 0.4f;
    layoutH = 4 * 1.5f + CARD_H;
  }

 private:
  int discard_ = 0;
};

// -------------------------------------------------------------------- Pile On
class PileOn : public Game {
 public:
  const wchar_t* name() const override { return L"Pile On"; }
  const wchar_t* rules() const override {
    return L"Goal: sort the cards into thirteen piles of four cards of the same rank.\n\n"
           L"A card can be moved onto a card of the same rank, or into an empty pile, as long as no pile "
           L"ends up with more than four cards. Cards of the same rank on top of a pile can be moved "
           L"together.";
  }
  bool canPick(int p, int i) const override {
    const auto& c = piles[p].cards;
    if (p >= 15 || i < 0 || i >= (int)c.size()) return false;
    for (int k = i + 1; k < (int)c.size(); ++k)
      if (c[k].rank != c[i].rank) return false;
    return true;
  }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i) || d >= 15 || d == s) return false;
    const auto& dc = piles[d].cards;
    int n = (int)piles[s].cards.size() - i;
    if ((int)dc.size() + n > 4) return false;
    return dc.empty() || dc.back().rank == piles[s].cards[i].rank;
  }
  bool won() const override {
    for (int p = 0; p < 15; ++p) {
      const auto& c = piles[p].cards;
      if (c.empty()) continue;
      if (c.size() != 4) return false;
      for (auto& x : c)
        if (x.rank != c[0].rank) return false;
    }
    return true;
  }

 protected:
  void setup() override {
    for (int p = 0; p < 15; ++p) add(mk(Kind::Tableau, (p % 5) * 2.0f, (p / 5) * 1.6f, Fan::Right));
    auto d = shuffled(1);
    for (int p = 0; p < 13; ++p) put(p, d, 4, true);
    layoutW = 4 * 2.0f + 1.72f;
    layoutH = 2 * 1.6f + CARD_H;
  }
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch4(std::vector<GameInfo>& list) {
  list.push_back({L"Athena", make<Athena>});
  list.push_back({L"Aunt Mary", make<AuntMary>});
  list.push_back({L"Block Ten", make<BlockTen>});
  list.push_back({L"Elevator", make<Elevator>});
  list.push_back({L"Giant", make<Giant>});
  list.push_back({L"Isabel", make<Isabel>});
  list.push_back({L"Jumbo", make<Jumbo>});
  list.push_back({L"Neighbor", make<Neighbor>});
  list.push_back({L"Pile On", make<PileOn>});
  list.push_back({L"Will o' the Wisp", make<WillOTheWisp>});
}

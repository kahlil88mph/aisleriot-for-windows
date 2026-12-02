// Ninth batch of games (rules checked against AisleRiot's own help pages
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

bool wrapNext(int lo, int hi) { return hi == lo % 13 + 1; }  // hi follows lo going up, King to Ace

// ---------------------------------------------------------------------- Plait
class Plait : public Game {
 public:
  const wchar_t* name() const override { return L"Plait"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: move all the cards to the eight foundations.\n\n"
           L"Every foundation starts with the rank of the card dealt to the first one, and is built in "
           L"suit, wrapping between King and Ace, up to thirteen cards. The first card you add sets the "
           L"direction for all foundations: up or down. Cards can be played from the top of the plait in "
           L"the middle, the four corner spaces (refilled from the plait), the eight free spaces at the "
           L"sides and the waste. Each free space holds one card and cannot be filled from the plait. "
           L"Click the stock to turn one card; there are two redeals.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    const Pile& dp = piles[d];
    const Card& c = piles[s].cards[i];
    if (dp.kind == Kind::Cell) return dp.cards.empty() && !(s == PLAIT && d >= FREE && d < FREE + 8);
    if (dp.kind != Kind::Foundation) return false;
    if (dp.cards.size() >= 13) return false;
    if (dp.cards.empty()) return c.rank == base();
    const Card& t = dp.cards.back();
    if (t.suit != c.suit) return false;
    bool up = wrapNext(t.rank, c.rank), dn = wrapNext(c.rank, t.rank);
    return vars[2] == 0 ? (up || dn) : (vars[2] > 0 ? up : dn);
  }
  void applyMove(const Move& m) override {
    if (piles[m.dst].kind == Kind::Foundation && vars[2] == 0 && !piles[m.dst].cards.empty())
      vars[2] = wrapNext(piles[m.dst].cards.back().rank, piles[m.src].cards[m.idx].rank) ? 1 : -1;
    Game::applyMove(m);
  }
  void settle() override {
    for (int e = 0; e < 4; ++e)
      if (piles[e].cards.empty() && !piles[PLAIT].cards.empty()) moveTop(PLAIT, e, true);
  }
  std::wstring info() const override {
    return std::wstring(vars[2] == 0 ? L"Direction: not chosen" : vars[2] > 0 ? L"Building up" : L"Building down") +
           L"    " + Game::info();
  }

 protected:
  void setup() override {
    vars[0] = 2;
    int corners[4][2] = {{1, 0}, {3, 0}, {1, 3}, {3, 3}};
    for (auto& c : corners) addCell(c[0] * SX, c[1] * 1.6f);
    Pile plait = mk(Kind::Reserve, 2 * SX, 0, Fan::Down);
    plait.pick = Pick::Top;
    plait.flip = false;
    add(plait);
    for (int k = 0; k < 8; ++k) {
      float x = (k < 4 ? (k % 2) : 3 + (k % 2)) * SX;
      addCell(x, (1 + (k / 2) % 2) * 1.6f);
    }
    for (int j = 0; j < 8; ++j) {
      int f = addFoundation(5 * SX + 0.4f + (j % 2) * SX, (j / 2) * 1.6f);
      piles[f].empty = Empty::Base;
      piles[f].pick = Pick::None;
    }
    addStock(0, 0);
    addWaste(0, 3 * 1.6f);
    auto d = shuffled(2);
    for (int e = 0; e < 4; ++e) put(e, d, 1, true);
    put(PLAIT, d, 20, true);
    put(13, d, 1, true);
    vars[1] = piles[13].cards[0].rank;
    for (int k = 0; k < 8; ++k) put(FREE + k, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX + 0.4f - 0.15f;
    layoutH = 3 * 1.6f + CARD_H;
  }

 private:
  static constexpr int PLAIT = 4, FREE = 5;
};

// ---------------------------------------------------------------------- Poker
class Poker : public Game {
 public:
  const wchar_t* name() const override { return L"Poker"; }
  const wchar_t* rules() const override {
    return L"Goal: score at least 75 points with the twelve poker hands on the grid: five rows, five "
           L"columns and the two diagonals.\n\n"
           L"Click the stock to turn a card, then drag it (or click it) onto any empty space; it cannot be "
           L"moved again. Hands score: straight flush 30, four of a kind 16, straight 12, full house 10, "
           L"three of a kind 6, flush 5, two pair 3, one pair 1.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty() && piles[waste].cards.empty() && filled() < 25; }
  bool canPick(int p, int i) const override { return p == waste && i >= 0 && i == (int)piles[p].cards.size() - 1; }
  bool canDrop(int s, int i, int d) const override { return canPick(s, i) && d < 25 && piles[d].cards.empty(); }
  bool click(int p, int i) override {
    if (!canPick(p, i)) return false;
    for (int d = 0; d < 25; ++d)
      if (canDrop(p, i, d)) {
        applyMove({p, i, d});
        return true;
      }
    return false;
  }
  bool won() const override { return filled() == 25 && score() >= 75; }
  std::wstring info() const override { return L"Score: " + std::to_wstring(score()) + L"  (75 to win)"; }

 protected:
  void setup() override {
    for (int k = 0; k < 25; ++k) {
      Pile p = mk(Kind::Tableau, 1.5f + (k % 5) * SX, (k / 5) * 1.5f);
      noPlay(p);
      add(p);
    }
    addStock(0, 0);
    addWaste(0, 1.6f);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.5f + 5 * SX - 0.15f;
    layoutH = 4 * 1.5f + CARD_H;
  }

 private:
  int filled() const {
    int n = 0;
    for (int k = 0; k < 25; ++k) n += !piles[k].cards.empty();
    return n;
  }
  int hand(const int idx[5]) const {
    int count[15] = {}, suits[4] = {};
    for (int k = 0; k < 5; ++k) {
      if (piles[idx[k]].cards.empty()) return 0;
      const Card& c = piles[idx[k]].cards[0];
      ++count[c.rank];
      ++suits[c.suit];
    }
    bool flush = *std::max_element(suits, suits + 4) == 5;
    count[14] = count[1];  // Ace high
    bool straight = false;
    for (int lo = 1; lo <= 10 && !straight; ++lo) {
      bool run = true;
      for (int r = lo; r < lo + 5; ++r) run = run && count[r] == 1;
      straight = run;
    }
    int pairs = 0, three = 0, four = 0;
    for (int r = 1; r <= 13; ++r) {
      pairs += count[r] == 2;
      three += count[r] == 3;
      four += count[r] == 4;
    }
    if (straight && flush) return 30;
    if (four) return 16;
    if (straight) return 12;
    if (three && pairs) return 10;
    if (three) return 6;
    if (flush) return 5;
    if (pairs == 2) return 3;
    if (pairs == 1) return 1;
    return 0;
  }
  int score() const {
    int s = 0, line[5];
    for (int r = 0; r < 5; ++r) {
      for (int c = 0; c < 5; ++c) line[c] = r * 5 + c;
      s += hand(line);
    }
    for (int c = 0; c < 5; ++c) {
      for (int r = 0; r < 5; ++r) line[r] = r * 5 + c;
      s += hand(line);
    }
    for (int k = 0; k < 5; ++k) line[k] = k * 6;
    s += hand(line);
    for (int k = 0; k < 5; ++k) line[k] = k * 4 + 4;
    s += hand(line);
    return s;
  }
};

// ---------------------------------------------------------- Spider Three Decks
class SpiderThreeDecks : public Game {
 public:
  const wchar_t* name() const override { return L"Spider Three Decks"; }
  const wchar_t* rules() const override {
    return L"Played with three decks. Goal: assemble twelve runs from King down to Ace, each in a single "
           L"suit.\n\n"
           L"Build the twelve piles down regardless of suit, but only runs of a single suit can be moved "
           L"together. Any card or run can fill an empty pile. Completed runs are removed automatically. "
           L"Click the stock to deal one card onto every pile; empty piles are allowed when you deal.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int t = T; t < T + 12 && !piles[stock].cards.empty(); ++t) moveTop(stock, t, true);
  }
  void settle() override {
    Game::settle();
    removeRuns();
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 12; ++j) {
      int f = addFoundation(1.35f + j * 1.03f, 0);
      noPlay(piles[f]);
    }
    for (int i = 0; i < 12; ++i) {
      int t = addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Sequence);
      piles[t].seqSuit = (int)SuitRule::Same;
    }
    auto d = shuffled(3);
    for (int i = 0; i < 12; ++i) {
      put(T + i, d, i < 6 ? 4 : 3, false);
      put(T + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 12 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 20 * 0.27f;
  }

 private:
  static constexpr int T = 13;
};

// -------------------------------------------------------------------- Terrace
class Terrace : public Game {
 public:
  const wchar_t* name() const override { return L"Terrace"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: move all the cards to the eight foundations.\n\n"
           L"First pick the base card: drag one of the four tableau cards to a foundation. Every foundation "
           L"starts with that rank and is built up in alternating colors, wrapping from King to Ace. The "
           L"rest of the tableau is then dealt.\n\n"
           L"Build the tableau down in alternating colors, wrapping from Ace to King, one card at a time. "
           L"An empty tableau pile can only be filled from the waste. The top card of the reserve can only "
           L"go to a foundation. Click the stock to turn one card; there is no redeal. While a tableau pile "
           L"is empty you can only turn one card until it has been filled.";
  }
  bool canDeal() const override {
    if (base() == 0 || piles[stock].cards.empty()) return false;
    return !(emptyTab() && vars[4]);
  }
  void deal() override {
    moveTop(stock, waste, true);
    if (emptyTab()) vars[4] = 1;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    const Pile& dp = piles[d];
    if (base() == 0) return dp.kind == Kind::Foundation && dp.cards.empty() && piles[s].kind == Kind::Tableau;
    if (s == RES && dp.kind != Kind::Foundation) return false;
    if (dp.kind == Kind::Tableau && dp.cards.empty()) return s == waste;
    return Game::canDrop(s, i, d);
  }
  void applyMove(const Move& m) override {
    if (base() == 0) vars[1] = piles[m.src].cards[m.idx].rank;
    if (m.src == waste) vars[4] = 0;
    Game::applyMove(m);
  }
  void settle() override {
    if (base() != 0 && !vars[3]) {
      for (int t = T; t < T + 9; ++t)
        if (piles[t].cards.empty()) moveTop(stock, t, true);
      vars[3] = 1;
    }
    if (!emptyTab()) vars[4] = 0;
  }
  std::wstring info() const override { return base() ? Game::info() : L"Choose a base card for the foundations"; }

 protected:
  void setup() override {
    Pile r = mk(Kind::Reserve, 0, 0, Fan::Right);
    r.pick = Pick::Top;
    add(r);
    addStock(4.0f, 0);
    addWaste(4.0f + SX, 0);
    for (int j = 0; j < 8; ++j) {
      int f = addFoundation(j * SX + 0.6f, ROW2);
      piles[f].empty = Empty::Base;
      piles[f].suit = SuitRule::Alt;
      piles[f].wrap = true;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 9; ++i) {
      int t = addTableau(i * SX, 2 * ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Top);
      piles[t].wrap = true;
    }
    auto d = shuffled(2);
    put(RES, d, 11, true);
    for (int i = 0; i < 4; ++i) put(T + i, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 9 * SX - 0.15f;
    layoutH = 2 * ROW2 + CARD_H + 12 * 0.27f;
  }

 private:
  bool emptyTab() const {
    for (int t = T; t < T + 9; ++t)
      if (piles[t].cards.empty()) return true;
    return false;
  }
  static constexpr int RES = 0, T = 11;
};

// -------------------------------------------------------------------- Thieves
class Thieves : public Game {
 public:
  const wchar_t* name() const override { return L"Thieves"; }
  const wchar_t* rules() const override {
    return L"Played with a deck that includes two Jokers. Goal: move every tableau card onto the waste.\n\n"
           L"Click (or drag) the top card of a pile to play it on the waste if it is one rank higher or "
           L"lower, regardless of suit. Jokers are wild: they can be played on any card, and any card can "
           L"be played on a Joker. Click the stock at any time to turn a new card; there is no redeal.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d != waste || s >= 7 || i != (int)piles[s].cards.size() - 1 || piles[waste].cards.empty()) return false;
    int a = piles[s].cards[i].rank, b = piles[waste].cards.back().rank;
    return a == 14 || b == 14 || std::abs(a - b) == 1;
  }
  bool click(int p, int i) override {
    if (!canDrop(p, i, waste)) return false;
    applyMove({p, i, waste});
    return true;
  }
  bool won() const override {
    for (int t = 0; t < 7; ++t)
      if (!piles[t].cards.empty()) return false;
    return true;
  }

 protected:
  void setup() override {
    for (int i = 0; i < 7; ++i) addTableau(i * SX, 0, Build::None, SuitRule::Any, Empty::None, Pick::Top);
    addStock(2 * SX, 3.0f);
    addWaste(3.5f * SX, 3.0f);
    piles[waste].pick = Pick::None;
    auto d = shuffled(1, 2);
    for (int i = 0; i < 7; ++i) put(i, d, 5, true);
    put(waste, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = 3.0f + CARD_H;
  }
};

// --------------------------------------------------------------- Union Square
class UnionSquare : public Game {
 public:
  const wchar_t* name() const override { return L"Union Square"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: build each of the four foundations from Ace up to King and then "
           L"back down from King to Ace, all in one suit (26 cards each).\n\n"
           L"The sixteen tableau piles are built up or down in suit, one card at a time, but each pile must "
           L"keep going the same way once it has two cards. Any card can fill an empty pile. Click the "
           L"stock to turn one card; there is no redeal.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i) || i != (int)piles[s].cards.size() - 1) return false;
    const Card& c = piles[s].cards[i];
    const auto& dc = piles[d].cards;
    if (d >= T && d < T + 16) {
      if (dc.empty()) return true;
      const Card& t = dc.back();
      if (t.suit != c.suit || std::abs(t.rank - c.rank) != 1) return false;
      if (dc.size() < 2) return true;
      return c.rank - t.rank == t.rank - dc[dc.size() - 2].rank;
    }
    if (d >= F && d < F + 4) {
      if (dc.empty()) {
        if (c.rank != 1) return false;
        for (int f = F; f < F + 4; ++f)
          if (!piles[f].cards.empty() && piles[f].cards[0].suit == c.suit) return false;
        return true;
      }
      if (dc.back().suit != c.suit || dc.size() >= 26) return false;
      if (dc.size() < 13) return c.rank == dc.back().rank + 1;
      if (dc.size() == 13) return c.rank == 13;
      return c.rank == dc.back().rank - 1;
    }
    return false;
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(0, 1.6f);
    for (int k = 0; k < 16; ++k)
      addTableau(1.5f + (k % 4) * SX, (k / 4) * 1.55f, Build::None, SuitRule::Same, Empty::Any, Pick::Top, Fan::None);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(1.5f + 4 * SX + 0.3f, j * 1.55f);
      piles[f].pick = Pick::None;
    }
    auto d = shuffled(2);
    for (int k = 0; k < 16; ++k) put(T + k, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.5f + 5 * SX + 0.3f - 0.15f;
    layoutH = 3 * 1.55f + CARD_H;
  }

 private:
  static constexpr int T = 2, F = 18;
};

// ------------------------------------------------------------------ Valentine
class Valentine : public Game {
 public:
  const wchar_t* name() const override { return L"Valentine"; }
  const wchar_t* rules() const override {
    return L"Goal: get every card onto the four tableau piles, emptying the stock and the waste.\n\n"
           L"A card can be moved onto the top card of a pile that is the same suit and one rank higher. "
           L"Click the stock to fill any empty piles; when none are empty, click it to turn a card into the "
           L"waste (which holds one card). When the waste card cannot be played, clicking the stock moves "
           L"all the tableau cards to the bottom of the stock, puts the waste card on the first pile and "
           L"deals a new card onto each of the others.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty() || !piles[waste].cards.empty(); }
  void deal() override {
    bool gap = false;
    for (int t = T; t < T + 4; ++t) gap = gap || piles[t].cards.empty();
    if (gap) {
      for (int t = T; t < T + 4; ++t) {
        if (!piles[t].cards.empty()) continue;
        if (!piles[waste].cards.empty())
          moveTop(waste, t, true);
        else if (!piles[stock].cards.empty())
          moveTop(stock, t, true);
      }
      return;
    }
    if (piles[waste].cards.empty()) {
      moveTop(stock, waste, true);
      return;
    }
    std::vector<Card> under;
    for (int t = T; t < T + 4; ++t) {
      auto& c = piles[t].cards;
      for (auto it = c.rbegin(); it != c.rend(); ++it) {
        Card x = *it;
        x.up = false;
        under.push_back(x);
      }
      c.clear();
    }
    auto& st = piles[stock].cards;
    st.insert(st.begin(), under.begin(), under.end());
    moveTop(waste, T, true);
    for (int t = T + 1; t < T + 4 && !st.empty(); ++t) moveTop(stock, t, true);
  }
  bool canPick(int p, int i) const override {
    return (p == waste || (p >= T && p < T + 4)) && i >= 0 && i == (int)piles[p].cards.size() - 1;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i) || d < T || d >= T + 4 || piles[d].cards.empty()) return false;
    const Card& c = piles[s].cards[i];
    const Card& t = piles[d].cards.back();
    return t.suit == c.suit && t.rank == c.rank + 1;
  }
  bool won() const override { return piles[stock].cards.empty() && piles[waste].cards.empty(); }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(1.4f + 4 * SX + 0.3f, 0);
    for (int t = 0; t < 4; ++t)
      addTableau(1.4f + t * SX, 0, Build::None, SuitRule::Any, Empty::None, Pick::Top);
    auto d = shuffled(1);
    for (int t = 0; t < 4; ++t) put(T + t, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 1.4f + 5 * SX + 0.3f - 0.15f;
    layoutH = CARD_H + 12 * 0.27f;
  }

 private:
  static constexpr int T = 2;
};

// ----------------------------------------------------------------------- Wall
class Wall : public Game {
 public:
  const wchar_t* name() const override { return L"Wall"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: break through the wall and remove the two Kings on the throne.\n\n"
           L"Attack a card or pile with waste cards: the attack wins if the total value of the attack cards "
           L"(Ace 1 ... King 13) is greater than the target's health, and both are removed. Click a target "
           L"to attack it with every waste card, or drag one waste pile onto it; you can also drag waste "
           L"piles onto each other to combine them. Clicking the stock discards the waste and deals three "
           L"new cards.\n\n"
           L"You can attack the bottom row of the wall, and any card next to a removed card in its row or "
           L"whose lower corner was covered by a removed card. A wall card's health is its value plus the "
           L"cards touching its upper corners (top-row cards count only themselves; edge cards count the "
           L"card on their corner and the card two rows above). The guard posts and the throne are removed "
           L"as whole piles, opening up from the wall upwards; their health is the total of the pile. The "
           L"first attack on a face-down guard post always uses up the attack cards and turns the pile "
           L"over, even if it fails.";
  }
  bool canPick(int p, int i) const override { return p >= W0 && p < W0 + 3 && i == 0 && !piles[p].cards.empty(); }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    if (d >= W0 && d < W0 + 3) return !piles[d].cards.empty();
    if (!target(d) || !exposed(d)) return false;
    return power(s, i) > health(d) || noRetreat(d);
  }
  void applyMove(const Move& m) override {
    if (m.dst >= W0 && m.dst < W0 + 3) {
      Game::applyMove(m);
      return;
    }
    attack({m.src}, m.dst);
  }
  bool click(int p, int i) override {
    (void)i;
    if (!target(p) || !exposed(p) || piles[p].cards.empty()) return false;
    std::vector<int> all;
    int sum = 0;
    for (int w = W0; w < W0 + 3; ++w) {
      if (piles[w].cards.empty()) continue;
      all.push_back(w);
      sum += power(w, 0);
    }
    if (all.empty() || !(sum > health(p) || noRetreat(p))) return false;
    attack(all, p);
    return true;
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int w = W0; w < W0 + 3; ++w)
      while (!piles[w].cards.empty()) moveTop(w, DISCARD, true);
    for (int w = W0; w < W0 + 3 && !piles[stock].cards.empty(); ++w) moveTop(stock, w, true);
  }
  void settle() override {}
  bool won() const override { return piles[THRONE].cards.empty(); }
  std::wstring info() const override {
    int sum = 0;
    for (int w = W0; w < W0 + 3; ++w) sum += piles[w].cards.empty() ? 0 : power(w, 0);
    return L"Attack strength: " + std::to_wstring(sum) + L"    Stock: " + std::to_wstring(piles[stock].cards.size());
  }

 protected:
  void setup() override {
    const float gy = 1.55f, wy = 3 * gy, ry = 0.7f;
    Pile th = mk(Kind::Tableau, 3.5f * SX, 0, Fan::Right);
    noPlay(th);
    add(th);  // THRONE = 0
    for (int h = 0; h < 3; ++h) {
      Pile p = mk(Kind::Tableau, (1.5f + 2 * h) * SX, gy, Fan::Right);
      noPlay(p);
      p.slotVisible = false;
      add(p);
    }
    for (int k = 0; k < 4; ++k) {
      Pile p = mk(Kind::Tableau, (0.5f + 2 * k) * SX, 2 * gy, Fan::Right);
      noPlay(p);
      p.slotVisible = false;
      p.flip = false;
      add(p);
    }
    for (int r = 0; r < 6; ++r) {
      int n = r % 2 ? 7 : 8;
      for (int c = 0; c < n; ++c) {
        Pile p = mk(Kind::Tableau, (c + (r % 2 ? 0.5f : 0.f)) * SX, wy + r * ry);
        noPlay(p);
        p.slotVisible = false;
        add(p);
      }
    }
    const float rx = 8 * SX + 0.4f;
    addStock(rx, 0);
    for (int w = 0; w < 3; ++w) {
      Pile p = mk(Kind::Waste, rx, (1 + w) * gy, Fan::Right);
      p.pick = Pick::Top;
      add(p);
    }
    Pile dis = mk(Kind::Foundation, rx, 4 * gy);
    noPlay(dis);
    add(dis);

    auto d = shuffled(2);
    std::vector<Card> kings, rest;
    for (Card c : d) (c.rank == 13 && c.suit == 3 ? kings : rest).push_back(c);
    for (int k = 0; k < 2; ++k)
      for (int h = 0; h < 3; ++h) put(HIGH + h, rest, 1, true);
    for (int k = 0; k < 3; ++k)
      for (int l = 0; l < 4; ++l) put(LOW + l, rest, 1, false);
    for (int w = 0; w < 45; ++w) put(WALL + w, rest, 1, true);
    put(stock, rest, (int)rest.size(), false);
    for (Card c : kings) {
      c.up = true;
      piles[THRONE].cards.push_back(c);
    }
    deal();
    layoutW = rx + 1 + 2 * 0.24f;
    layoutH = wy + 5 * ry + CARD_H;
  }

 private:
  static constexpr int THRONE = 0, HIGH = 1, LOW = 4, WALL = 8, W0 = 54, DISCARD = 57;
  static constexpr int ROWSTART[7] = {0, 8, 15, 23, 30, 38, 45};

  static bool target(int p) { return p >= THRONE && p < WALL + 45; }
  // Wall card at row r, column c (or -1 if outside the wall).
  static int wallAt(int r, int c) {
    if (r < 0 || r > 5) return -1;
    int n = r % 2 ? 7 : 8;
    return c >= 0 && c < n ? WALL + ROWSTART[r] + c : -1;
  }
  static void rowCol(int p, int& r, int& c) {
    int k = p - WALL;
    r = 0;
    while (k >= ROWSTART[r + 1]) ++r;
    c = k - ROWSTART[r];
  }
  bool gone(int p) const { return p >= 0 && piles[p].cards.empty(); }
  int value(int p) const {
    int s = 0;
    if (p >= 0)
      for (auto& c : piles[p].cards) s += c.rank;
    return s;
  }
  // The two wall cards touching the top corners of (r, c), in row r - 1.
  void parents(int r, int c, int& l, int& rr) const {
    if (r % 2) {
      l = wallAt(r - 1, c);
      rr = wallAt(r - 1, c + 1);
    } else {
      l = wallAt(r - 1, c - 1);
      rr = wallAt(r - 1, c);
    }
  }
  void children(int r, int c, int& l, int& rr) const {
    if (r % 2) {
      l = wallAt(r + 1, c);
      rr = wallAt(r + 1, c + 1);
    } else {
      l = wallAt(r + 1, c - 1);
      rr = wallAt(r + 1, c);
    }
  }
  bool exposed(int p) const {
    if (piles[p].cards.empty()) return false;
    if (p >= WALL) {
      int r, c, l, rr;
      rowCol(p, r, c);
      if (r == 5) return true;
      children(r, c, l, rr);
      return gone(l) || gone(rr) || gone(wallAt(r, c - 1)) || gone(wallAt(r, c + 1));
    }
    if (p >= LOW) {
      int k = p - LOW;
      return gone(wallAt(0, 2 * k)) || gone(wallAt(0, 2 * k + 1)) || (k > 0 && gone(p - 1)) ||
             (k < 3 && gone(p + 1));
    }
    if (p >= HIGH) {
      int h = p - HIGH;
      return gone(LOW + h) || gone(LOW + h + 1) || (h > 0 && gone(p - 1)) || (h < 2 && gone(p + 1));
    }
    return gone(HIGH) && gone(HIGH + 1) && gone(HIGH + 2);
  }
  int health(int p) const {
    if (p < WALL) return value(p);
    int r, c, l, rr;
    rowCol(p, r, c);
    if (r == 0) return value(p);
    parents(r, c, l, rr);
    if (r % 2 == 0 && c == 0) return value(p) + value(rr) + value(wallAt(r - 2, c));
    if (r % 2 == 0 && c == 7) return value(p) + value(l) + value(wallAt(r - 2, c));
    return value(p) + value(l) + value(rr);
  }
  int power(int w, int i) const {
    int s = 0;
    for (size_t k = i; k < piles[w].cards.size(); ++k) s += piles[w].cards[k].rank;
    return s;
  }
  bool noRetreat(int p) const {
    return p >= LOW && p < LOW + 4 && !piles[p].cards.empty() && !piles[p].cards.back().up;
  }
  void attack(const std::vector<int>& from, int target) {
    int sum = 0;
    for (int w : from) sum += power(w, 0);
    bool win = sum > health(target);
    if (win || noRetreat(target)) {
      for (int w : from)
        while (!piles[w].cards.empty()) moveTop(w, DISCARD, true);
    }
    if (win) {
      while (!piles[target].cards.empty()) moveTop(target, DISCARD, true);
    } else {
      for (auto& c : piles[target].cards) c.up = true;
    }
  }
};

// ---------------------------------------------------------------------- Yield
class Yield : public Game {
 public:
  const wchar_t* name() const override { return L"Yield"; }
  const wchar_t* rules() const override {
    return L"Goal: discard every card.\n\n"
           L"An upside-down pyramid is dealt face up. Remove pairs of exposed cards that add up to 13 by "
           L"dragging one onto the other (Jack = 11, Queen = 12); Kings are removed alone with a click. Both "
           L"the top and the bottom card of the waste are available, and the top card can be paired with "
           L"the card beneath it by clicking the waste. Click the stock to turn one card; there is no "
           L"redeal.";
  }
  bool canPick(int p, int i) const override { return avail(p, i) || (p == waste && canDrop(p, i, p)); }
  bool canDrop(int s, int i, int d) const override {
    int n = (int)piles[waste].cards.size();
    if (s == waste && d == waste) {
      if (n < 2 || i < 0 || i >= n - 1) return false;
      return (i == n - 2 || i == 0) && piles[waste].cards[i].rank + piles[waste].cards[n - 1].rank == 13;
    }
    if (!avail(s, i)) return false;
    int r = piles[s].cards[i].rank;
    if (d == discard_) return r == 13;
    if (d < 28) return !piles[d].cards.empty() && !covered(d) && piles[d].cards[0].rank + r == 13;
    if (d == waste) return n > 0 && piles[d].cards.back().rank + r == 13;
    return false;
  }
  void applyMove(const Move& m) override {
    auto take = [this](int p, int idx) {
      auto& c = piles[p].cards;
      Card x = c[idx];
      c.erase(c.begin() + idx);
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
  void settle() override {}
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  void setup() override {
    row_.clear();
    x_.clear();
    for (int r = 0; r < 7; ++r)
      for (int c = 0; c < 7 - r; ++c) {
        Pile p = mk(Kind::Tableau, (r * 0.5f + c) * SX, r * 0.55f);
        p.slotVisible = false;
        row_.push_back(r);
        x_.push_back(r * 0.5f + c);
        add(p);
      }
    addStock(0, 5.15f);
    addWaste(SX + 0.2f, 5.15f, Fan::Right, 0);
    discard_ = addFoundation(6 * SX, 5.15f + 0.0f);
    noPlay(piles[discard_]);
    piles[discard_].x = 0;
    piles[discard_].y = 3.4f;
    auto d = shuffled(1);
    for (int k = 0; k < 28; ++k) put(k, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = 5.15f + CARD_H;
  }

 private:
  bool avail(int p, int i) const {
    if (p < 28) return !piles[p].cards.empty() && i == 0 && !covered(p);
    if (p == waste) {
      int n = (int)piles[p].cards.size();
      return i >= 0 && i < n && (i == n - 1 || i == 0);
    }
    return false;
  }
  bool covered(int k) const {
    for (int j = 0; j < 28; ++j)
      if (row_[j] == row_[k] + 1 && std::abs(x_[j] - x_[k]) < 0.6f && !piles[j].cards.empty()) return true;
    return false;
  }
  std::vector<int> row_;
  std::vector<float> x_;
  int discard_ = 0;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch9(std::vector<GameInfo>& list) {
  list.push_back({L"Plait", make<Plait>});
  list.push_back({L"Poker", make<Poker>});
  list.push_back({L"Spider Three Decks", make<SpiderThreeDecks>});
  list.push_back({L"Terrace", make<Terrace>});
  list.push_back({L"Thieves", make<Thieves>});
  list.push_back({L"Union Square", make<UnionSquare>});
  list.push_back({L"Valentine", make<Valentine>});
  list.push_back({L"Wall", make<Wall>});
  list.push_back({L"Yield", make<Yield>});
}

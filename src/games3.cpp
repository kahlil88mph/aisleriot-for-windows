// Third batch of games: mostly ones with their own special rules.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

int topRank(const Pile& p) { return p.cards.empty() ? 0 : p.cards.back().rank; }

// ---------------------------------------------------------------------- Clock
class Clock : public Game {
 public:
  const wchar_t* name() const override { return L"Clock"; }
  const wchar_t* rules() const override {
    return L"Goal: turn every card face up before the fourth King appears.\n\n"
           L"The piles are the hours of a clock, with the Kings in the middle. Drag (or click) the face-up "
           L"card to the pile of its hour: Aces to one o'clock, Jacks to eleven, Queens to twelve and Kings "
           L"to the centre. It is tucked under that pile and the pile's top card is turned up to play next. "
           L"The game is lost if the fourth King turns up while other cards are still face down.";
  }
  bool canPick(int p, int i) const override {
    return p == vars[2] && i >= 0 && i == (int)piles[p].cards.size() - 1;
  }
  bool canDrop(int s, int i, int d) const override {
    return canPick(s, i) && d == target(piles[s].cards[i].rank);
  }
  void applyMove(const Move& m) override {
    Card c = piles[m.src].cards.back();
    piles[m.src].cards.pop_back();
    c.up = true;
    auto& d = piles[m.dst].cards;
    d.insert(d.begin(), c);
    if (!d.back().up) {
      d.back().up = true;
      vars[2] = m.dst;
    } else {
      vars[2] = -1;  // the pile was already complete: game over
    }
  }
  bool click(int p, int i) override {
    if (!canPick(p, i)) return false;
    applyMove({p, i, target(piles[p].cards[i].rank)});
    return true;
  }
  void settle() override {}
  bool won() const override {
    for (auto& p : piles)
      for (auto& c : p.cards)
        if (!c.up) return false;
    return true;
  }
  std::wstring info() const override {
    int down = 0;
    for (auto& p : piles)
      for (auto& c : p.cards) down += !c.up;
    return L"Face-down cards: " + std::to_wstring(down);
  }

 protected:
  void setup() override {
    // Piles fan right (four cards are 1.72 wide); positions are the centres
    // of an ellipse wide enough that neighbouring hours never overlap.
    const float half = 0.86f, rx = 4.8f, ry = 3.0f, cx = rx + half, cy = ry;
    for (int h = 1; h <= 12; ++h) {
      double a = h * 3.14159265358979 / 6;
      Pile p = mk(Kind::Tableau, cx - half + rx * (float)std::sin(a), cy - ry * (float)std::cos(a), Fan::Right);
      p.flip = false;
      add(p);
    }
    Pile k = mk(Kind::Tableau, cx - half, cy, Fan::Right);
    k.flip = false;
    add(k);
    auto d = shuffled(1);
    for (int p = 0; p < 13; ++p) put(p, d, 4, false);
    piles[12].cards.back().up = true;
    vars[2] = 12;
    layoutW = 2 * cx;
    layoutH = 2 * ry + CARD_H;
  }

 private:
  static int target(int rank) { return rank == 13 ? 12 : rank - 1; }
};

// ----------------------------------------------------------------- Monte Carlo
class MonteCarlo : public Game {
 public:
  const wchar_t* name() const override { return L"Monte Carlo"; }
  const wchar_t* rules() const override {
    return L"Goal: discard the whole deck in pairs.\n\n"
           L"Remove two cards of the same rank that are next to each other, across, up and down or "
           L"diagonally, by dragging one onto the other. Then click the stock to close up the gaps: the "
           L"remaining cards slide up to fill them in order, and new cards from the stock fill the end.";
  }
  bool canPick(int p, int i) const override { return p < 25 && !piles[p].cards.empty() && i == 0; }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i) || d >= 25 || d == s || piles[d].cards.empty()) return false;
    int dr = std::abs(s / 5 - d / 5), dc = std::abs(s % 5 - d % 5);
    return std::max(dr, dc) == 1 && piles[s].cards[0].rank == piles[d].cards[0].rank;
  }
  void applyMove(const Move& m) override {
    moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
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

// -------------------------------------------------------------------- Osmosis
class Osmosis : public Game {
 public:
  const wchar_t* name() const override { return L"Osmosis"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards onto the four foundation rows.\n\n"
           L"Each row holds one suit, in any order. The first row starts with a dealt card and takes any "
           L"card of that suit. Each lower row starts with a card of the same rank as the first row's "
           L"starting card, and can only take a card whose rank is already in the row above it. Play from "
           L"the tops of the four reserve piles and from the waste. Click the stock to turn three cards, as "
           L"often as you like.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d < F || d >= F + 4) return Game::canDrop(s, i, d) && piles[d].kind != Kind::Foundation;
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
    draw = 3;
    vars[0] = -1;
    for (int k = 0; k < 4; ++k) {
      Pile r = mk(Kind::Reserve, 0, k * 1.6f);
      r.pick = Pick::Top;
      add(r);
    }
    for (int k = 0; k < 4; ++k) {
      Pile f = mk(Kind::Foundation, 1.4f, k * 1.6f, Fan::Right);
      f.empty = Empty::Base;
      add(f);
    }
    addStock(6.6f, 0);
    addWaste(6.6f, 1.6f, Fan::Right, 3);
    auto d = shuffled(1);
    for (int k = 0; k < 4; ++k) put(k, d, 4, false);
    put(F, d, 1, true);
    vars[1] = piles[F].cards[0].rank;
    put(stock, d, (int)d.size(), false);
    layoutW = 8.2f;
    layoutH = 3 * 1.6f + CARD_H;
  }

 private:
  static constexpr int F = 4;
};

// ---------------------------------------------------------------------- Cruel
class Cruel : public Game {
 public:
  const wchar_t* name() const override { return L"Cruel"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"The Aces start on the foundations. Build the twelve piles down in the same suit, moving one "
           L"card at a time. Empty piles are not filled. When you are stuck, click the redeal pile: the "
           L"cards are gathered up in order, without shuffling, and dealt out again in piles of four. You "
           L"can redeal as often as you like, as long as you have moved a card since the last redeal.";
  }
  bool canDeal() const override { return vars[2] == 0; }
  void deal() override {
    std::vector<Card> all;
    for (int t = T; t < T + 12; ++t) {
      for (auto& c : piles[t].cards) all.push_back(c);
      piles[t].cards.clear();
    }
    for (size_t k = 0; k < all.size(); ++k) piles[T + (int)(k / 4)].cards.push_back(all[k]);
    vars[2] = 1;
  }
  void applyMove(const Move& m) override {
    Game::applyMove(m);
    vars[2] = 0;
  }
  std::wstring info() const override { return vars[2] ? L"Move a card to redeal" : L"Redeal available"; }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) addFoundation((3.5f + j * 2) * SX, 0);
    for (int i = 0; i < 12; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::None, Pick::Top);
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
    for (size_t k = 0; k < rest.size(); ++k) piles[T + (int)(k / 4)].cards.push_back(rest[k]);
    vars[2] = 1;
    layoutW = 12 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 12 * 0.27f;
  }

 private:
  static constexpr int T = 5;
};

// --------------------------------------------------------------------- Bristol
class Bristol : public Game {
 public:
  const wchar_t* name() const override { return L"Bristol"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"Eight fans of three cards are dealt, with any Kings moved to the bottom. Build the fans down "
           L"regardless of suit, one card at a time; empty fans are not filled. The top cards of the three "
           L"reserve piles can be played at any time. Click the stock to deal one card onto each reserve.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int r = 1; r <= 3 && !piles[stock].cards.empty(); ++r) moveTop(stock, r, true);
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int r = 0; r < 3; ++r) {
      Pile p = mk(Kind::Reserve, 1.35f + r * SX, 0);
      p.pick = Pick::Top;
      add(p);
    }
    for (int j = 0; j < 4; ++j) addFoundation(4.9f + j * SX, 0);
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::None, Pick::Top);
    auto d = shuffled(1);
    for (int i = 0; i < 8; ++i) {
      auto& c = piles[8 + i].cards;
      put(8 + i, d, 3, true);
      std::stable_partition(c.begin(), c.end(), [](const Card& x) { return x.rank == 13; });
    }
    for (int r = 1; r <= 3; ++r) put(r, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 4.9f + 4 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }
};

// -------------------------------------------------------------- Auld Lang Syne
class AuldLangSyne : public Game {
 public:
  const wchar_t* name() const override { return L"Auld Lang Syne"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up from Ace to King, regardless of suit.\n\n"
           L"The Aces start on the foundations. Click the stock to deal one card onto each of the four "
           L"piles; only the top card of each pile can be played, and only to a foundation.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 4 && !piles[stock].cards.empty(); ++i) moveTop(stock, 5 + i, true);
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation((2 + j) * SX, 0);
      piles[f].suit = SuitRule::Any;
    }
    for (int i = 0; i < 4; ++i) addTableau((2 + i) * SX, ROW2, Build::None, SuitRule::Any, Empty::None, Pick::Top);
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
    deal();
    layoutW = 6 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 12 * 0.27f;
  }
};

// Sir Tommy and Hopscotch: turn one card at a time and either play it to a
// foundation or park it on one of four waste piles.
class TommyLike : public Game {
 public:
  bool canDrop(int s, int i, int d) const override {
    if (d >= T && d < T + 4) return s == waste && i == (int)piles[s].cards.size() - 1;
    return Game::canDrop(s, i, d);
  }

 protected:
  void table() {
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation((2.5f + j) * SX, 0);
    for (int i = 0; i < 4; ++i) addTableau((2.5f + i) * SX, ROW2, Build::Any, SuitRule::Any, Empty::Any, Pick::Top);
    layoutW = 6.5f * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }
  static constexpr int T = 6;
};

class SirTommy : public TommyLike {
 public:
  const wchar_t* name() const override { return L"Sir Tommy"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up from Ace to King, regardless of suit.\n\n"
           L"Click the stock to turn one card. Play it to a foundation, or put it on top of any of the four "
           L"waste piles. Only the top cards of the waste piles can be played, and only to a foundation. "
           L"There is only one pass through the stock.";
  }

 protected:
  void setup() override {
    table();
    for (int j = 0; j < 4; ++j) piles[2 + j].suit = SuitRule::Any;
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
  }
};

class Hopscotch : public TommyLike {
 public:
  const wchar_t* name() const override { return L"Hopscotch"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up to King, regardless of suit.\n\n"
           L"The foundations start with an Ace, 2, 3 and 4 and count up by ones, twos, threes and fours "
           L"(wrapping past King): A 2 3 4 ... K, 2 4 6 8 10 Q A 3 ... K, 3 6 9 Q 2 5 ... K, and "
           L"4 8 Q 3 7 J 2 ... K. Click the stock to turn one card, then play it to a foundation or park it "
           L"on a waste pile. Only the top cards of the waste piles can be played, and only to a foundation.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d >= 2 && d < 6) {
      const auto& f = piles[d].cards;
      if (s == d || i != (int)piles[s].cards.size() - 1 || f.empty() || f.size() >= 13) return false;
      return piles[s].cards[i].rank == (f.back().rank - 1 + (d - 1)) % 13 + 1;
    }
    return TommyLike::canDrop(s, i, d);
  }
  std::wstring info() const override {
    std::wstring s = L"Next:";
    for (int k = 0; k < 4; ++k) {
      const auto& f = piles[2 + k].cards;
      s += L"  ";
      s += f.size() >= 13 ? L"✓" : std::wstring(RANK_NAMES[(f.back().rank - 1 + k + 1) % 13 + 1]);
    }
    return s + L"    Stock: " + std::to_wstring(piles[stock].cards.size());
  }

 protected:
  void setup() override {
    table();
    for (int j = 0; j < 4; ++j) piles[2 + j].pick = Pick::None;
    auto d = shuffled(1);
    for (int r = 1; r <= 4; ++r) {
      auto it = std::find_if(d.begin(), d.end(), [r](const Card& c) { return c.rank == r; });
      Card c = *it;
      d.erase(it);
      c.up = true;
      piles[1 + r].cards.push_back(c);
    }
    put(stock, d, (int)d.size(), false);
  }

 private:
  static constexpr const wchar_t* RANK_NAMES[14] = {L"", L"A", L"2", L"3", L"4", L"5", L"6", L"7",
                                                    L"8", L"9", L"10", L"J", L"Q", L"K"};
};

// ----------------------------------------------------------------------- Gaps
class Gaps : public Game {
 public:
  const wchar_t* name() const override { return L"Gaps"; }
  const wchar_t* rules() const override {
    return L"Goal: arrange each row in one suit from 2 to King, left to right.\n\n"
           L"The Aces are removed, leaving four gaps. Fill a gap with the card one rank higher and of the "
           L"same suit as the card to its left; a gap in the first column takes any 2. Nothing can follow a "
           L"King. Click (or drag) a card to move it. When you are stuck, click the redeal pile: the cards "
           L"not yet in sequence are shuffled and dealt again, leaving a gap after each sequence. You get "
           L"two redeals.";
  }
  bool canPick(int p, int i) const override { return p < 52 && i == 0 && !piles[p].cards.empty(); }
  bool canDrop(int s, int i, int d) const override {
    if (!canPick(s, i) || d >= 52 || !piles[d].cards.empty()) return false;
    const Card& c = piles[s].cards[0];
    if (d % 13 == 0) return c.rank == 2;
    const auto& left = piles[d - 1].cards;
    return !left.empty() && left[0].rank != 13 && left[0].suit == c.suit && c.rank == left[0].rank + 1;
  }
  bool click(int p, int i) override {
    if (!canPick(p, i)) return false;
    for (int d = 0; d < 52; ++d)
      if (canDrop(p, i, d)) {
        applyMove({p, i, d});
        return true;
      }
    return false;
  }
  bool canDeal() const override { return vars[0] > 0; }
  void deal() override {
    std::vector<Card> loose;
    int keep[4];
    for (int r = 0; r < 4; ++r) {
      keep[r] = prefix(r);
      for (int c = keep[r]; c < 13; ++c) {
        auto& p = piles[r * 13 + c].cards;
        for (auto& x : p) loose.push_back(x);
        p.clear();
      }
    }
    for (int i = (int)loose.size() - 1; i > 0; --i) std::swap(loose[i], loose[rng.below(i + 1)]);
    size_t at = 0;
    for (int r = 0; r < 4; ++r)
      for (int c = keep[r] + 1; c < 13 && at < loose.size(); ++c) piles[r * 13 + c].cards.push_back(loose[at++]);
    --vars[0];
  }
  bool won() const override {
    for (int r = 0; r < 4; ++r)
      if (prefix(r) != 12) return false;
    return true;
  }
  std::wstring info() const override { return L"Redeals left: " + std::to_wstring(vars[0]); }

 protected:
  void setup() override {
    singleCardGaps = true;
    vars[0] = 2;
    const float step = 1.06f;
    for (int r = 0; r < 4; ++r)
      for (int c = 0; c < 13; ++c) add(mk(Kind::Tableau, c * step, r * 1.5f));
    addStock(11 * step, 6.15f);
    aces_ = addFoundation(12 * step, 6.15f);
    piles[aces_].build = Build::None;
    piles[aces_].empty = Empty::None;
    piles[aces_].pick = Pick::None;
    auto d = shuffled(1);
    for (int k = 0; k < 52; ++k) {
      Card c = d[k];
      c.up = true;
      piles[c.rank == 1 ? aces_ : k].cards.push_back(c);
    }
    layoutW = 13 * step - 0.06f;
    layoutH = 6.15f + CARD_H;
  }

 private:
  // Number of cards in sequence (2, 3, 4 ... of one suit) from the left of row r.
  int prefix(int r) const {
    int n = 0;
    for (int c = 0; c < 12; ++c) {
      const auto& p = piles[r * 13 + c].cards;
      if (p.empty() || p[0].rank != c + 2 || p[0].suit != piles[r * 13].cards[0].suit) break;
      ++n;
    }
    return n;
  }
  int aces_ = 0;
};

// ------------------------------------------------------------------- Fourteen
class Fourteen : public Game {
 public:
  const wchar_t* name() const override { return L"Fourteen"; }
  const wchar_t* rules() const override {
    return L"Goal: discard the whole deck.\n\n"
           L"Remove pairs of top cards whose ranks add up to 14 by dragging one onto the other: Ace and "
           L"King, 2 and Queen, 3 and Jack, 4 and 10, 5 and 9, 6 and 8, or two 7s.";
  }
  bool canPick(int p, int i) const override {
    return p < 12 && i >= 0 && i == (int)piles[p].cards.size() - 1;
  }
  bool canDrop(int s, int i, int d) const override {
    return canPick(s, i) && d < 12 && d != s && topRank(piles[d]) + piles[s].cards[i].rank == 14;
  }
  void applyMove(const Move& m) override {
    moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool won() const override { return piles[discard_].cards.size() == 52; }

 protected:
  void setup() override {
    for (int i = 0; i < 12; ++i) {
      Pile p = mk(Kind::Tableau, (i % 6) * SX, (i / 6) * 2.85f, Fan::Down);
      p.slotVisible = true;
      add(p);
    }
    discard_ = addFoundation(6 * SX + 0.4f, 0);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
    auto d = shuffled(1);
    for (int i = 0; i < 12; ++i) put(i, d, i < 4 ? 5 : 4, true);
    layoutW = 7 * SX + 0.4f - 0.15f;
    layoutH = 2.85f + CARD_H + 4 * 0.27f;
  }

 private:
  int discard_ = 0;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch3(std::vector<GameInfo>& list) {
  list.push_back({L"Auld Lang Syne", make<AuldLangSyne>});
  list.push_back({L"Bristol", make<Bristol>});
  list.push_back({L"Clock", make<Clock>});
  list.push_back({L"Cruel", make<Cruel>});
  list.push_back({L"Fourteen", make<Fourteen>});
  list.push_back({L"Gaps", make<Gaps>});
  list.push_back({L"Hopscotch", make<Hopscotch>});
  list.push_back({L"Monte Carlo", make<MonteCarlo>});
  list.push_back({L"Osmosis", make<Osmosis>});
  list.push_back({L"Sir Tommy", make<SirTommy>});
}

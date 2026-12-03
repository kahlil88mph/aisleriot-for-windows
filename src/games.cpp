// The individual games. Most are described by pile rules alone; a few
// (Golf, Pyramid, Aces Up, Scorpion, Canfield) add their own hooks.
#include "games.h"

#include <algorithm>
#include <cstdlib>
#include <cwchar>

namespace {

constexpr float SX = 1.15f;   // column step
constexpr float ROW2 = 1.75f; // second row

// ------------------------------------------------------------------ Yukon
class Yukon : public Game {
 public:
  const wchar_t* name() const override { return L"Yukon"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the tableau down in alternating colors. Any face-up card can be moved together with "
           L"all the cards on top of it, even if they are not in order. Only a King can fill an empty pile.";
  }

 protected:
  void setup() override {
    for (int i = 0; i < 7; ++i) addTableau(i * SX, 0, Build::Down, SuitRule::Alt, Empty::King, Pick::AnyUp);
    for (int j = 0; j < 4; ++j) addFoundation(7 * SX + 0.3f, j * 1.6f);
    auto d = shuffled(1);
    put(0, d, 1, true);
    for (int i = 1; i < 7; ++i) {
      put(i, d, i, false);
      put(i, d, 5, true);
    }
    layoutW = 7 * SX + 1.3f;
    layoutH = 3 * 1.6f + CARD_H;
  }
};

// --------------------------------------------------------------- Canfield
class Canfield : public Game {
 public:
  const wchar_t* name() const override { return L"Canfield"; }
  const wchar_t* rules() const override {
    return L"Goal: build the four foundations up by suit. Each foundation starts with the rank of the "
           L"first card dealt there, and wraps from King to Ace.\n\n"
           L"Build the tableau down in alternating colors (a King can go on an Ace). Gaps in the tableau "
           L"are filled automatically from the reserve; once the reserve is empty, any card can fill a gap. "
           L"Click the stock to turn three cards at a time, as often as you like.";
  }
  std::wstring info() const override {
    return L"Base: " + std::wstring(base() == 1 ? L"Ace" : base() == 11 ? L"Jack" : base() == 12 ? L"Queen"
                                     : base() == 13 ? L"King" : std::to_wstring(base())) +
           L"    Reserve: " + std::to_wstring(piles[reserve_].cards.size()) +
           L"    Stock: " + std::to_wstring(piles[stock].cards.size());
  }
  void settle() override {
    for (int t = tab_; t < tab_ + 4; ++t)
      if (piles[t].cards.empty() && !piles[reserve_].cards.empty()) moveTop(reserve_, t, true);
    Game::settle();
  }

 protected:
  void setup() override {
    draw = 3;
    vars[0] = -1;
    addStock(0, 0);
    addWaste(SX, 0, Fan::Right, 3);
    int f0 = -1;
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(3 * SX + j * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
      if (j == 0) f0 = f;
    }
    Pile r = mk(Kind::Reserve, 0, ROW2);
    r.pick = Pick::Top;
    reserve_ = add(r);
    tab_ = (int)piles.size();
    for (int j = 0; j < 4; ++j) {
      int t = addTableau(3 * SX + j * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
      piles[t].wrap = true;
    }
    auto d = shuffled(1);
    put(reserve_, d, 13, false);
    piles[reserve_].cards.back().up = true;
    put(f0, d, 1, true);
    vars[1] = piles[f0].cards.back().rank;
    for (int j = 0; j < 4; ++j) put(tab_ + j, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 12 * 0.27f;
  }

 private:
  int reserve_ = 0, tab_ = 0;
};

// ------------------------------------------------------------------- Golf
class Golf : public Game {
 public:
  const wchar_t* name() const override { return L"Golf"; }
  const wchar_t* rules() const override {
    return L"Goal: clear all seven columns onto the waste pile.\n\n"
           L"Click (or drag) the top card of a column to play it on the waste if it is one rank higher or "
           L"lower, regardless of suit. Nothing can be played on a King. When you are stuck, click the "
           L"stock to turn over a new card.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (d != waste || s >= 7 || i != (int)piles[s].cards.size() - 1 || piles[waste].cards.empty()) return false;
    const Card& w = piles[waste].cards.back();
    return w.rank != 13 && std::abs(w.rank - piles[s].cards[i].rank) == 1;
  }
  bool click(int p, int i) override {
    if (p < 7 && canDrop(p, i, waste)) {
      applyMove({p, i, waste});
      return true;
    }
    return false;
  }
  bool won() const override {
    for (int i = 0; i < 7; ++i)
      if (!piles[i].cards.empty()) return false;
    return true;
  }

 protected:
  void setup() override {
    for (int i = 0; i < 7; ++i) addTableau(i * SX, 0, Build::None, SuitRule::Any, Empty::None, Pick::Top);
    addStock(0, 3.0f);
    addWaste(SX + 0.25f, 3.0f);
    piles[waste].pick = Pick::None;
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) put(i, d, 5, true);
    put(stock, d, (int)d.size(), false);
    Game::deal();
    layoutW = 7 * SX - 0.15f;
    layoutH = 3.0f + CARD_H;
  }
};

// ---------------------------------------------------------------- Pyramid
class Pyramid : public Game {
 public:
  const wchar_t* name() const override { return L"Pyramid"; }
  const wchar_t* rules() const override {
    return L"Goal: remove every card from the pyramid.\n\n"
           L"Remove pairs of exposed cards whose ranks add up to 13 by dragging one onto the other "
           L"(Jack = 11, Queen = 12). Kings count 13 and are removed alone with a click. A card is exposed "
           L"when no other card overlaps it. The top card of the waste pile can be used too. You can go "
           L"through the stock three times.";
  }
  bool canPick(int p, int i) const override {
    if (p < 28) return !piles[p].cards.empty() && !covered(p) && i == 0;
    if (p == waste) return i >= 0 && i == (int)piles[p].cards.size() - 1;
    return false;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    int r = piles[s].cards[i].rank;
    if (d == discard_) return r == 13;
    if (d < 28) return !piles[d].cards.empty() && !covered(d) && piles[d].cards.back().rank + r == 13;
    if (d == waste) return !piles[d].cards.empty() && piles[d].cards.back().rank + r == 13;
    return false;
  }
  void applyMove(const Move& m) override {
    if (m.dst != discard_) moveTop(m.dst, discard_, true);
    moveTop(m.src, discard_, true);
  }
  bool click(int p, int i) override {
    if (canPick(p, i) && piles[p].cards[i].rank == 13) {
      applyMove({p, i, discard_});
      return true;
    }
    return false;
  }
  bool won() const override {
    for (int k = 0; k < 28; ++k)
      if (!piles[k].cards.empty()) return false;
    return true;
  }

 protected:
  void setup() override {
    vars[0] = 2;
    for (int r = 0; r < 7; ++r)
      for (int c = 0; c <= r; ++c) {
        Pile p = mk(Kind::Tableau, (6 - r) * SX / 2 + c * SX, r * 0.55f);
        p.slotVisible = false;
        add(p);
      }
    addStock(0, 5.15f);
    addWaste(SX, 5.15f);
    discard_ = addFoundation(6 * SX, 5.15f);
    piles[discard_].build = Build::None;
    piles[discard_].empty = Empty::None;
    piles[discard_].pick = Pick::None;
    auto d = shuffled(1);
    for (int k = 0; k < 28; ++k) put(k, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = 5.15f + CARD_H;
  }

 private:
  bool covered(int k) const {
    int r = 0;
    while ((r + 1) * (r + 2) / 2 <= k) ++r;
    if (r == 6) return false;
    int c = k - r * (r + 1) / 2;
    int child = (r + 1) * (r + 2) / 2 + c;
    return !piles[child].cards.empty() || !piles[child + 1].cards.empty();
  }
  int discard_ = 0;
};

// ---------------------------------------------------------------- Aces Up
class AcesUp : public Game {
 public:
  const wchar_t* name() const override { return L"Aces Up"; }
  const wchar_t* rules() const override {
    return L"Goal: finish with only the four Aces left on the table.\n\n"
           L"Click the stock to deal one card onto each of the four piles. Click the top card of a pile to "
           L"discard it when another pile shows a higher card of the same suit (Aces are high). Any top "
           L"card can be moved into an empty pile.";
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
    if (p < 4 && canDrop(p, i, discard_)) {
      applyMove({p, i, discard_});
      return true;
    }
    return false;
  }
  bool won() const override { return piles[discard_].cards.size() == 48; }

 protected:
  void setup() override {
    for (int i = 0; i < 4; ++i) addTableau(i * SX, 0, Build::None, SuitRule::Any, Empty::Any, Pick::Top);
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

// ---------------------------------------------------------- Forty Thieves
class FortyThieves : public Game {
 public:
  const wchar_t* name() const override { return L"Forty Thieves"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: build all eight foundations up by suit from Ace to King.\n\n"
           L"Build the ten piles down in the same suit, moving one card at a time. Any card can fill an "
           L"empty pile. Click the stock to turn one card onto the waste; there is only one pass through "
           L"the stock.";
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 8; ++j) addFoundation(2.45f + j * 1.11f, 0);
    for (int i = 0; i < 10; ++i)
      addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::Any, Pick::Top);
    auto d = shuffled(2);
    for (int i = 0; i < 10; ++i) put(10 + i, d, 4, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 10 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }
};

// --------------------------------------------------------------- Scorpion
class Scorpion : public Game {
 public:
  const wchar_t* name() const override { return L"Scorpion"; }
  const wchar_t* rules() const override {
    return L"Goal: assemble four complete runs from King down to Ace, each in a single suit.\n\n"
           L"Any face-up card can be moved, together with all the cards on top of it, onto the next higher "
           L"card of the same suit. Only a King can fill an empty pile. Completed runs are removed "
           L"automatically. Click the stock to deal the last three cards onto the first three piles.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 3 && !piles[stock].cards.empty(); ++i) moveTop(stock, tab_ + i, true);
  }
  void settle() override {
    Game::settle();
    removeRuns();
  }

 protected:
  void setup() override {
    addStock(0, 0);
    found_ = (int)piles.size();
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(3 * SX + j * SX, 0);
      piles[f].build = Build::None;
      piles[f].empty = Empty::None;
      piles[f].pick = Pick::None;
    }
    tab_ = (int)piles.size();
    for (int i = 0; i < 7; ++i)
      addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::King, Pick::AnyUp);
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) {
      if (i < 4) {
        put(tab_ + i, d, 3, false);
        put(tab_ + i, d, 4, true);
      } else {
        put(tab_ + i, d, 7, true);
      }
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
  }

 private:
  int found_ = 0, tab_ = 0;
};

// ----------------------------------------------------------- Baker's Dozen
class BakersDozen : public Game {
 public:
  const wchar_t* name() const override { return L"Baker's Dozen"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Thirteen piles of four cards are dealt face up, with any Kings moved to the bottom of their "
           L"pile. Build the piles down regardless of suit, moving one card at a time. Empty piles cannot "
           L"be filled.";
  }

 protected:
  void setup() override {
    float w = 13 * SX - 0.15f, fx = (w - (4 * SX - 0.15f)) / 2;
    for (int j = 0; j < 4; ++j) addFoundation(fx + j * SX, 0);
    for (int i = 0; i < 13; ++i)
      addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::None, Pick::Top);
    auto d = shuffled(1);
    for (int i = 0; i < 13; ++i) {
      auto& c = piles[4 + i].cards;
      put(4 + i, d, 4, true);
      std::stable_partition(c.begin(), c.end(), [](const Card& x) { return x.rank == 13; });
    }
    layoutW = w;
    layoutH = ROW2 + CARD_H + 10 * 0.27f;
  }
};

// ------------------------------------------------------ Beleaguered Castle
class BeleagueredCastle : public Game {
 public:
  const wchar_t* name() const override { return L"Beleaguered Castle"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"The Aces start on the foundations. Build the eight piles down regardless of suit, moving one "
           L"card at a time. Any card can be moved into an empty pile.";
  }

 protected:
  void setup() override {
    float w = 8 * SX - 0.15f, fx = (w - (4 * SX - 0.15f)) / 2;
    for (int j = 0; j < 4; ++j) addFoundation(fx + j * SX, 0);
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Top);
    auto d = shuffled(1);
    std::vector<Card> rest;
    int f = 0;
    for (Card c : d) {
      if (c.rank == 1) {
        c.up = true;
        piles[f++].cards.push_back(c);
      } else {
        rest.push_back(c);
      }
    }
    for (int i = 0; i < 8; ++i) put(4 + i, rest, 6, true);
    layoutW = w;
    layoutH = ROW2 + CARD_H + 12 * 0.27f;
  }
};

// ------------------------------------------------------------------ Gypsy
class Gypsy : public Game {
 public:
  const wchar_t* name() const override { return L"Gypsy"; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: build all eight foundations up by suit from Ace to King.\n\n"
           L"Build the tableau down in alternating colors. Runs of properly built cards can be moved "
           L"together, and any card or run can fill an empty pile. Click the stock to deal one card onto "
           L"each pile.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 8 && !piles[stock].cards.empty(); ++i) moveTop(stock, tab_ + i, true);
  }

 protected:
  void setup() override {
    for (int j = 0; j < 8; ++j) addFoundation(j * SX, 0);
    addStock(8 * SX + 0.35f, 0);
    tab_ = (int)piles.size();
    for (int i = 0; i < 8; ++i)
      addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
    auto d = shuffled(2);
    for (int i = 0; i < 8; ++i) {
      put(tab_ + i, d, 2, false);
      put(tab_ + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 8 * SX + 1.35f;
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
  }

 private:
  int tab_ = 0;
};

// -------------------------------------------------------------- Eight Off
class EightOff : public Game {
 public:
  const wchar_t* name() const override { return L"Eight Off"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the tableau down in the same suit. The eight free cells each hold one card. You can move "
           L"a run when there are enough empty free cells to move it one card at a time. Only a King, or a "
           L"run starting with a King, can fill an empty pile.";
  }
  int maxMove(int, int d) const override { return freeCellMax(d, false); }

 protected:
  void setup() override {
    for (int j = 0; j < 8; ++j) addCell(j * SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation(8 * SX + 0.35f, j * 1.6f);
    for (int i = 0; i < 8; ++i)
      addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::King, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 8; ++i) put(12 + i, d, 6, true);
    for (int c = 0; c < 4; ++c) put(c, d, 1, true);
    layoutW = 8 * SX + 1.35f;
    layoutH = 3 * 1.6f + CARD_H;
  }
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch2(std::vector<GameInfo>& list);  // games2.cpp
void addBatch3(std::vector<GameInfo>& list);  // games3.cpp
void addBatch4(std::vector<GameInfo>& list);  // games4.cpp
void addBatch5(std::vector<GameInfo>& list);  // games5.cpp
void addBatch6(std::vector<GameInfo>& list);  // games6.cpp
void addBatch7(std::vector<GameInfo>& list);  // games7.cpp
void addBatch8(std::vector<GameInfo>& list);  // games8.cpp
void addBatch9(std::vector<GameInfo>& list);  // games9.cpp
void addBatch10(std::vector<GameInfo>& list);  // games10.cpp

static std::vector<GameInfo> buildList() {
  std::vector<GameInfo> list = {
      {L"Aces Up", make<AcesUp>},
      {L"Baker's Dozen", make<BakersDozen>},
      {L"Beleaguered Castle", make<BeleagueredCastle>},
      {L"Canfield", make<Canfield>},
      {L"Eight Off", make<EightOff>},
      {L"Forty Thieves", make<FortyThieves>},
      {L"Golf", make<Golf>},
      {L"Gypsy", make<Gypsy>},
      {L"Pyramid", make<Pyramid>},
      {L"Scorpion", make<Scorpion>},
      {L"Yukon", make<Yukon>},
  };
  addBatch2(list);
  addBatch3(list);
  addBatch4(list);
  addBatch5(list);
  addBatch6(list);
  addBatch7(list);
  addBatch8(list);
  addBatch9(list);
  addBatch10(list);
  std::sort(list.begin(), list.end(),
            [](const GameInfo& a, const GameInfo& b) { return _wcsicmp(a.name, b.name) < 0; });
  return list;
}

const std::vector<GameInfo>& gameList() {
  static const std::vector<GameInfo> list = buildList();
  return list;
}

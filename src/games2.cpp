// Second batch of games.
#include <algorithm>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

// Klondike-style table: stock and waste top left, four foundations top
// right, seven tableau piles below (tableau starts at pile index 6).
class KlondikeLike : public Game {
 protected:
  void table(Build b, SuitRule s, Empty e, Pick k) {
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation((3 + j) * SX, 0);
    for (int i = 0; i < 7; ++i) addTableau(i * SX, ROW2, b, s, e, k);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
  }
  static constexpr int TAB = 6;
};

// ------------------------------------------------------------ Thumb and Pouch
class ThumbAndPouch : public KlondikeLike {
 public:
  const wchar_t* name() const override { return L"Thumb and Pouch"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the tableau down in any suit except the card's own suit (a red 7 can go on any 8 "
           L"except an 8 of its suit). Runs can be moved together and any card can fill an empty pile. "
           L"Click the stock to turn one card; there is only one pass through the stock.";
  }

 protected:
  void setup() override {
    table(Build::Down, SuitRule::NotSame, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) {
      put(TAB + i, d, i, false);
      put(TAB + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
  }
};

// ------------------------------------------------------------------ Whitehead
class Whitehead : public KlondikeLike {
 public:
  const wchar_t* name() const override { return L"Whitehead"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"All cards are dealt face up. Build the tableau down in the same color (red on red, black on "
           L"black). Only runs of a single suit can be moved together. Any card can fill an empty pile. "
           L"Click the stock to turn one card; there is only one pass through the stock.";
  }

 protected:
  void setup() override {
    table(Build::Down, SuitRule::Color, Empty::Any, Pick::Sequence);
    for (int i = 0; i < 7; ++i) piles[TAB + i].seqSuit = (int)SuitRule::Same;
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) put(TAB + i, d, i + 1, true);
    put(stock, d, (int)d.size(), false);
  }
};

// ------------------------------------------------------------------ Easthaven
class Easthaven : public Game {
 public:
  const wchar_t* name() const override { return L"Easthaven"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the tableau down in alternating colors. Runs can be moved together and any card can "
           L"fill an empty pile. Click the stock to deal one card onto each of the seven piles.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 7 && !piles[stock].cards.empty(); ++i) moveTop(stock, 5 + i, true);
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 4; ++j) addFoundation((3 + j) * SX, 0);
    for (int i = 0; i < 7; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) {
      put(5 + i, d, 2, false);
      put(5 + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
  }
};

// ----------------------------------------------------------------- Spiderette
class Spiderette : public Game {
 public:
  const wchar_t* name() const override { return L"Spiderette"; }
  const wchar_t* rules() const override {
    return L"A one-deck Spider. Goal: assemble four runs from King down to Ace, each in a single suit.\n\n"
           L"Build the tableau down regardless of suit, but only runs of a single suit can be moved "
           L"together. Any card or run can fill an empty pile. Completed runs are removed automatically. "
           L"Click the stock to deal one card onto every pile; all piles must be filled before you deal.";
  }
  bool canDeal() const override {
    if (piles[stock].cards.empty()) return false;
    for (int i = 0; i < 7; ++i)
      if (piles[TAB + i].cards.empty()) return false;
    return true;
  }
  void deal() override {
    for (int i = 0; i < 7 && !piles[stock].cards.empty(); ++i) moveTop(stock, TAB + i, true);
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
      put(TAB + i, d, i, false);
      put(TAB + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 18 * 0.27f;
  }

 private:
  static constexpr int TAB = 5;
};

// ----------------------------------------------------------------- Baker's Game
class BakersGame : public Game {
 public:
  const wchar_t* name() const override { return L"Baker's Game"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"All cards are dealt face up. Build the tableau down in the same suit. The four free cells "
           L"each hold one card, and any card can fill an empty pile. You can move a run when there are "
           L"enough free cells and empty piles to move it one card at a time.";
  }
  int maxMove(int, int d) const override { return freeCellMax(d, true); }

 protected:
  void setup() override {
    for (int j = 0; j < 4; ++j) addCell(j * SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation(4 * SX + 0.2f + j * SX, 0);
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 8; ++i) put(8 + i, d, i < 4 ? 7 : 6, true);
    layoutW = 8 * SX + 0.05f;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }
};

// ------------------------------------------------------------ Seahaven Towers
class Seahaven : public Game {
 public:
  const wchar_t* name() const override { return L"Seahaven Towers"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the ten piles down in the same suit. The four free cells each hold one card (two start "
           L"filled). You can move a run when there are enough empty free cells to move it one card at a "
           L"time. Only a King, or a run starting with a King, can fill an empty pile.";
  }
  int maxMove(int, int d) const override { return freeCellMax(d, false); }

 protected:
  void setup() override {
    for (int j = 0; j < 4; ++j) addCell(j * SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation((6 + j) * SX, 0);
    for (int i = 0; i < 10; ++i)
      addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::King, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 10; ++i) put(8 + i, d, 5, true);
    put(1, d, 1, true);
    put(2, d, 1, true);
    layoutW = 10 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }
};

// --------------------------------------------------------- Streets and Alleys
class StreetsAndAlleys : public Game {
 public:
  const wchar_t* name() const override { return L"Streets and Alleys"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"All cards are dealt face up. Build the eight piles down regardless of suit, moving one card "
           L"at a time. Any card can be moved into an empty pile.";
  }

 protected:
  void setup() override {
    float w = 8 * SX - 0.15f, fx = (w - (4 * SX - 0.15f)) / 2;
    for (int j = 0; j < 4; ++j) addFoundation(fx + j * SX, 0);
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Top);
    auto d = shuffled(1);
    for (int i = 0; i < 8; ++i) put(4 + i, d, i < 4 ? 7 : 6, true);
    layoutW = w;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }
};

// ---------------------------------------------------------------- King Albert
class KingAlbert : public Game {
 public:
  const wchar_t* name() const override { return L"King Albert"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the nine piles down in alternating colors, moving one card at a time. The seven cards "
           L"in the reserve can be played at any time but cannot be put back. Any card can fill an empty "
           L"pile.";
  }

 protected:
  void setup() override {
    for (int j = 0; j < 7; ++j) {
      Pile r = mk(Kind::Reserve, j * SX, 0);
      r.pick = Pick::Top;
      r.slotVisible = false;
      add(r);
    }
    for (int j = 0; j < 4; ++j) addFoundation(9 * SX + 0.3f, j * 1.6f);
    for (int i = 0; i < 9; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Top);
    auto d = shuffled(1);
    for (int i = 0; i < 9; ++i) put(11 + i, d, i + 1, true);
    for (int j = 0; j < 7; ++j) put(j, d, 1, true);
    layoutW = 9 * SX + 1.3f;
    layoutH = 3 * 1.6f + CARD_H;
  }
};

// ------------------------------------------------------------------- Fortress
class Fortress : public Game {
 public:
  const wchar_t* name() const override { return L"Fortress"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"All cards are dealt face up. Build the ten piles up or down in the same suit, moving one card "
           L"at a time. Any card can be moved into an empty pile.";
  }

 protected:
  void setup() override {
    float w = 10 * SX - 0.15f, fx = (w - (4 * SX - 0.15f)) / 2;
    for (int j = 0; j < 4; ++j) addFoundation(fx + j * SX, 0);
    for (int i = 0; i < 10; ++i)
      addTableau(i * SX, ROW2, Build::UpDown, SuitRule::Same, Empty::Any, Pick::Top);
    auto d = shuffled(1);
    for (int i = 0; i < 10; ++i) put(4 + i, d, i < 2 ? 6 : 5, true);
    layoutW = w;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }
};

// --------------------------------------------------------------- Triple Peaks
class TriplePeaks : public Game {
 public:
  const wchar_t* name() const override { return L"Triple Peaks"; }
  const wchar_t* rules() const override {
    return L"Goal: clear all three peaks onto the waste pile.\n\n"
           L"Click (or drag) an exposed card to play it on the waste if it is one rank higher or lower, "
           L"regardless of suit. Ranks wrap around, so a King and an Ace are next to each other. A card is "
           L"turned face up once nothing overlaps it. When you are stuck, click the stock to turn a new card.";
  }
  bool canPick(int p, int i) const override {
    return p < 28 && !piles[p].cards.empty() && i == 0 && !covered(p);
  }
  bool canDrop(int s, int i, int d) const override {
    if (d != waste || !canPick(s, i) || piles[waste].cards.empty()) return false;
    int a = piles[waste].cards.back().rank, b = piles[s].cards[i].rank;
    int diff = std::abs(a - b);
    return diff == 1 || diff == 12;
  }
  bool click(int p, int i) override {
    if (canDrop(p, i, waste)) {
      applyMove({p, i, waste});
      return true;
    }
    return false;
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
  std::wstring info() const override {
    int left = 0;
    for (int k = 0; k < 28; ++k) left += (int)piles[k].cards.size();
    return L"Stock: " + std::to_wstring(piles[stock].cards.size()) + L"    Cards left: " + std::to_wstring(left);
  }

 protected:
  void setup() override {
    // Positions in half-card steps: row 3 has 10 cards, row 2 nine, row 1
    // six (in pairs) and row 0 three peaks.
    const float step = 1.06f;
    row_.clear();
    x_.clear();
    auto place = [&](int row, float x) {
      Pile p = mk(Kind::Tableau, x * step, row * 0.5f);
      p.slotVisible = false;
      row_.push_back(row);
      x_.push_back(x);
      add(p);
    };
    for (float x : {1.5f, 4.5f, 7.5f}) place(0, x);
    for (float x : {1.f, 2.f, 4.f, 5.f, 7.f, 8.f}) place(1, x);
    for (int j = 0; j < 9; ++j) place(2, j + 0.5f);
    for (int j = 0; j < 10; ++j) place(3, (float)j);
    addStock(3.4f * step, 3.4f);
    addWaste(4.6f * step, 3.4f);
    piles[waste].pick = Pick::None;
    auto d = shuffled(1);
    for (int k = 0; k < 28; ++k) put(k, d, 1, row_[k] == 3);
    put(stock, d, (int)d.size(), false);
    Game::deal();
    layoutW = 9 * step + 1;
    layoutH = 3.4f + CARD_H;
  }

 private:
  bool covered(int k) const {
    for (int j = 0; j < 28; ++j)
      if (row_[j] == row_[k] + 1 && std::abs(x_[j] - x_[k]) < 0.6f && !piles[j].cards.empty()) return true;
    return false;
  }
  std::vector<int> row_;
  std::vector<float> x_;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch2(std::vector<GameInfo>& list) {
  list.push_back({L"Baker's Game", make<BakersGame>});
  list.push_back({L"Easthaven", make<Easthaven>});
  list.push_back({L"Fortress", make<Fortress>});
  list.push_back({L"King Albert", make<KingAlbert>});
  list.push_back({L"Seahaven Towers", make<Seahaven>});
  list.push_back({L"Spiderette", make<Spiderette>});
  list.push_back({L"Streets and Alleys", make<StreetsAndAlleys>});
  list.push_back({L"Thumb and Pouch", make<ThumbAndPouch>});
  list.push_back({L"Triple Peaks", make<TriplePeaks>});
  list.push_back({L"Whitehead", make<Whitehead>});
}

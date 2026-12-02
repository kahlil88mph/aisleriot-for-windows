// Sixth batch of games (rules checked against AisleRiot's own help pages
// and rule files).
#include <algorithm>
#include <cstdlib>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

// ---------------------------------------------------------------------- Agnes
class Agnes : public Game {
 public:
  const wchar_t* name() const override { return L"Agnes"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"The foundations are built up in suit from the rank of the first card dealt there, wrapping "
           L"from King to Ace; the others must start with that same rank. Build the tableau down in the "
           L"same color (red on red, black on black). Runs in sequence and of one color can be moved "
           L"together. Empty piles are only filled by the next deal. Click the stock to deal one card onto "
           L"every pile; there is no redeal.";
  }
  bool canDeal() const override { return !piles[stock].cards.empty(); }
  void deal() override {
    for (int i = 0; i < 7 && !piles[stock].cards.empty(); ++i) moveTop(stock, T + i, true);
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
      int t = addTableau(i * SX, ROW2, Build::Down, SuitRule::Color, Empty::None, Pick::Sequence);
      piles[t].wrap = true;
    }
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) {
      put(T + i, d, i, false);
      put(T + i, d, 1, true);
    }
    put(1, d, 1, true);
    vars[1] = piles[1].cards[0].rank;
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
  }

 private:
  static constexpr int T = 5;
};

// --------------------------------------------------------- Australian Patience
class AustralianPatience : public Game {
 public:
  const wchar_t* name() const override { return L"Australian Patience"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"Build the tableau down in the same suit. Any card can be moved together with all the cards on "
           L"top of it, as long as it goes onto the next higher card of its suit. Only a King can fill an "
           L"empty pile. Click the stock to turn one card; there is no redeal.";
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation((3 + j) * SX, 0);
    for (int i = 0; i < 7; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Same, Empty::King, Pick::AnyUp);
    auto d = shuffled(1);
    for (int i = 0; i < 7; ++i) put(6 + i, d, 4, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 16 * 0.27f;
  }
};

// ----------------------------------------------------------------- Bear River
class BearRiver : public Game {
 public:
  const wchar_t* name() const override { return L"Bear River"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"The foundations are built up in suit from the rank of the first card dealt there, wrapping "
           L"from King to Ace; the others must start with that same rank. The top card of a tableau pile "
           L"can be moved onto another pile if it is the same suit and one rank higher or lower (King and "
           L"Ace are next to each other). No pile can hold more than three cards. An empty pile at the end "
           L"of a row (the ones dealt two cards) can be filled with any card; the other piles cannot be "
           L"refilled.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind == Kind::Tableau && piles[d].cards.size() >= 3) return false;
    return Game::canDrop(s, i, d);
  }

 protected:
  void setup() override {
    float w = 6 * 1.7f - 0.2f, fx = (w - (4 * SX - 0.15f)) / 2;
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(fx + j * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
      piles[f].pick = Pick::None;
    }
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 6; ++c) {
        int t = addTableau(c * 1.7f, ROW2 + r * 1.6f, Build::UpDown, SuitRule::Same,
                           c == 5 ? Empty::Any : Empty::None, Pick::Top, Fan::Right);
        piles[t].wrap = true;
      }
    auto d = shuffled(1);
    put(0, d, 1, true);
    vars[1] = piles[0].cards[0].rank;
    for (int k = 0; k < 18; ++k) put(4 + k, d, k % 6 == 5 ? 2 : 3, true);
    layoutW = w;
    layoutH = ROW2 + 2 * 1.6f + CARD_H;
  }
};

// --------------------------------------------------------------------- Carpet
class Carpet : public Game {
 public:
  const wchar_t* name() const override { return L"Carpet"; }
  const wchar_t* rules() const override {
    return L"Goal: build all four foundations up by suit from Ace to King.\n\n"
           L"The Aces start on the foundations. Every card in the twenty-card carpet is available, but "
           L"there is no building on it. A gap in the carpet is filled automatically from the waste, or "
           L"from the stock if the waste is empty. Click the stock to turn one card; there is no redeal.";
  }
  void settle() override {
    for (int k = G; k < G + 20; ++k) {
      if (!piles[k].cards.empty()) continue;
      if (!piles[waste].cards.empty())
        moveTop(waste, k, true);
      else if (!piles[stock].cards.empty())
        moveTop(stock, k, true);
    }
  }

 protected:
  void setup() override {
    addStock(0, 0);
    addWaste(0, 1.6f);
    for (int k = 0; k < 20; ++k)
      addTableau(1.4f + (k % 5) * SX, (k / 5) * 1.55f, Build::None, SuitRule::Any, Empty::None, Pick::Top, Fan::None);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(1.4f + 5 * SX + 0.3f, j * 1.55f);
      piles[f].pick = Pick::None;
    }
    auto d = shuffled(1);
    std::vector<Card> rest;
    int f = G + 20;
    for (Card c : d) {
      if (c.rank == 1) {
        c.up = true;
        piles[f++].cards.push_back(c);
      } else {
        rest.push_back(c);
      }
    }
    for (int k = 0; k < 20; ++k) put(G + k, rest, 1, true);
    put(stock, rest, (int)rest.size(), false);
    layoutW = 1.4f + 5 * SX + 1.3f - 0.15f + 0.15f;
    layoutH = 3 * 1.55f + CARD_H;
  }

 private:
  static constexpr int G = 2;
};

// ----------------------------------------------------------------- Chessboard
class Chessboard : public Game {
 public:
  const wchar_t* name() const override { return L"Chessboard"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations.\n\n"
           L"Start the first foundation with any card you like; the others must start with the same rank. "
           L"Foundations are built up in suit, wrapping from King to Ace. Build the tableau up or down in "
           L"the same suit (King and Ace are next to each other), one card at a time. Any card can fill an "
           L"empty pile.";
  }
  bool canDrop(int s, int i, int d) const override {
    if (piles[d].kind == Kind::Foundation && piles[d].cards.empty() && base() == 0)
      return s != d && i == (int)piles[s].cards.size() - 1 && canPick(s, i);
    return Game::canDrop(s, i, d);
  }
  void applyMove(const Move& m) override {
    if (piles[m.dst].kind == Kind::Foundation && base() == 0) vars[1] = piles[m.src].cards[m.idx].rank;
    Game::applyMove(m);
  }
  std::wstring info() const override {
    return base() ? L"Foundations start at " + std::wstring(RANKS6[base()]) : L"Choose a foundation starting card";
  }

 protected:
  void setup() override {
    float w = 10 * SX - 0.15f, fx = (w - (4 * SX - 0.15f)) / 2;
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(fx + j * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 10; ++i) {
      int t = addTableau(i * SX, ROW2, Build::UpDown, SuitRule::Same, Empty::Any, Pick::Top);
      piles[t].wrap = true;
    }
    auto d = shuffled(1);
    for (int i = 0; i < 10; ++i) put(4 + i, d, i < 2 ? 6 : 5, true);
    layoutW = w;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }

 private:
  static constexpr const wchar_t* RANKS6[14] = {L"", L"Ace", L"2", L"3", L"4", L"5", L"6", L"7",
                                                L"8", L"9", L"10", L"Jack", L"Queen", L"King"};
};

// --------------------------------------------------------------- Diamond Mine
class DiamondMine : public Game {
 public:
  const wchar_t* name() const override { return L"Diamond Mine"; }
  const wchar_t* rules() const override {
    return L"Goal: put all thirteen diamonds on the foundation, and sort every other suit into a "
           L"single pile running from King down to Ace.\n\n"
           L"The diamond foundation can start with any diamond and is built up, wrapping from King to Ace. "
           L"Other cards are built down regardless of suit, and runs can be moved together. Diamonds can "
           L"only be moved to the foundation, and nothing can be put on a diamond. Any card or run except a "
           L"diamond can fill an empty pile.";
  }
  bool canPick(int p, int i) const override {
    if (!Game::canPick(p, i)) return false;
    const auto& c = piles[p].cards;
    if (c[i].suit == DIAMONDS) return i == (int)c.size() - 1;
    for (int k = i; k < (int)c.size(); ++k)
      if (c[k].suit == DIAMONDS) return false;
    return true;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    const Card& c = piles[s].cards[i];
    const auto& dc = piles[d].cards;
    if (d == F) {
      if (c.suit != DIAMONDS || i != (int)piles[s].cards.size() - 1) return false;
      return dc.empty() || c.rank == dc.back().rank % 13 + 1;
    }
    if (c.suit == DIAMONDS || (!dc.empty() && dc.back().suit == DIAMONDS)) return false;
    return Game::canDrop(s, i, d);
  }
  bool won() const override {
    if (piles[F].cards.size() != 13) return false;
    for (int t = 1; t <= 13; ++t) {
      const auto& c = piles[t].cards;
      if (c.empty()) continue;
      if (c.size() != 13) return false;
      for (int k = 0; k < 13; ++k)
        if (!c[k].up || c[k].rank != 13 - k || c[k].suit != c[0].suit) return false;
    }
    return true;
  }

 protected:
  void setup() override {
    float w = 13 * SX - 0.15f;
    Pile f = mk(Kind::Foundation, (w - 1) / 2, 0);
    f.pick = Pick::None;
    add(f);
    for (int i = 0; i < 13; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 13; ++i) {
      put(1 + i, d, 3, false);
      put(1 + i, d, 1, true);
    }
    layoutW = w;
    layoutH = ROW2 + CARD_H + 14 * 0.27f;
  }

 private:
  static constexpr int F = 0, DIAMONDS = 1;
};

// ------------------------------------------------------------------- Doublets
class Doublets : public Game {
 public:
  const wchar_t* name() const override { return L"Doublets"; }
  const wchar_t* rules() const override {
    return L"Goal: build 48 cards onto the foundation by doubling.\n\n"
           L"Each card played on the foundation must be twice the value of the card below it, regardless "
           L"of suit, subtracting 13 when the total goes above 13 (Jack = 11, Queen = 12). The sequence "
           L"runs A 2 4 8 3 6 Q J 9 5 10 7 and repeats. Kings are never used. The seven reserve spaces "
           L"each hold one card and are refilled automatically from the waste, or from the stock when the "
           L"waste is empty; a King that lands in a reserve space blocks it. Click the stock to turn one "
           L"card; you can go through the stock three times.";
  }
  bool canPick(int p, int i) const override {
    return Game::canPick(p, i) && piles[p].cards[i].rank != 13;
  }
  bool canDrop(int s, int i, int d) const override {
    if (d != F || s == d || !canPick(s, i) || i != (int)piles[s].cards.size() - 1) return false;
    return piles[s].cards[i].rank == piles[F].cards.back().rank * 2 % 13;
  }
  void settle() override {
    for (int r : RES) {
      if (!piles[r].cards.empty()) continue;
      if (!piles[waste].cards.empty())
        moveTop(waste, r, true);
      else if (!piles[stock].cards.empty())
        moveTop(stock, r, true);
    }
  }
  bool won() const override { return piles[F].cards.size() >= 48; }
  std::wstring info() const override {
    static const wchar_t* names[14] = {L"", L"A", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"10", L"J", L"Q", L"K"};
    return L"Next: " + std::wstring(names[piles[F].cards.back().rank * 2 % 13]) + L"    " + Game::info();
  }

 protected:
  void setup() override {
    vars[0] = 2;
    addStock(0, 0);
    addWaste(SX, 0);
    const float ax = 2.45f;
    for (int k = 0; k < 8; ++k) {
      static const float pos[8][2] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};
      Pile p = mk(k == 6 ? Kind::Foundation : Kind::Reserve, ax + pos[k][0] * SX, pos[k][1] * 1.6f);
      p.pick = k == 6 ? Pick::None : Pick::Top;
      p.flip = false;
      add(p);
    }
    auto d = shuffled(1);  // deal from the back; "bottom of the deck" is the front
    for (int k = 2; k < 10; ++k) {
      while (d.back().rank == 13) {
        Card c = d.back();
        d.pop_back();
        d.insert(d.begin(), c);
      }
      put(k, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = ax + 3 * SX - 0.15f;
    layoutH = 2 * 1.6f + CARD_H;
  }

 private:
  static constexpr int F = 8;
  static constexpr int RES[7] = {2, 3, 4, 5, 6, 7, 9};
};

// ------------------------------------------------------------------ Escalator
class Escalator : public Game {
 public:
  const wchar_t* name() const override { return L"Escalator"; }
  const wchar_t* rules() const override {
    return L"Goal: move every card in the pyramid onto the waste pile.\n\n"
           L"The pyramid is dealt face up. Click (or drag) an exposed card to play it on the waste if it is "
           L"one rank higher or lower, regardless of suit; a King and an Ace are next to each other. When "
           L"you are stuck, click the stock to turn a new card. There is no redeal.";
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
  void settle() override {}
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
    for (int k = 0; k < 28; ++k) put(k, d, 1, true);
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

// ------------------------------------------------------------------- Glenwood
class Glenwood : public Game {
 public:
  const wchar_t* name() const override { return L"Glenwood"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the foundations.\n\n"
           L"First choose a starting card for the foundations by playing any reserve card to one; the other "
           L"foundations must start with the same rank. Foundations are built up in suit, wrapping from King "
           L"to Ace. Build the tableau down in alternating colors. A whole tableau pile can be moved onto "
           L"another pile, and its top card can be played to a foundation. Empty tableau piles are filled "
           L"from the reserves, or from the waste once all reserves are empty. Click the stock to turn one "
           L"card; there is one redeal.";
  }
  bool canPick(int p, int i) const override {
    if (!Game::canPick(p, i)) return false;
    if (piles[p].kind != Kind::Tableau) return true;
    return i == 0 || i == (int)piles[p].cards.size() - 1;
  }
  bool canDrop(int s, int i, int d) const override {
    if (s == d || !canPick(s, i)) return false;
    const Pile& sp = piles[s];
    const Pile& dp = piles[d];
    int n = (int)sp.cards.size() - i;
    if (dp.kind == Kind::Foundation) {
      if (n != 1) return false;
      if (base() == 0) return dp.cards.empty() && sp.kind == Kind::Reserve;
      return Game::canDrop(s, i, d);
    }
    if (dp.kind != Kind::Tableau) return false;
    if (sp.kind == Kind::Tableau && i != 0) return false;  // only whole piles move between piles
    if (dp.cards.empty()) {
      if (sp.kind == Kind::Reserve) return true;
      return sp.kind == Kind::Waste && reservesEmpty();
    }
    return Game::canDrop(s, i, d);
  }
  void applyMove(const Move& m) override {
    if (piles[m.dst].kind == Kind::Foundation && base() == 0) vars[1] = piles[m.src].cards[m.idx].rank;
    Game::applyMove(m);
  }

 protected:
  void setup() override {
    vars[0] = 1;
    addStock(0, 0);
    addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) {
      int f = addFoundation(2.5f + j * SX, 0);
      piles[f].empty = Empty::Base;
      piles[f].wrap = true;
      piles[f].pick = Pick::None;
    }
    for (int r = 0; r < 4; ++r) {
      Pile p = mk(Kind::Reserve, 0, ROW2 + r * 1.6f, Fan::Right);
      p.pick = Pick::Top;
      add(p);
    }
    for (int i = 0; i < 4; ++i) {
      int t = addTableau(2.5f + i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
      piles[t].wrap = true;
    }
    auto d = shuffled(1);
    for (int r = 0; r < 4; ++r) put(6 + r, d, 3, true);
    for (int i = 0; i < 4; ++i) put(10 + i, d, 1, true);
    put(stock, d, (int)d.size(), false);
    layoutW = 2.5f + 4 * SX - 0.15f;
    layoutH = ROW2 + 3 * 1.6f + CARD_H;
  }

 private:
  bool reservesEmpty() const {
    for (int r = 6; r < 10; ++r)
      if (!piles[r].cards.empty()) return false;
    return true;
  }
};

// ------------------------------------------------------------------ Gold Mine
class GoldMine : public Game {
 public:
  const wchar_t* name() const override { return L"Gold Mine"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"A Klondike variation where the seven tableau piles start empty. Build down in alternating "
           L"colors; runs can be moved together and any card can fill an empty pile. Cards can be moved "
           L"back off the foundations. Click the stock to turn three cards; there is only one pass.";
  }

 protected:
  void setup() override {
    draw = 3;
    addStock(0, 0);
    addWaste(SX, 0, Fan::Right, 3);
    for (int j = 0; j < 4; ++j) addFoundation((3 + j) * SX, 0);
    for (int i = 0; i < 7; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    put(stock, d, (int)d.size(), false);
    layoutW = 7 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 13 * 0.27f;
  }
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch6(std::vector<GameInfo>& list) {
  list.push_back({L"Agnes", make<Agnes>});
  list.push_back({L"Australian Patience", make<AustralianPatience>});
  list.push_back({L"Bear River", make<BearRiver>});
  list.push_back({L"Carpet", make<Carpet>});
  list.push_back({L"Chessboard", make<Chessboard>});
  list.push_back({L"Diamond Mine", make<DiamondMine>});
  list.push_back({L"Doublets", make<Doublets>});
  list.push_back({L"Escalator", make<Escalator>});
  list.push_back({L"Glenwood", make<Glenwood>});
  list.push_back({L"Gold Mine", make<GoldMine>});
}

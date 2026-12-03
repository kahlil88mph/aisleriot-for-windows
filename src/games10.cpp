// Klondike, FreeCell and Spider, with the variations GNOME AisleRiot offers
// as game options.
#include <algorithm>

#include "games.h"

namespace {

constexpr float SX = 1.15f;
constexpr float ROW2 = 1.75f;

// ------------------------------------------------------------------- Klondike
// Options, in AisleRiot's order. The default is single card deals.
enum { K_THREE, K_SINGLE, K_NO_REDEAL, K_UNLIMITED };

class Klondike : public Game {
 public:
  const wchar_t* name() const override { return L"Klondike"; }
  std::vector<const wchar_t*> optionNames() const override {
    return {L"Three card deals", L"Single card deals", L"No redeals", L"Unlimited redeals"};
  }
  int defaultOption() const override { return K_SINGLE; }
  const wchar_t* rules() const override {
    switch (option) {
      case K_THREE:
        return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
               L"Build the tableau down in alternating colors. Runs can be moved together, and only a King "
               L"or a run starting with a King can fill an empty pile. Click the stock to turn three cards "
               L"at a time; only the top card of the waste can be played. You can go through the stock as "
               L"often as you like.";
      case K_NO_REDEAL:
        return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
               L"Build the tableau down in alternating colors. Runs can be moved together, and only a King "
               L"or a run starting with a King can fill an empty pile. Click the stock to turn one card; "
               L"there is only one pass through the stock.";
      case K_UNLIMITED:
        return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
               L"Build the tableau down in alternating colors. Runs can be moved together, and only a King "
               L"or a run starting with a King can fill an empty pile. Click the stock to turn one card. "
               L"You can go through the stock as often as you like.";
      default:
        return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
               L"Build the tableau down in alternating colors. Runs can be moved together, and only a King "
               L"or a run starting with a King can fill an empty pile. Click the stock to turn one card. "
               L"When the stock is empty, click it to turn the waste over; you can do this twice.";
    }
  }

 protected:
  void setup() override {
    draw = option == K_THREE ? 3 : 1;
    vars[0] = option == K_SINGLE ? 2 : option == K_NO_REDEAL ? 0 : -1;
    addStock(0, 0);
    if (draw == 3)
      addWaste(SX, 0, Fan::Right, 3);
    else
      addWaste(SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation((3 + j) * SX, 0);
    for (int i = 0; i < 7; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::King, Pick::Sequence);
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
  static constexpr int TAB = 6;
};

// ------------------------------------------------------------------- FreeCell
class FreeCell : public Game {
 public:
  const wchar_t* name() const override { return L"FreeCell"; }
  const wchar_t* rules() const override {
    return L"Goal: move all the cards to the four foundations, building up by suit from Ace to King.\n\n"
           L"All cards are dealt face up. Build the tableau down in alternating colors. The four free "
           L"cells each hold one card, and any card can fill an empty pile. You can move a run when there "
           L"are enough free cells and empty piles to move it one card at a time.";
  }
  int maxMove(int, int d) const override { return freeCellMax(d, true); }

 protected:
  void setup() override {
    for (int j = 0; j < 4; ++j) addCell(j * SX, 0);
    for (int j = 0; j < 4; ++j) addFoundation(4 * SX + 0.2f + j * SX, 0);
    for (int i = 0; i < 8; ++i) addTableau(i * SX, ROW2, Build::Down, SuitRule::Alt, Empty::Any, Pick::Sequence);
    auto d = shuffled(1);
    for (int i = 0; i < 8; ++i) put(8 + i, d, i < 4 ? 7 : 6, true);
    layoutW = 8 * SX + 0.05f;
    layoutH = ROW2 + CARD_H + 18 * 0.27f;
  }
};

// --------------------------------------------------------------------- Spider
enum { S_FOUR, S_TWO, S_ONE };

class Spider : public Game {
 public:
  const wchar_t* name() const override { return L"Spider"; }
  std::vector<const wchar_t*> optionNames() const override { return {L"Four Suits", L"Two Suits", L"One Suit"}; }
  const wchar_t* rules() const override {
    return L"Played with two decks. Goal: assemble eight runs from King down to Ace, each in a single "
           L"suit.\n\n"
           L"Build the ten piles down regardless of suit, but only runs of a single suit can be moved "
           L"together. Any card or run can fill an empty pile. Completed runs are removed automatically. "
           L"Click the stock to deal one card onto every pile; all piles must be filled before you deal.\n\n"
           L"Game > Options sets how many suits are used: four, two (hearts and spades) or one (spades), "
           L"which makes the game easier.";
  }
  bool canDeal() const override {
    if (piles[stock].cards.empty()) return false;
    for (int i = 0; i < 10; ++i)
      if (piles[TAB + i].cards.empty()) return false;
    return true;
  }
  void deal() override {
    for (int i = 0; i < 10 && !piles[stock].cards.empty(); ++i) moveTop(stock, TAB + i, true);
  }
  void settle() override {
    Game::settle();
    removeRuns();
  }

 protected:
  void setup() override {
    addStock(0, 0);
    for (int j = 0; j < 8; ++j) {
      int f = addFoundation(2 * SX + j * SX, 0);
      piles[f].build = Build::None;
      piles[f].empty = Empty::None;
      piles[f].pick = Pick::None;
    }
    for (int i = 0; i < 10; ++i) {
      int t = addTableau(i * SX, ROW2, Build::Down, SuitRule::Any, Empty::Any, Pick::Sequence);
      piles[t].seqSuit = (int)SuitRule::Same;
    }
    auto d = shuffled(2);
    if (option != S_FOUR) {
      // Same 104 cards in fewer suits: hearts and spades, or spades alone.
      // Re-suit before shuffling again so each rank still appears 8 times.
      std::sort(d.begin(), d.end(), [](const Card& a, const Card& b) {
        return a.rank != b.rank ? a.rank < b.rank : a.suit < b.suit;
      });
      for (size_t k = 0; k < d.size(); ++k) d[k].suit = (int8_t)(option == S_ONE || k % 2 ? 3 : 2);
      for (int i = (int)d.size() - 1; i > 0; --i) std::swap(d[i], d[rng.below(i + 1)]);
      expect.assign(52, 0);
      for (auto& c : d) ++expect[c.suit * 13 + c.rank - 1];
    }
    for (int i = 0; i < 10; ++i) {
      put(TAB + i, d, i % 3 == 0 ? 5 : 4, false);
      put(TAB + i, d, 1, true);
    }
    put(stock, d, (int)d.size(), false);
    layoutW = 10 * SX - 0.15f;
    layoutH = ROW2 + CARD_H + 22 * 0.27f;
  }

 private:
  static constexpr int TAB = 9;
};

template <class T>
std::unique_ptr<Game> make() {
  return std::unique_ptr<Game>(new T);
}

}  // namespace

void addBatch10(std::vector<GameInfo>& list) {
  list.push_back({L"FreeCell", make<FreeCell>});
  list.push_back({L"Klondike", make<Klondike>});
  list.push_back({L"Spider", make<Spider>});
}

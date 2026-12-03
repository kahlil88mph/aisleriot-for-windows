// Card-game engine: piles with declarative build rules, plus virtual hooks
// for games whose rules don't fit the generic model.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

constexpr float CARD_H = 1.4f;  // card height, in card widths

struct Card {
  int8_t rank = 0;  // 1 = Ace ... 13 = King, 14 = Joker (suit 0 black, 2 red)
  int8_t suit = 0;  // 0 clubs, 1 diamonds, 2 hearts, 3 spades
  bool up = false;
  bool red() const { return suit == 1 || suit == 2; }
};

enum class Kind { Stock, Waste, Foundation, Tableau, Cell, Reserve };
enum class Fan { None, Down, Right };
enum class Build { None, Down, Up, UpDown, Any };
enum class SuitRule { Any, Same, Alt, NotSame, Color };
enum class Empty { Any, King, None, Ace, Base };
enum class Pick { None, Top, Sequence, AnyUp };

struct Pile {
  Kind kind = Kind::Tableau;
  float x = 0, y = 0;  // layout position, in card widths
  Fan fan = Fan::None;
  Build build = Build::None;  // what may be placed on the top card
  SuitRule suit = SuitRule::Any;
  int seqSuit = -1;  // Pick::Sequence: suit rule for runs, if not `suit` (a SuitRule value)
  Empty empty = Empty::Any;  // what may be placed on the empty pile
  Pick pick = Pick::None;    // which cards may be picked up
  bool wrap = false;         // King and Ace are adjacent
  bool flip = true;          // turn an exposed face-down top card up
  bool slotVisible = true;   // draw a placeholder when empty
  int showLimit = 0;         // Fan::Right only: fan just the top N cards
  std::vector<Card> cards;
};

struct Move {
  int src = -1, idx = -1, dst = -1;
};

class Rng {
 public:
  explicit Rng(uint64_t seed = 1) : s_(seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
  uint32_t next() {
    s_ ^= s_ << 13;
    s_ ^= s_ >> 7;
    s_ ^= s_ << 17;
    return (uint32_t)(s_ >> 32);
  }
  int below(int n) { return (int)(next() % (uint32_t)n); }

 private:
  uint64_t s_;
};

struct Snapshot {
  std::vector<std::vector<Card>> cards;
  std::vector<int> vars;
};

class Game {
 public:
  virtual ~Game() = default;
  virtual const wchar_t* name() const = 0;
  virtual const wchar_t* rules() const = 0;
  // Variations offered under Game > Options (one of them is chosen); empty if none.
  virtual std::vector<const wchar_t*> optionNames() const { return {}; }
  virtual int defaultOption() const { return 0; }

  void newDeal(uint32_t seed);

  virtual bool canPick(int p, int i) const;
  virtual bool canDrop(int src, int i, int dst) const;
  virtual void applyMove(const Move& m);
  virtual bool canDeal() const;  // clicking the stock would do something
  virtual void deal();
  virtual bool click(int p, int i);  // single-click action; true if it changed
  virtual void settle();             // after every change
  virtual bool won() const;
  virtual int maxMove(int src, int dst) const;
  virtual std::wstring info() const;

  bool accepts(int dst, const Card& c, int n) const;
  bool follows(const Pile& p, const Card& lo, const Card& hi) const { return follows(p, p.suit, lo, hi); }
  bool follows(const Pile& p, SuitRule suit, const Card& lo, const Card& hi) const;
  int foundationFor(int src) const;
  std::vector<Move> hintMoves() const;  // non-pointless moves, best first
  bool hasMoves() const { return canDeal() || !hintMoves().empty(); }
  int base() const { return vars[1]; }

  Snapshot save() const;
  void restore(const Snapshot& s);
  uint64_t hash() const;
  std::vector<uint8_t> serialize() const;
  bool deserialize(const std::vector<uint8_t>& d);
  bool checkCards(std::wstring* err) const;

  std::vector<Pile> piles;
  std::vector<int> vars;  // [0] redeals left (-1 = unlimited), [1] base rank, rest per game
  uint32_t seed = 0;
  int option = 0;  // index into optionNames(); set before newDeal()
  std::vector<int> expect;  // how many of each of the 52 cards the deal holds
  int stock = -1, waste = -1;
  int draw = 1;
  int deckCards = 52;
  float layoutW = 8, layoutH = 5;  // in card widths
  bool singleCardGaps = false;     // moving a lone card into an empty pile is meaningful (Gaps)

 protected:
  virtual void setup() = 0;
  Rng rng;
  int add(const Pile& p);
  Pile mk(Kind k, float x, float y, Fan f = Fan::None) const;
  int addFoundation(float x, float y);
  int addTableau(float x, float y, Build b, SuitRule s, Empty e, Pick k, Fan f = Fan::Down);
  int addStock(float x, float y);
  int addWaste(float x, float y, Fan f = Fan::None, int show = 0);
  int addCell(float x, float y);
  std::vector<Card> shuffled(int decks, int jokers = 0);
  void put(int p, std::vector<Card>& deck, int n, bool up);
  void moveTop(int from, int to, bool up);
  int count(Kind k) const;
  // Largest run that can be moved one card at a time through empty free
  // cells (and empty tableau piles, if they accept any card).
  int freeCellMax(int dst, bool emptyPilesHelp) const;
  // Move any complete King-to-Ace same-suit run on a tableau pile to an
  // empty foundation (Spider-style games).
  void removeRuns();
};

// One step of a simple greedy player (used by the self-test).
bool greedyStep(Game& g, std::unordered_set<uint64_t>& seen);

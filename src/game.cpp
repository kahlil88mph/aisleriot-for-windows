#include "game.h"

#include <algorithm>

void Game::newDeal(uint32_t s) {
  seed = s;
  rng = Rng(s);
  piles.clear();
  vars.assign(8, 0);
  stock = waste = -1;
  draw = 1;
  deckCards = 52;
  expect.assign(52, 1);
  setup();
  settle();
}

int Game::add(const Pile& p) {
  piles.push_back(p);
  return (int)piles.size() - 1;
}

Pile Game::mk(Kind k, float x, float y, Fan f) const {
  Pile p;
  p.kind = k;
  p.x = x;
  p.y = y;
  p.fan = f;
  return p;
}

int Game::addFoundation(float x, float y) {
  Pile p = mk(Kind::Foundation, x, y);
  p.build = Build::Up;
  p.suit = SuitRule::Same;
  p.empty = Empty::Ace;
  p.pick = Pick::Top;
  return add(p);
}

int Game::addTableau(float x, float y, Build b, SuitRule s, Empty e, Pick k, Fan f) {
  Pile p = mk(Kind::Tableau, x, y, f);
  p.build = b;
  p.suit = s;
  p.empty = e;
  p.pick = k;
  return add(p);
}

int Game::addStock(float x, float y) {
  stock = add(mk(Kind::Stock, x, y));
  return stock;
}

int Game::addWaste(float x, float y, Fan f, int show) {
  Pile p = mk(Kind::Waste, x, y, f);
  p.pick = Pick::Top;
  p.showLimit = show;
  waste = add(p);
  return waste;
}

int Game::addCell(float x, float y) {
  Pile p = mk(Kind::Cell, x, y);
  p.pick = Pick::Top;
  return add(p);
}

std::vector<Card> Game::shuffled(int decks, int jokers) {
  std::vector<Card> d;
  for (int k = 0; k < decks; ++k)
    for (int s = 0; s < 4; ++s)
      for (int r = 1; r <= 13; ++r) {
        Card c;
        c.rank = (int8_t)r;
        c.suit = (int8_t)s;
        d.push_back(c);
      }
  for (int j = 0; j < jokers; ++j) {
    Card c;
    c.rank = 14;
    c.suit = (int8_t)(j % 2 ? 2 : 0);
    d.push_back(c);
  }
  for (int i = (int)d.size() - 1; i > 0; --i) std::swap(d[i], d[rng.below(i + 1)]);
  deckCards = (int)d.size();
  expect.assign(52, decks);
  return d;
}

void Game::put(int p, std::vector<Card>& deck, int n, bool up) {
  for (int k = 0; k < n && !deck.empty(); ++k) {
    Card c = deck.back();
    deck.pop_back();
    c.up = up;
    piles[p].cards.push_back(c);
  }
}

void Game::moveTop(int from, int to, bool up) {
  Card c = piles[from].cards.back();
  piles[from].cards.pop_back();
  c.up = up;
  piles[to].cards.push_back(c);
}

int Game::count(Kind k) const {
  int n = 0;
  for (auto& p : piles)
    if (p.kind == k) n += (int)p.cards.size();
  return n;
}

int Game::freeCellMax(int dst, bool emptyPilesHelp) const {
  int cells = 0, empties = 0;
  for (int k = 0; k < (int)piles.size(); ++k) {
    if (!piles[k].cards.empty()) continue;
    if (piles[k].kind == Kind::Cell) ++cells;
    if (emptyPilesHelp && k != dst && piles[k].kind == Kind::Tableau) ++empties;
  }
  return (cells + 1) << std::min(empties, 8);
}

void Game::removeRuns() {
  for (int t = 0; t < (int)piles.size(); ++t) {
    if (piles[t].kind != Kind::Tableau) continue;
    const auto& c = piles[t].cards;
    int n = (int)c.size();
    if (n < 13) continue;
    bool run = true;
    for (int k = 0; k < 13 && run; ++k) {
      const Card& x = c[n - 13 + k];
      run = x.up && x.rank == 13 - k && x.suit == c[n - 13].suit;
    }
    if (!run) continue;
    for (int f = 0; f < (int)piles.size(); ++f)
      if (piles[f].kind == Kind::Foundation && piles[f].cards.empty()) {
        applyMove({t, n - 13, f});
        break;
      }
  }
  Game::settle();
}

bool Game::follows(const Pile& p, SuitRule suit, const Card& lo, const Card& hi) const {
  bool down = hi.rank == lo.rank - 1 || (p.wrap && lo.rank == 1 && hi.rank == 13);
  bool up = hi.rank == lo.rank + 1 || (p.wrap && lo.rank == 13 && hi.rank == 1);
  bool ok = false;
  switch (p.build) {
    case Build::None: return false;
    case Build::Down: ok = down; break;
    case Build::Up: ok = up; break;
    case Build::UpDown: ok = up || down; break;
    case Build::Any: ok = true; break;
  }
  if (!ok) return false;
  switch (suit) {
    case SuitRule::Any: return true;
    case SuitRule::Same: return lo.suit == hi.suit;
    case SuitRule::Alt: return lo.red() != hi.red();
    case SuitRule::NotSame: return lo.suit != hi.suit;
    case SuitRule::Color: return lo.red() == hi.red();
  }
  return true;
}

bool Game::canPick(int pi, int i) const {
  const Pile& p = piles[pi];
  int n = (int)p.cards.size();
  if (i < 0 || i >= n || !p.cards[i].up) return false;
  switch (p.pick) {
    case Pick::None: return false;
    case Pick::Top: return i == n - 1;
    case Pick::AnyUp:
      for (int k = i; k < n; ++k)
        if (!p.cards[k].up) return false;
      return true;
    case Pick::Sequence: {
      SuitRule sr = p.seqSuit >= 0 ? (SuitRule)p.seqSuit : p.suit;
      for (int k = i; k < n - 1; ++k)
        if (!p.cards[k + 1].up || !follows(p, sr, p.cards[k], p.cards[k + 1])) return false;
      return true;
    }
  }
  return false;
}

bool Game::accepts(int d, const Card& c, int n) const {
  const Pile& dst = piles[d];
  switch (dst.kind) {
    case Kind::Stock:
    case Kind::Waste:
    case Kind::Reserve: return false;
    case Kind::Cell: return n == 1 && dst.cards.empty();
    case Kind::Foundation:
      if (n != 1) return false;
      break;
    case Kind::Tableau: break;
  }
  if (dst.cards.empty()) {
    switch (dst.empty) {
      case Empty::Any: return true;
      case Empty::None: return false;
      case Empty::King: return c.rank == 13;
      case Empty::Ace: return c.rank == 1;
      case Empty::Base: return c.rank == base();
    }
  }
  if (!dst.cards.back().up) return false;
  return follows(dst, dst.cards.back(), c);
}

bool Game::canDrop(int s, int i, int d) const {
  if (s == d || d < 0) return false;
  int n = (int)piles[s].cards.size() - i;
  if (n <= 0) return false;
  if (piles[d].kind == Kind::Tableau && n > maxMove(s, d)) return false;
  return accepts(d, piles[s].cards[i], n);
}

void Game::applyMove(const Move& m) {
  auto& s = piles[m.src].cards;
  auto& d = piles[m.dst].cards;
  d.insert(d.end(), s.begin() + m.idx, s.end());
  s.erase(s.begin() + m.idx, s.end());
}

bool Game::canDeal() const {
  if (stock < 0) return false;
  if (!piles[stock].cards.empty()) return true;
  return waste >= 0 && !piles[waste].cards.empty() && vars[0] != 0;
}

void Game::deal() {
  if (stock < 0) return;
  auto& st = piles[stock].cards;
  if (!st.empty()) {
    for (int k = 0; k < draw && !st.empty(); ++k) moveTop(stock, waste, true);
    return;
  }
  if (waste < 0 || piles[waste].cards.empty() || vars[0] == 0) return;
  while (!piles[waste].cards.empty()) moveTop(waste, stock, false);
  if (vars[0] > 0) --vars[0];
}

bool Game::click(int, int) { return false; }

void Game::settle() {
  for (auto& p : piles)
    if ((p.kind == Kind::Tableau || p.kind == Kind::Reserve) && p.flip && !p.cards.empty())
      p.cards.back().up = true;
}

bool Game::won() const { return count(Kind::Foundation) == deckCards; }

int Game::maxMove(int, int) const { return 1000; }

std::wstring Game::info() const {
  std::wstring s;
  if (stock >= 0) s = L"Stock: " + std::to_wstring(piles[stock].cards.size());
  if (stock >= 0 && waste >= 0 && vars[0] > 0) s += L"    Redeals left: " + std::to_wstring(vars[0]);
  return s;
}

int Game::foundationFor(int src) const {
  const Pile& s = piles[src];
  if (s.cards.empty() || s.kind == Kind::Foundation) return -1;
  int i = (int)s.cards.size() - 1;
  if (!canPick(src, i)) return -1;
  for (int f = 0; f < (int)piles.size(); ++f)
    if (piles[f].kind == Kind::Foundation && canDrop(src, i, f)) return f;
  return -1;
}

std::vector<Move> Game::hintMoves() const {
  std::vector<std::pair<int, Move>> found;
  int np = (int)piles.size();
  for (int s = 0; s < np; ++s) {
    const Pile& sp = piles[s];
    if (sp.kind == Kind::Foundation) continue;
    for (int i = 0; i < (int)sp.cards.size(); ++i) {
      if (!canPick(s, i)) continue;
      for (int d = 0; d < np; ++d) {
        if (!canDrop(s, i, d)) continue;
        const Pile& dp = piles[d];
        if (sp.kind == Kind::Cell && dp.kind == Kind::Cell) continue;
        if (!singleCardGaps && dp.cards.empty() && i == 0 && dp.kind == sp.kind) continue;  // whole pile to an empty one
        int pri = 3;
        if (dp.kind == Kind::Foundation || dp.kind == Kind::Waste)
          pri = 0;
        else if (sp.kind == Kind::Tableau && i > 0 && !sp.cards[i - 1].up)
          pri = 1;
        else if (sp.kind != Kind::Tableau && dp.kind == Kind::Tableau)
          pri = 2;
        else if (sp.kind == Kind::Tableau && i == 0)
          pri = 2;
        else if (dp.kind == Kind::Cell)
          pri = 4;
        else if (sp.kind == Kind::Tableau && i > 0 && sp.cards[i - 1].up &&
                 follows(sp, sp.cards[i - 1], sp.cards[i]))
          pri = 5;  // already sits on a valid card
        found.push_back({pri, Move{s, i, d}});
      }
    }
  }
  std::stable_sort(found.begin(), found.end(),
                   [](const std::pair<int, Move>& a, const std::pair<int, Move>& b) { return a.first < b.first; });
  std::vector<Move> out;
  for (auto& f : found) out.push_back(f.second);
  return out;
}

Snapshot Game::save() const {
  Snapshot s;
  for (auto& p : piles) s.cards.push_back(p.cards);
  s.vars = vars;
  return s;
}

void Game::restore(const Snapshot& s) {
  for (size_t i = 0; i < piles.size() && i < s.cards.size(); ++i) piles[i].cards = s.cards[i];
  vars = s.vars;
}

static uint8_t packCard(const Card& c) { return (uint8_t)(c.rank | (c.suit << 4) | (c.up ? 0x40 : 0)); }

uint64_t Game::hash() const {
  uint64_t h = 1469598103934665603ull;
  auto mix = [&h](uint64_t v) {
    h ^= v;
    h *= 1099511628211ull;
  };
  for (auto& p : piles) {
    mix(0xFFu);
    for (auto& c : p.cards) mix(packCard(c));
  }
  for (int v : vars) mix((uint64_t)(uint32_t)v + 0x100);
  return h;
}

std::vector<uint8_t> Game::serialize() const {
  std::vector<uint8_t> d;
  d.push_back((uint8_t)piles.size());
  for (auto& p : piles) {
    d.push_back((uint8_t)(p.cards.size() & 0xFF));
    d.push_back((uint8_t)(p.cards.size() >> 8));
    for (auto& c : p.cards) d.push_back(packCard(c));
  }
  d.push_back((uint8_t)vars.size());
  for (int v : vars)
    for (int b = 0; b < 4; ++b) d.push_back((uint8_t)((uint32_t)v >> (8 * b)));
  return d;
}

bool Game::deserialize(const std::vector<uint8_t>& d) {
  size_t at = 0;
  auto need = [&](size_t n) { return at + n <= d.size(); };
  if (!need(1) || d[at++] != piles.size()) return false;
  std::vector<std::vector<Card>> cards(piles.size());
  for (auto& pc : cards) {
    if (!need(2)) return false;
    size_t n = d[at] | (d[at + 1] << 8);
    at += 2;
    if (!need(n)) return false;
    for (size_t k = 0; k < n; ++k) {
      uint8_t b = d[at++];
      Card c;
      c.rank = (int8_t)(b & 0x0F);
      c.suit = (int8_t)((b >> 4) & 0x03);
      c.up = (b & 0x40) != 0;
      if (c.rank < 1 || c.rank > 14) return false;
      pc.push_back(c);
    }
  }
  if (!need(1)) return false;
  size_t nv = d[at++];
  if (nv != vars.size() || !need(nv * 4)) return false;
  std::vector<int> v(nv);
  for (auto& x : v) {
    uint32_t u = 0;
    for (int b = 0; b < 4; ++b) u |= (uint32_t)d[at++] << (8 * b);
    x = (int)u;
  }
  Snapshot s{cards, v};
  restore(s);
  std::wstring err;
  return checkCards(&err);
}

bool Game::checkCards(std::wstring* err) const {
  int counts[52] = {};
  int total = 0, jokers = 0;
  for (auto& p : piles)
    for (auto& c : p.cards) {
      if (c.rank < 1 || c.rank > 14 || c.suit < 0 || c.suit > 3) {
        if (err) *err = L"invalid card";
        return false;
      }
      if (c.rank == 14)
        ++jokers;
      else
        ++counts[c.suit * 13 + c.rank - 1];
      ++total;
    }
  if (jokers != deckCards % 52) {
    if (err) *err = L"joker count " + std::to_wstring(jokers);
    return false;
  }
  if (total != deckCards) {
    if (err) *err = L"card total " + std::to_wstring(total) + L" != " + std::to_wstring(deckCards);
    return false;
  }
  for (int k = 0; k < 52; ++k)
    if (counts[k] != expect[k]) {
      if (err) *err = L"card " + std::to_wstring(k) + L" appears " + std::to_wstring(counts[k]) + L" times";
      return false;
    }
  return true;
}

bool greedyStep(Game& g, std::unordered_set<uint64_t>& seen) {
  for (const Move& m : g.hintMoves()) {
    Snapshot s = g.save();
    g.applyMove(m);
    g.settle();
    if (seen.insert(g.hash()).second) return true;
    g.restore(s);
  }
  if (g.canDeal()) {
    Snapshot s = g.save();
    g.deal();
    g.settle();
    if (seen.insert(g.hash()).second) return true;
    g.restore(s);
  }
  return false;
}

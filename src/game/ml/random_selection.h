// The Random Selection Match: two squads drawn from the players of a few categories, then rounds in which the sides take a player from each other.
// Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

inline constexpr size_t kDrawnSquad = 24, kCategories = 4, kMostTradeRounds = 3;

// One of the four lines of a side: a team or the teams of a league, or a nationality. Neither: "Any".
struct Category {
  std::vector<uint32_t> teams;
  std::optional<int> country;
  bool any() const { return teams.empty() && !country; }
};
using Categories = std::array<Category, kCategories>;

// What the draw looks at.
struct Drawable {
  uint32_t player = 0, id = 0;
  int position = 0, rating = 0;              // registered; there
  std::array<uint8_t, 13> ability{};         // 0 to 2 for each position
};
using Pool = std::vector<Drawable>;
// Whom a side may be given: with nothing but "Any" everybody, otherwise those of the named lines; "Any" beside them adds nobody.
Pool random_pool(const World& w, const DevelopmentTables& t, const Categories& of);

// Which sides have too few players, counting that a player both may have goes to one of them only.
struct Shortage { bool home = false, away = false; };
Shortage too_few(const Pool& home, const Pool& away);

struct Chance {
  std::function<uint32_t(uint32_t)> below;   // 0 to one less, all equally likely
  std::function<float()> unit;               // 0 to below 1
};
// A place of a list of `n` by a normal distribution cut off at its two ends: `mean` and `spread` as parts of the list's length.
size_t normal_place(size_t n, float mean, float spread, float unit);

using Squad = std::vector<uint32_t>;         // players, in the order they were drawn
// None when the pools do not suffice (see too_few).
std::optional<std::array<Squad, 2>> draw_squads(Pool home, Pool away, const Chance& chance);
// By rating, the best first: as the trade shows a squad, and equal ones by their number; or equal ones as they were, as the result of the draw does.
enum class Equals : uint8_t { by_id, as_they_were };
void sort_by_rating(const World& w, const DevelopmentTables& t, Squad& squad, Equals equals);

// What a side settles in a round.
struct Trade { uint32_t target = 0, kept = 0, unwanted = 0; };   // of the other side; of his own, safe from the other; of his own, given in his place
// The computer's. The two teams have their formations and hold their squads.
Trade computer_trade(const World& w, const DevelopmentTables& t, const std::array<Team, 2>& teams, size_t side, const Chance& chance);

struct TradeResult {
  std::array<bool, 2> kept{};                // this side's protected player was the other's target
  std::array<uint32_t, 2> leaves{};          // who leaves this side
};
// The two change places in the lists.
TradeResult settle(const std::array<Trade, 2>& trades, std::array<Squad, 2>& squads);

// `base` with another squad, lined up by the program in its formation.
Team with_squad(const World& w, const DevelopmentTables& t, Team base, const Squad& squad);

}  // namespace pes::ml

// The club's money as the original's pages show it: the account of the season with what each line is made of, the budgets that take the bonuses, and the
// report on the month that was settled last. Amounts in the game's units.
// Read from the Windows binary (0x140B3E540, 0x140B660C0, 0x140B7B560, 0x140B800C0) and compared with captures: FINDINGS 2026-12-30 (the club's money).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

enum class AccountEntry : uint8_t { broadcasting, sponsors, fan_club, merchandise, gate, prizes, transfers, salaries };   // as the page lists them
inline constexpr size_t kAccountEntries = 8;
int64_t account_sum(const World& w, AccountEntry e);

struct AccountLine {
  int64_t amount = 0;
  std::optional<uint32_t> player;
  std::optional<int> competition;
  uint32_t remark = 0;   // a text of the game: how the player came or went, how far the club got; 0: none
};
std::vector<AccountLine> account_lines(const World& w, const MlTables& t, AccountEntry e);   // none for the first three
// What reaching `stage` (competition_place) is called in a competition: a text of the game, 0: none (0x1414CB890).
uint32_t place_text(const World& w, const MlTables& t, int competition, int stage);

enum class Budget : uint8_t { transfers, salaries };
inline constexpr size_t kBudgetChoices = 7;   // gate, merchandise, prizes, the owner's bonus, contract options received, favourites; contract options paid
std::array<Budget, kBudgetChoices> budget_choices(const World& w);
void set_budget_choices(World& w, const std::array<Budget, kBudgetChoices>& choices);   // user_finance.cpp

struct BudgetReport {
  struct Line { uint32_t text = 0; int32_t amount = 0; };
  struct Side { int32_t value = 0; int64_t difference = 0; std::vector<Line> lines; };
  World::Finance::Notice notice;
  int year = 0, month = 0;             // the settled one
  std::array<Side, 2> budgets;         // by Budget
};
bool budget_report_available(const World& w);   // not in the month of the career's first day of play, nor in the one the manager came to the club in (0x140F0F9C0)
BudgetReport budget_report(const World& w);

}  // namespace pes::ml::view

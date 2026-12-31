#include "ml/money_view.h"

#include <algorithm>
#include <numeric>

#include "ml/date.h"
#include "ml/user_tracker.h"

namespace pes::ml::view {
namespace {

using Finance = World::Finance;

std::vector<AccountLine> salaries(const World& w) {
  std::vector<AccountLine> out;
  const UserDeals& d = w.deals;
  if (d.entries_known) {   // the contracts the club holds: its own players, lent ones too, but none it has borrowed
    for (const ContractRef& r : d.entries)
      if (const Contract* c = live(d.station, r)) out.push_back({-int64_t(c->wage), uint32_t(c->subject & 0xFFFF), {}, 0});
  } else if (const Team* u = w.user_team()) {
    for (const uint32_t p : u->roster) out.push_back({-int64_t(w.players[p].wage), p, {}, 0});
  }
  return out;
}

uint32_t move_text(int32_t kind) {   // of a line of the transfer ledger
  switch (kind) {
    case 1: case 4: return 2031696;  // Sign
    case 2: return 1900566;          // Loan
    case 5: return 1900737;          // Release
    case 6: return 1703997;          // Promotion
    case 8: return 1900644;          // Trade
    default: return 0;
  }
}

}  // namespace

int64_t account_sum(const World& w, AccountEntry e) {
  const Finance& f = w.finance;
  const auto sum = [](const auto& all, auto of) { return std::accumulate(all.begin(), all.end(), int64_t{0}, [&](int64_t s, const auto& x) { return s + of(x); }); };
  switch (e) {
    case AccountEntry::broadcasting: return f.season_a;
    case AccountEntry::sponsors: return f.season_b;
    case AccountEntry::fan_club: return f.fan_income ? f.fan_income : int64_t(f.fans);   // not counted yet: before the first step
    case AccountEntry::merchandise: return sum(f.merchandise, [](const auto& s) { return s.amount; });
    case AccountEntry::gate: return sum(f.entries, [](const auto& c) { return c.reg >= 0 ? c.gate : 0; });
    case AccountEntry::prizes: return sum(f.entries, [](const auto& c) { return c.prize; });
    case AccountEntry::transfers: return sum(f.ledger, [](const auto& t) { return t.amount; });
    case AccountEntry::salaries: return sum(salaries(w), [](const auto& l) { return l.amount; });
  }
  return 0;
}

std::vector<AccountLine> account_lines(const World& w, const MlTables& t, AccountEntry e) {
  const Finance& f = w.finance;
  std::vector<AccountLine> out;
  const auto largest_first = [&] { std::ranges::stable_sort(out, std::ranges::greater{}, &AccountLine::amount); };   // shortcut: equal amounts keep our order, the game's sort may swap them
  switch (e) {
    case AccountEntry::merchandise:
      for (const auto& s : f.merchandise) if (s.amount) out.push_back({s.amount, uint32_t(s.ref & 0xFFFF), {}, 0});
      largest_first();
      break;
    case AccountEntry::gate:
      for (const auto& c : f.entries) if (c.reg >= 0 && c.gate) out.push_back({c.gate, {}, c.reg, 0});
      largest_first();
      break;
    case AccountEntry::prizes:
      for (const auto& c : f.entries) if (c.reg >= 0 && c.prize) out.push_back({c.prize, {}, c.reg, place_text(w, t, c.reg, c.stage)});
      largest_first();
      break;
    case AccountEntry::transfers:
      for (const auto& l : f.ledger) if (l.ref >> 32) out.push_back({l.amount, uint32_t(l.ref & 0xFFFF), {}, move_text(l.kind)});
      break;
    case AccountEntry::salaries:
      out = salaries(w);
      std::ranges::stable_sort(out, {}, &AccountLine::amount);
      break;
    default: break;
  }
  return out;
}

uint32_t place_text(const World& w, const MlTables& t, int competition, int stage) {
  constexpr uint32_t kWinner = 60948512, kRunnerUp = 60948513, kThird = 42008685, kFourth = 5112083, kSemi = 60948558, kQuarter = 60948559, kLast16 = 60948560, kFirstRound = 60948517,
                     kGroup = 1638929, kSecondRound = 1639007, kEliminated = 1704190, kFirstPlace = 63373312;
  struct Named { int key, stage; uint32_t text; };   // where a kind of competition has a word of its own
  static constexpr Named kNamed[] = {
      {0, 0, kWinner}, {0, 1, kRunnerUp}, {0, 2, kThird}, {0, 4, kFourth}, {11, 0, kWinner}, {11, 1, kRunnerUp}, {11, 2, kThird}, {11, 4, kFourth}, {11, 5, kQuarter}, {11, 8, kFirstRound}, {11, 10, kGroup},
      {10, 9, 42008844}, {10, 10, kEliminated}, {9, 0, kWinner}, {9, 1, kRunnerUp}, {9, 2, kThird}, {9, 4, kSemi}, {9, 5, kSecondRound}, {9, 8, kFirstRound},
      {8, 0, kWinner}, {8, 1, kRunnerUp}, {8, 2, kThird}, {8, 4, kSemi}, {8, 5, kQuarter}, {8, 8, kFirstRound}, {8, 10, kGroup},
      {1, 0, kWinner}, {1, 1, kRunnerUp}, {1, 4, kSemi}, {1, 5, kQuarter}, {1, 8, kLast16}, {1, 10, kGroup}, {1, 11, 60948519},
      {2, 0, kWinner}, {2, 1, kRunnerUp}, {2, 4, kSemi}, {2, 5, kQuarter}, {2, 6, kLast16}, {2, 8, kFirstRound}, {2, 10, kGroup},
      {3, 0, kWinner}, {3, 1, kRunnerUp}, {3, 4, kSemi}, {3, 5, kQuarter}, {3, 8, kLast16}, {3, 10, 5111813}, {3, 11, 5111835},
      {4, 0, kWinner}, {4, 1, kRunnerUp}, {4, 4, kSemi}, {4, 5, kQuarter}, {4, 8, kLast16}, {4, 10, 5111813}, {4, 11, 5111835},
      {14, 13, kWinner}, {12, 0, kWinner}, {12, 1, kEliminated}, {12, 4, kEliminated}, {12, 8, kEliminated}, {12, 11, kEliminated}, {12, 12, kEliminated}};
  static constexpr Named kElse[] = {{-1, 0, kWinner}, {-1, 1, kRunnerUp}, {-1, 2, kThird}, {-1, 3, kFourth}, {-1, 4, kSemi}, {-1, 5, kQuarter}, {-1, 6, kLast16}, {-1, 41, kSecondRound},
                                    {-1, 8, kFirstRound}, {-1, 9, 42008844}, {-1, 10, kGroup}, {-1, 11, 60948519}};
  const auto* row = t.competitions.kickoff.find(competition);
  if (!row) return 0;
  uint32_t text = 0;
  const auto named = std::ranges::find_if(kNamed, [&](const Named& n) { return n.key == row->key && n.stage == stage; });
  if (named != std::end(kNamed)) text = named->text;
  else if (stage >= 13 && stage <= 40) text = kFirstPlace + uint32_t(stage - 13);   // a place in a table
  else if (const auto any = std::ranges::find(kElse, stage, &Named::stage); any != std::end(kElse)) text = any->text;
  const auto reg = w.reg_words.find(competition);
  if (reg == w.reg_words.end()) return text;
  int teams = 0;
  for (const auto& [id, words] : w.regs) if (id == competition) teams = words & 0x7F;
  if (reg->second.third_place_match() && stage == 4) return kFourth;
  if ((teams < 16 && stage == 5) || (teams < 32 && stage == 6)) return kSecondRound;
  return text;
}

std::array<Budget, kBudgetChoices> budget_choices(const World& w) {
  std::array<Budget, kBudgetChoices> out{};
  for (size_t i = 0; i < w.finance.dest.size(); ++i) out[i] = Budget(w.finance.dest[i]);
  out.back() = Budget(w.finance.expense_dest);
  return out;
}

bool budget_report_available(const World& w) {
  const auto month = [](uint32_t d) { return d & 0xFFFFFF; };   // with the year
  if (month(w.date) == month(w.season_start)) return false;
  if (w.history.seasons.empty()) return true;
  const auto& latest = w.history.seasons.back();
  return latest.in_a_row != 1 || month(latest.began) != month(w.date);
}

BudgetReport budget_report(const World& w) {
  static constexpr std::array<uint32_t, 6> kIncome{1901329, 1901330, 1901331, 1901332, 1901334, 5046283};
  constexpr uint32_t kOptionsPaid = 1901333;
  const Finance& f = w.finance;
  BudgetReport out;
  out.notice = f.settled.notice;
  const int month = int(w.date >> 16 & 0xFF), year = int(w.date & 0xFFFF);
  out.year = month == 1 ? year - 1 : year;
  out.month = month == 1 ? 12 : month - 1;
  out.budgets[0].value = f.transfer_snapshot;
  out.budgets[1].value = f.headroom;
  for (size_t b = 0; b < out.budgets.size(); ++b) {
    auto& side = out.budgets[b];
    for (size_t i = 0; i < kIncome.size(); ++i)
      if (f.settled.dest[i] == int32_t(b) && f.settled.items[i]) side.lines.push_back({kIncome[i], f.settled.items[i]}), side.difference += f.settled.items[i];
    if (f.settled.expense_dest == int32_t(b) && f.settled.expense) {
      if (side.lines.size() == kIncome.size()) side.lines.pop_back();   // there are six places
      side.lines.push_back({kOptionsPaid, -f.settled.expense});
      side.difference -= f.settled.expense;
    }
  }
  return out;
}

}  // namespace pes::ml::view

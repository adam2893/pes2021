// The rules behind the pages about the club's money, on the first day of a new career against what the running original showed for the same club in its first
// season (30 December 2026), and with invented bookings where the captures show none.
//   money_test <saves folder with a career in slot 1>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "menu_app.h"
#include "ml/date.h"
#include "ml/finance.h"
#include "ml/money_view.h"
#include "player_screens.h"

using namespace pes::ml::view;
using pes::platform::CareerSession;
using pes::platform::signed_amount;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

namespace {

const std::string kYen = "\xC2\xA5 ";

void check_account(const CareerSession& s) {
  const pes::ml::World& w = s.career.world;
  const auto sum = [&](AccountEntry e) { return signed_amount(s, account_sum(w, e)); };
  for (size_t i = 0; i < kAccountEntries; ++i) std::printf("%zu: %s\n", i, sum(AccountEntry(i)).c_str());
  CHECK(sum(AccountEntry::sponsors) == kYen + "+2,870,750,000" && sum(AccountEntry::gate) == kYen + "+0");
  // The money of the broadcasts is drawn anew each season from what the club's place is worth: the captured sum is one of the draws, as is this career's.
  int captured = 0, own = 0;
  for (int draw = 0; draw <= 20; ++draw) {
    const int32_t a = pes::ml::season_vary(pes::ml::season_a(w.finance.rank_pos), draw);
    captured += signed_amount(s, a) == kYen + "+1,962,475,000";
    own += a == account_sum(w, AccountEntry::broadcasting);
  }
  CHECK(captured == 1 && own == 1);
  const auto paid = account_lines(w, s.tables, AccountEntry::salaries);
  CHECK(paid.size() == w.user_team()->roster.size() && std::ranges::is_sorted(paid, {}, &AccountLine::amount) && account_lines(w, s.tables, AccountEntry::sponsors).empty());
  // The captured club had made transfers; these were there from the beginning.
  static constexpr std::pair<const char*, const char*> kSeen[] = {{"V. KOMPANY", "-276,950,000"}, {"S. KUMS", "-170,787,500"}, {"M. VLAP", "-168,262,500"}, {"L. DIMATA", "-158,162,500"},
      {"A. SAELEMAEKERS", "-142,575,000"}, {"Y. VERSCHAEREN", "-141,662,500"}, {"A. TREBEL", "-127,175,000"}, {"S. NASRI", "-122,837,500"}};
  for (const auto& [name, salary] : kSeen) {
    const auto l = std::ranges::find_if(paid, [&, name = name](const AccountLine& x) { return s.names.listed_player(w, *x.player) == name; });
    if (l == paid.end() || signed_amount(s, l->amount) != kYen + salary) { std::printf("%s: %s\n", name, l == paid.end() ? "not there" : signed_amount(s, l->amount).c_str()); ++failures; }
  }
}

void check_lines(const CareerSession& s) {
  pes::ml::World w = s.career.world;
  const uint32_t a = w.user_team()->roster[0], b = w.user_team()->roster[1];
  const auto ref = [&](uint32_t p) { return uint64_t(w.players[p].id30) << 32 | p; };
  w.finance.merchandise = {{ref(a), 5}, {ref(b), 9}};
  w.finance.ledger.clear();
  w.finance.ledger.push_back({ref(a), 700, 5});
  w.finance.ledger.push_back({ref(b), -300, 1});
  const auto sales = account_lines(w, s.tables, AccountEntry::merchandise);
  CHECK(sales.size() == 2 && sales[0].player == b && sales[1].player == a && account_sum(w, AccountEntry::merchandise) == 14);
  const auto moves = account_lines(w, s.tables, AccountEntry::transfers);
  CHECK(moves.size() == 2 && moves[0].amount == 700 && s.names.text(moves[0].remark) == "Release" && s.names.text(moves[1].remark) == "Sign" && account_sum(w, AccountEntry::transfers) == 400);
}

void check_places(const CareerSession& s) {
  const pes::ml::World& w = s.career.world;
  int named = 0;
  for (const auto& [reg, teams] : w.regs) {
    const auto words = w.reg_words.find(reg);
    if (words == w.reg_words.end() || !s.tables.competitions.kickoff.find(reg)) continue;
    CHECK(s.names.text(place_text(w, s.tables, reg, 0)) == "Winner" || s.tables.competitions.kickoff.find(reg)->key == 10 || s.tables.competitions.kickoff.find(reg)->key == 14);
    if (words->second.third_place_match()) CHECK(place_text(w, s.tables, reg, 4) == 5112083);
    ++named;
  }
  CHECK(named > 20 && place_text(w, s.tables, -1, 0) == 0);
}

// The report of the capture of 1 September 2020; then the kinds of notice, and what a budget without any change says.
void check_report(const CareerSession& s) {
  pes::ml::World w = s.career.world;
  w.date = w.season_start;
  CHECK(!budget_report_available(w));
  w.date = pes::ml::make_date(2020, 9, 1);
  CHECK(budget_report_available(w));
  auto& f = w.finance;
  f.settled = {{2546, 864, 0, 0, 0, 74}, {1, 1, 1, 1, 0, 0}, 0, 1, {pes::ml::World::Finance::Notice::Kind::first_month, 0}};
  const BudgetReport r = budget_report(w);
  CHECK(r.year == 2020 && r.month == 8 && r.budgets[0].difference == 74 && r.budgets[1].difference == 3410);
  CHECK(signed_amount(s, r.budgets[0].difference) == kYen + "+925,000" && signed_amount(s, r.budgets[1].difference) == kYen + "+42,625,000");
  CHECK(r.budgets[0].lines.size() == 1 && r.budgets[1].lines.size() == 2 && s.names.text(r.budgets[1].lines[0].text) == "Gate Receipts Bonus" && s.names.text(r.budgets[1].lines[1].text) == "Merchandise Sales Bonus");
  f.settled.items = {1, 1, 1, 1, 1, 1};
  f.settled.dest = {};
  f.settled.expense = 50;
  f.settled.expense_dest = 0;
  const BudgetReport full = budget_report(w);
  CHECK(full.budgets[0].lines.size() == 6 && full.budgets[0].lines.back().amount == -50 && full.budgets[0].difference == -44 && full.budgets[1].lines.empty());
  w.date = pes::ml::make_date(2021, 1, 5);
  CHECK(budget_report(w).year == 2020 && budget_report(w).month == 12);
}

void check_choices(const CareerSession& s) {
  pes::ml::World w = s.career.world;
  auto c = budget_choices(w);
  CHECK((c == std::array{Budget::salaries, Budget::salaries, Budget::salaries, Budget::salaries, Budget::transfers, Budget::transfers, Budget::salaries}));   // as the capture shows them
  c.front() = Budget::transfers, c.back() = Budget::transfers;
  set_budget_choices(w, c);
  CHECK(budget_choices(w) == c && w.finance.dest[0] == 0 && w.finance.expense_dest == 0);
}

}  // namespace

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 2) return 2;
  CareerSession s(data, argv[1], "use");
  s.load(1);
  check_account(s);
  check_lines(s);
  check_places(s);
  check_report(s);
  check_choices(s);
  std::printf("money: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
}

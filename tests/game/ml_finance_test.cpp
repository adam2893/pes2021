// Master League finance model against the probe dumps (FINDINGS 2026-11-08 "finances"): item 1's per-step accrual,
// the prize payout and match bonus formulas, and replayed spans whose user results are preset from the dumps.
// Needs PES_DATA (exe next to the data dir) and PES_PRIVATE; skips otherwise. Dumps are not in the repo.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/standings_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/rating.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static void unit() {
  using namespace pes::ml;
  // rating 87 -> ratio 1.0 with rank byte 9 (29 x 3 / 87); share = max(0.25, 0.9); level 2 -> x1.
  CHECK(prize_payout(20000, true, 9, 87, 2) == 18000);
  // B6 F5: owner reward rows (FUN_140FB62E0). Other keys pay on a key match; a key-5 row is skipped only when f2 equals the league
  // test, the target is in the bottom half (>= teams / 2) and f1 is clear.
  {
    const FinanceTables::OwnerReward k1{1, 150000, false, false}, k5{5, 50000, false, true}, k5f1{5, 70000, true, true};
    CHECK(owner_reward_row_pays(1, k1, true, 0xFFFFFFFFu, 20));
    CHECK(!owner_reward_row_pays(2, k1, true, 0, 20));
    CHECK(!owner_reward_row_pays(5, k5, true, 10, 20));   // f2 == test, 10 >= 20 / 2, f1 clear: skipped
    CHECK(owner_reward_row_pays(5, k5, true, 9, 20));     // target in the top half
    CHECK(owner_reward_row_pays(5, k5, false, 10, 20));   // f2 differs from the league test
    CHECK(owner_reward_row_pays(5, k5f1, true, 15, 20));  // f1 set
  }
  CHECK(prize_payout(10000, true, 9, 87, 2) == 9000);
  CHECK(prize_payout(35000, true, 9, 88, 2) == 31142);
  CHECK(prize_payout(5000, true, 9, 88, 2) == 4449);
  CHECK(prize_payout(80000, true, 9, 87, 2) + match_bonus(20000, true, 9, 87, 2) == 82000);
  CHECK(match_bonus(1500, true, 9, 87, 2) == 750);
  // The 1 July season figures (probe 48 draws 0 and 16, probe 42 draws 7 and 17, probe 47 draws 19 and 4).
  CHECK(season_a(1) == 2050909 && season_vary(season_a(1), 0) == 1845819 && season_vary(season_a(1), 7) == 1989382 && season_vary(season_a(1), 19) == 2235490);
  CHECK(season_vary(season_b(228736, 1), 16) == 2402384 && season_vary(season_b(209509, 1), 17) == 1910725 && season_vary(season_b(228736, 1), 4) == 2130416);
  CHECK(season_b(1000, 1) == season_b(150000, 1) && season_b(150000, 500) == 150000 * 25 - 400 * 670 - 3451330);
  // The wage rule: a free 16-year-old of rating 50, f30 3 (no club): base 650, factor 1 + (f13c - 1000) / 10000 + (3 - 4) / 20.
  CHECK(signing_f13c(50, 3) == 0 && signing_f13c(91, 7) == 225 && signing_f13c(120, 7) == 370 && signing_f13c(700, 7) == 3000);
  { WageInput in; in.rating = 50; in.f13c = 0; in.f30 = 3; CHECK(player_value(in) == int32_t((1.0f - 0.1f - 0.05f) * 650.0f)); }
  { WageInput in; in.rating = 90; in.f13c = 3000; in.f30 = 7; in.team_valid = true; in.rank_byte = 9; in.tier = 1; CHECK(player_value(in) > 0); }
  CHECK(prize_payout(1000, false, 0, 80, 2) == 250);  // no ranking entry: ratio 1, share 0.25
  // stage prizes: league positions 13 and 14 index the list from 0; a cup final loser is entry 1; third place needs +0x304 bit 9.
  const std::vector<int> lg{150000, 130000, 100000, 90000}, cup{80000, 40000, 30000, 20000, 10000, 5000};
  CHECK(prize_for_stage(lg, 1, 0, 0, 13) == 150000 && prize_for_stage(lg, 1, 0, 0, 14) == 130000 && prize_for_stage(lg, 1, 0, 0, 16) == 90000);
  CHECK(prize_for_stage(cup, 3, 0, 0, 0) == 80000 && prize_for_stage(cup, 3, 0, 0, 1) == 40000 && prize_for_stage(cup, 3, 0, 0, 0x2A) == 0);
  CHECK(prize_for_stage(cup, 3, 1u << 9, 0, 2) == 30000 && prize_for_stage(cup, 3, 1u << 9, 0, 3) == 20000);
  // gate: 35361 x 0.12 = 4243 per unit; league (x2) win vs a ranked weaker side 0.1 -> 1273; CL (kind 2, x5) draw 0.05 -> 1591, win 0.1 -> 3182;
  // all x1.5 but against a club with a derby record of kind 2 or more. The attendance is not in the captures: with the factor 1.0 everywhere,
  // as assumed until 2026-12-23, 53041 gave the same amounts.
  constexpr uint32_t kTop = 1u << 30, kSecond = 2u << 30;
  CHECK(gate_base(35361, true, kTop, 9) == 8486 && gate_receipt(8486, 0, true, 9, 8, true) == 1273 && gate_receipt(8486, 0, true, 9, 8, false) == 849);
  CHECK(gate_base(35361, true, kSecond, 9) == 4243);  // a second division is not doubled
  CHECK(gate_receipt(gate_base(35361, false, kTop, 2), 2, true, 9, 8, true) == 1591 && gate_receipt(gate_base(35361, false, kTop, 2), 0, true, 9, 8, true) == 3182);
  CHECK(gate_receipt(gate_base(35361, false, kTop, 97), 1, false, 0, 0, true) == 318 && gate_receipt(8486, 0, true, 5, 9, true) == 2546);
  // Spectators: rating 87 against 87 on a ground of 35,362 fills both shares; a small club on a large ground: its own followers and a tenth of its fans.
  CHECK(expected_spectators(87, 35362, true, 228736, false) == 28289 && expected_spectators(87, 35362, false, 0, false) == 7072);
  CHECK(expected_spectators(72, 90000, true, 55508, false) == 41600 + 5550 && expected_spectators(72, 90000, false, 0, false) == 10400);
  CHECK(expected_spectators(40, 90000, true, 0, false) == 4160 && expected_spectators(63, 90000, false, 0, false) == 1040);  // 63 at least
  CHECK(expected_spectators(63, 50000, true, 0, true) == 40000 && expected_spectators(63, 50000, false, 0, true) == 10000);
  CHECK(fan_counter(true, 9, {2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 50}) == 140000 + 22000 * 32 / 11);
  // pending transfer money: a sale goes to item 4, a purchase to the expense.
  { pes::ml::World w; w.finance.loaded = true; pes::ml::post_transfer_money(w, 5000); pes::ml::post_transfer_money(w, -3000); pes::ml::post_transfer_money(w, 0);
    CHECK(w.finance.items[4] == 5000 && w.finance.expense == 3000); }
  // The bonus clauses of an active contract on the day of the user's match: appearance 1, win 10, goal 100, clean sheet 1000.
  {
    using namespace pes::ml;
    World w;
    w.players.resize(1);
    w.players[0].id30 = 77; w.players[0].team0 = 5;
    w.teams.resize(1);
    w.teams[0].handle = 5; w.teams[0].user = true;
    w.reg_words[17].type = 1;
    Match m;
    m.record = 3; m.reg = 17; m.date = make_date(2021, 3, 6); m.home = 5; m.away = 6; m.played = true; m.rules.leg = 2;
    m.goals.home = 2;
    m.result[0][4] = {(uint64_t(77) << 32) | 0, 90, 60, true, 2, 0, 0};
    w.matches = {m};
    Contract c;
    c.status = 5; c.subject = 0;
    c.options = {1, 10, 100, 1000};
    w.deals.station.contracts = {c};
    const auto paid = [&](auto change, uint32_t date = make_date(2021, 3, 6)) {
      World x = w;
      change(x);
      pay_bonus_clauses(x, date);
      return x.finance.expense;
    };
    CHECK(paid([](World&) {}) == 1111 && paid([](World&) {}, make_date(2021, 3, 7)) == 0);
    CHECK(paid([](World& x) { x.deals.station.contracts[0].status = 4; }) == 0 && paid([](World& x) { x.matches[0].played = false; }) == 0);
    CHECK(paid([](World& x) { x.players[0].f14a = 1; }) == 1);                              // on loan
    CHECK(paid([](World& x) { x.matches[0].goals.away = 2; }) == 101);                      // a draw
    CHECK(paid([](World& x) { x.matches[0].goals.pen_away = 1; }) == 101);                  // lost on penalties
    CHECK(paid([](World& x) { x.matches[0].rules.leg = 0; }) == 1101);                      // a first leg has no winner
    CHECK(paid([](World& x) { x.matches[0].result[0][4].played = false; }) == 100);
    CHECK(paid([](World& x) { x.matches[0].result[0][4].goals = 0; }) == 1011);
    CHECK(paid([](World& x) { x.matches[0].result[0][4] = {}; }) == 0);
  }
  CHECK(player_step_income(0, 100, 2) == 0 && step_income_to_item(3055) == 153 && step_income_to_item(3058) == 153);
}

struct Case { const char* tag; const char* a; const char* b; int unused; int want_item0; bool wage_exact; int tb_tol; };

int main() {
  unit();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) {
    std::printf("PES_DATA / PES_PRIVATE not set: dump checks skipped\n");
    return fails ? 1 : 77;
  }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  tab.competitions.grounds = pes::platform::read_grounds(data);
  CHECK(!tab.competitions.derbies.empty() && !tab.competitions.grounds.empty());
  if (!tab.complete()) { std::printf("tables incomplete\n"); return 1; }
  auto load = [&](const std::string& rel) { return slurp(std::string(priv) + "/" + rel); };
  auto rating_of_world = [&](const pes::ml::World& w) {
    std::vector<uint8_t> r;
    for (uint32_t i : w.user_team()->roster) {
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
      r.push_back(uint8_t(pes::team::player_rating(g, tab.development.rating)));
    }
    return pes::team::team_rating(r);
  };

  // 1. Item 1's accrual: one step's gain from the squad as it stands, with the fan count stored by the step before, equals the next dump's rise,
  // wherever the month did not turn between the dumps. Probe 51's step of 1 January 2023 tells the two counts apart (229,873 and 231,703 fans); its later dumps lie several steps apart.
  {
    int ok = 0, n = 0, sales = 0, sales_ok = 0;
    const auto sales_of = [](const pes::ml::World& w, uint32_t player) {
      const auto& all = w.finance.merchandise;
      const auto s = std::ranges::find_if(all, [&](const auto& x) { return uint32_t(x.ref & 0xFFFF) == player; });
      return s == all.end() ? 0 : s->amount;
    };
    for (auto [pr, last] : {std::pair{44, 14}, {43, 40}, {42, 39}, {51, 3}}) {
      for (int k = 1; k < last; ++k) {
        const auto A = load("probe" + std::to_string(pr) + "/edit" + std::to_string(pr) + "_" + std::to_string(k) + ".bin");
        const auto B = load("probe" + std::to_string(pr) + "/edit" + std::to_string(pr) + "_" + std::to_string(k + 1) + ".bin");
        if (A.empty() || B.empty()) continue;
        const auto w = pes::platform::load_ml_world(A), f = pes::platform::load_ml_world(B);
        if ((w.date >> 16 & 0xFF) != (f.date >> 16 & 0xFF)) continue;
        int64_t tot = 0;
        for (uint32_t i : f.user_team()->roster) tot += pes::ml::player_step_income(w.finance.fans, f.players[i].f13c, f.finance.level);
        // What the account's page lists: the sales of each player (a new one's row begins with the step), and the fans the step was counted with.
        for (uint32_t i : f.user_team()->roster) {
          const auto had = sales_of(w, i), has = sales_of(f, i);
          ++sales; sales_ok += has - had == pes::ml::player_step_income(w.finance.fans, f.players[i].f13c, f.finance.level);
        }
        ++sales; sales_ok += uint32_t(f.finance.fan_income) == w.finance.fans;
        const int got = pes::ml::step_income_to_item(int32_t(tot)), want = f.finance.items[1] - w.finance.items[1];
        ++n; ok += got == want;
        if (got != want) std::printf("  accrual probe %d %d->%d: model %d, game %d\n", pr, k, k + 1, got, want);
      }
    }
    std::printf("item 1 accrual per step: %d of %d equal\n", ok, n);
    CHECK(n >= 80 && ok == n);
    std::printf("sales per player and the step's fans: %d of %d equal\n", sales_ok, sales);
    CHECK(sales >= 80 * 20 && sales_ok == sales);
  }

  // 2. Replayed spans: the user's results are preset from the next dump (the day driver skips user matches), run_day
  // books the gate receipts, the match bonus, the owner reward and the stage prizes itself, with the host's own team rating.
  // `want_item0` = -1 skips the item 0 check. Rating of the game's dump F is printed next to the host's.
  const Case cases[] = {
      {"ICC 2nd place 20000 -> 18000", "probe44/edit44_7.bin", "probe44/edit44_8.bin", 0, -1, true, 0},
      {"Super Cup win 35000 -> 31142", "probe44/edit44_10.bin", "probe44/edit44_11.bin", 0, -1, true, 0},
      {"Super Cup loss 10000 -> 9000", "probe43/edit43_10.bin", "probe43/edit43_11.bin", 0, -1, true, 0},
      {"English super cup 5000 -> 4449", "probe43/edit43_15.bin", "probe43/edit43_16.bin", 0, -1, true, 0},
      {"CL group bonus 1500 -> 750", "probe43/edit43_34.bin", "probe43/edit43_35.bin", 0, -1, true, 0},
      {"1 Sep settlement", "probe43/edit43_30.bin", "probe43/edit43_31.bin", 0, -1, true, 0},
      {"1 Aug settlement", "probe42/edit42_32.bin", "probe42/edit42_39.bin", 0, -1, true, 0},
      {"CL final 80000 + 20000 and 1 Jun", "probe40/edit40_1.bin", "probe40/edit40_2.bin", 0, -1, true, 2},
      {"owner reward 150000 on 27 Jun", "probe40/edit40_15.bin", "probe40/edit40_16.bin", 0, -1, true, 0},
      {"gate: league win home 1273", "probe43/edit43_21.bin", "probe43/edit43_22.bin", 0, 1273, true, 0},
      {"gate: league win home 1273 (2)", "probe43/edit43_36.bin", "probe43/edit43_37.bin", 0, 1273, true, 0},
      {"gate: CL draw 1591", "probe38/edit38_2.bin", "probe38/edit38_3.bin", 0, 1591, true, 0},
      {"gate: CL win 3182", "probe42/edit42_2.bin", "probe42/edit42_3.bin", 0, 3182, true, 0},
      {"gate: unranked friendly 318", "probe40/edit40_16.bin", "probe40/edit40_17.bin", 0, 318, true, 0},
      {"gate: unranked friendly 318 (2)", "probe40/edit40_18.bin", "probe40/edit40_19.bin", 0, 318, true, 0},
  };
  int ok = 0, n = 0, sum_equal = 0, sum_spans = 0, kept_ok = 0;
  for (const Case& c : cases) {
    const auto A = load(c.a), B = load(c.b);
    if (A.empty() || B.empty()) continue;
    auto w = pes::platform::load_ml_world(A);
    const auto F = pes::platform::load_ml_world(B);
    std::map<uint32_t, const pes::ml::Match*> fm;
    for (const auto& m : F.matches) fm[m.record] = &m;
    for (auto& m : w.matches)
      if (!m.recorded && (m.home == w.user_team()->handle || m.away == w.user_team()->handle))
        if (auto it = fm.find(m.record); it != fm.end() && it->second->recorded) {
          m.recorded = true; m.fin_done = false; m.goals = it->second->goals;
          pes::ml::update_competition_slots(w, m, pes::ml::SlotUpdateSource::LiveMatch);  // the user's played match reaches the standings
        }
    // CPU matches of the regulations the user just played in take the game's result too (the host's RNG is not the game's).
    std::set<int> user_regs;
    for (const auto& m : w.matches) if (m.recorded && !m.fin_done) user_regs.insert(m.reg);
    for (auto& m : w.matches)
      if (!m.recorded && !m.played && user_regs.count(m.reg))
        if (auto it = fm.find(m.record); it != fm.end() && it->second->recorded) {
          m.played = true; m.goals = it->second->goals; m.fin_done = true;
          pes::ml::update_competition_slots(w, m, pes::ml::SlotUpdateSource::Record);
        }
    if (std::getenv("PES_FIN_DEBUG"))
      for (const auto& m : w.matches)
        if (m.recorded && !m.fin_done) {
          const auto rw = w.reg_words.count(m.reg) ? w.reg_words.at(m.reg) : pes::ml::World::RegWords{};
          std::printf("  user match rec %u reg %d round %d type %d kind %d parent %d leg %d\n", m.record, m.reg, m.round, rw.type, rw.kind, rw.w76, m.rules.leg);
        }
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    pes::ml::MlOptions opt;
    // The development sample's random walk is not the game's (its RNG is replayed in ml_day_replay): take the user squad's
    // ability getters from the next dump, so the host rates the squad as the game did after the match.
    for (uint32_t i : w.user_team()->roster) w.dev[i].f = F.dev[i].f;
    const int host_rating = rating_of_world(w);
    if (std::getenv("PES_FIN_DEBUG")) {
      for (uint32_t i : w.user_team()->roster) {
        std::array<int32_t, pes::team::kGetters> g0, g1;
        std::copy_n(w.dev[i].f.begin(), g0.size(), g0.begin());
        std::copy_n(F.dev[i].f.begin(), g1.size(), g1.begin());
        const int r0 = pes::team::player_rating(g0, tab.development.rating), r1 = pes::team::player_rating(g1, tab.development.rating);
        if (r0 != r1) { std::printf("  player %u rating %d -> %d; getters differ:", i, r0, r1); for (size_t k = 0; k < g0.size(); ++k) if (g0[k] != g1[k]) std::printf(" [%zu] %d->%d", k, g0[k], g1[k]); std::printf("\n"); }
      }
    }
    if (c.want_item0 == 1273) {  // the same span with every club a derby of kind 2, then of kind 1
      for (const auto& [kind, want] : {std::pair{2u, 849}, {1u, 1273}}) {
        auto v = w;
        auto rel = tab;
        for (const auto& team : v.teams) rel.competitions.derbies.push_back({.team_a = v.user_team()->handle >> 14, .team_b = team.handle >> 14, .kind = kind});
        auto g = rng;
        while (pes::ml::day_number(v.date) < pes::ml::day_number(F.date)) pes::ml::run_day(v, rel, g, nullptr, opt);
        CHECK(v.finance.items[0] - (F.finance.items[0] - 1273) == want);
      }
    }
    for (int k = 0; k < 20 && pes::ml::day_number(w.date) < pes::ml::day_number(F.date); ++k) {
      const auto before = w.finance.wage;
      pes::ml::run_day(w, tab, rng, nullptr, opt);
      if (std::getenv("PES_FIN_DEBUG") && w.finance.wage != before) std::printf("  step -> %u: wage %+d\n", w.date, w.finance.wage - before);
    }
    if (std::getenv("PES_FIN_DEBUG"))
      for (const auto& e : w.finance.entries) if (e.reg != -1 && e.done) std::printf("  entry reg %d stage %d prize %d\n", e.reg, e.stage, e.prize);
    const bool good = w.finance.wage == F.finance.wage && std::abs(w.finance.transfer - F.finance.transfer) <= c.tb_tol &&
                      w.finance.items[1] == F.finance.items[1] && w.finance.items[2] == 0 &&
                      (c.want_item0 < 0 || w.finance.items[0] == F.finance.items[0]);
    std::printf("finance %s: wage %d (game %d), transfer %d (game %d), item1 %d (game %d), item0 %d (game %d), rating host %d->%d game %d, fans %u (game %u)%s\n",
                c.tag, w.finance.wage, F.finance.wage, w.finance.transfer, F.finance.transfer, w.finance.items[1], F.finance.items[1],
                w.finance.items[0], F.finance.items[0], host_rating, rating_of_world(w), rating_of_world(F), w.finance.fans, F.finance.fans, good ? "" : " DIFFERENT");
    // The kept month and the notices, as the budget report shows them.
    const auto &mine = w.finance, &its = F.finance;
    const bool kept = mine.settled == its.settled && mine.notice == its.notice && mine.first_month_told == its.first_month_told;
    if (!kept)
      std::printf("  kept month: notice %d/%d (game %d/%d), settled notice %d/%d (game %d/%d), item1 %d (game %d), expense %d (game %d)\n", int(mine.notice.kind), mine.notice.value,
                  int(its.notice.kind), its.notice.value, int(mine.settled.notice.kind), mine.settled.notice.value, int(its.settled.notice.kind), its.settled.notice.value, mine.settled.items[1],
                  its.settled.items[1], mine.settled.expense, its.settled.expense);
    if (!kept) for (size_t i = 0; i < 6; ++i) std::printf("    item %zu: %d to budget %d (game %d to %d)\n", i, mine.settled.items[i], mine.settled.dest[i], its.settled.items[i], its.settled.dest[i]);
    kept_ok += kept;
    ++n; ok += good;
    CHECK(c.want_item0 < 0 || w.finance.attendance == 35361);  // counted by the day step from Stadium.bin and the two squads
    // The season's sums of gates and match bonuses, one record for each competition.
    std::map<int, std::pair<int, int>> sums, game;
    for (const auto& e : w.finance.entries) if (e.reg >= 0) sums[e.reg] = {e.gate, e.bonus};
    for (const auto& e : F.finance.entries) if (e.reg >= 0) game[e.reg] = {e.gate, e.bonus};
    if (sums != game)
      for (const auto& [reg, v] : game) std::printf("  sums of regulation %d: gate %d (game %d), bonus %d (game %d)\n", reg, sums[reg].first, v.first, sums[reg].second, v.second);
    ++sum_spans; sum_equal += sums == game;
  }
  std::printf("season sums of gates and bonuses: %d of %d spans equal\n", sum_equal, sum_spans);
  CHECK(sum_equal == sum_spans);
  std::printf("settled month and notices: %d of %d spans equal\n", kept_ok, n);
  CHECK(kept_ok == n);
  CHECK(n == int(sizeof cases / sizeof cases[0]) && ok == n);

  // 3. The popularity counter from the squad's +0x13C factors equals the dump's in every dump of probes 38 to 44.
  {
    int eq = 0, tot = 0, settled = 0, open_today = 0, replaced = 0;
    for (auto [pr, last] : {std::pair{38, 6}, {39, 7}, {40, 20}, {42, 40}, {43, 41}, {44, 16}}) {
      for (int k = 1; k <= last; ++k) {
        const auto A = load("probe" + std::to_string(pr) + "/edit" + std::to_string(pr) + "_" + std::to_string(k) + ".bin");
        if (A.empty()) continue;
        const auto w = pes::platform::load_ml_world(A);
        std::vector<uint32_t> fs;
        for (uint32_t i : w.user_team()->roster) fs.push_back(w.players[i].f13c);
        ++tot; eq += pes::ml::fan_counter(w.finance.has_rank, w.finance.rank_byte, fs) == w.finance.fans;

        // 4. The competitions of the user that ended are the ones the game has marked as settled, with their stage and prize. Two exceptions: one
        // that ended on the dump's own date is settled later that day, and the entries are cleared by the 1 July step.
        if (pes::ml::date_month(w.date) == 7 && pes::ml::date_day(w.date) == 1) continue;
        const std::vector<int> ended = pes::ml::finished_user_competitions(w);
        const auto last_date = [&](int reg) {
          int64_t d = 0;
          for (const auto& m : w.matches) if (m.reg == reg) d = std::max(d, pes::ml::day_number(m.date));
          return d;
        };
        const int64_t today = pes::ml::day_number(w.date);
        for (int reg : ended) {
          if (w.reg_words.at(reg).w230 != 0) continue;
          const auto e = std::find_if(w.finance.entries.begin(), w.finance.entries.end(), [&](const auto& x) { return x.reg == reg && x.done; });
          if (e == w.finance.entries.end()) { ++open_today; CHECK(last_date(reg) == today); continue; }
          const auto& rw = w.reg_words.at(reg);
          const int stage = pes::ml::competition_place(w, reg, w.user_team()->handle);
          const auto* row = tab.competitions.kickoff.find(reg);
          CHECK(row && stage == e->stage && pes::ml::prize_for_stage(row->prizes, rw.type, rw.w304, rw.w308, stage) == e->prize);
          ++settled;
        }
        for (const auto& e : w.finance.entries)  // a settled one that is not listed has the next season's records by now
          if (e.done && std::find(ended.begin(), ended.end(), e.reg) == ended.end()) { ++replaced; CHECK(last_date(e.reg) > today); }
      }
    }
    std::printf("fan counter: %d of %d dumps equal; ended competitions: %d settled with the game's prize, %d ended today, %d with new records\n", eq, tot,
                settled, open_today, replaced);
    CHECK(tot >= 100 && eq == tot && settled >= 200);
  }
  return fails ? 1 : 0;
}

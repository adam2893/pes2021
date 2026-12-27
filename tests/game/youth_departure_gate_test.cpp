// T7 A1-1 (session 136): the overage youth departure (Retirement_PostPlayerLeaves 0x140FD0F20, read session 135) through the switches
// themselves, on the game's world of 30 June 2022 (probe 47 dump 11). A state-3 record of age 20 or more is posted (summer: replaced as a
// regen; 31 December: the leave operation, state 4) when the call's gate allows it and no mode-0 queued deal holds the player
// (Transfer_PlayerHasQueuedDeal 0x140EE9F10). The gate is Competition_Team_IccEligible of the record's club (the manager's club for a
// record at no club) against the call's argument: 1 on 30 June, 0 on 31 December.
// Acceptance criteria, written before the test:
//  summer (run_season_switch): at an ICC-eligible club -> regen; at a club that is not -> kept; at an eligible club with a queued deal ->
//    kept; at no club -> regen exactly when the manager's club is eligible.
//  winter (run_winter_switch): at a club that is not eligible -> state 4; at an eligible club -> kept in state 3; at a club that is not
//    eligible with a queued deal -> kept; at no club -> state 4 exactly when the manager's club is not eligible.
// The game's summer result for the real records (24 of 24 overage regens) is c26b_release_test criterion 3; this test covers the
// branches dump 11 does not exercise (rostered youth, queued deals, the winter call).
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/user_tracker.h"
#include "pc/editdata.h"
#include "team/rating.h"
#include "pc/exe_tables.h"

namespace pes::ml {
// The 1 January step's switch (winter_switch.cpp; declared for ml_day.cpp only).
size_t run_winter_switch(World& w, const MlTables& t, pes::competition::Xorshift128& rng, int new_year, std::vector<std::string>* agent_issues);
size_t winter_youth_path(World& w, const MlTables& t, pes::competition::Xorshift128& rng, std::vector<std::string>* unsupported);
}  // namespace pes::ml

namespace ml = pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static bool rostered(const ml::World& w, uint32_t idx) {
  for (const ml::Team& tm : w.teams)
    for (uint32_t r : tm.roster) if (r == idx) return true;
  return false;
}

// Puts the record on the club's roster as its club's state-3 youth, out of the flag paths (bit 26 and the countdown clear).
static void place(ml::World& w, uint32_t idx, int club) {
  ml::Player& p = w.players[idx];
  p.w13c = (p.w13c & ~0x6400000Fu) | 3u;
  if (club < 0) return;
  w.teams[size_t(club)].roster.push_back(idx);
  p.club164 = p.team0 = w.teams[size_t(club)].handle;
}

static void queue_deal(ml::World& w, uint32_t idx) {
  ml::Contract c;
  c.kind = ml::kContractPlayer;
  c.subject = idx;
  w.deals.queued.push_back({ml::register_contract(w.deals.station, c, 4)});
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const ml::MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.development.regen.complete() || !t.development.season_dev.complete() || !t.development.rating.complete()) { std::printf("tables not loaded\n"); return 1; }
  const auto r11 = slurp(std::string(priv) + "/probe47/edit47_11.bin");
  if (r11.empty()) { std::printf("probe 47 dump 11 missing, skipped\n"); return 77; }
  const ml::World a0 = pes::platform::load_ml_world(r11);

  // Four unrostered overage youth (state 3, age 20 to 30, no flag). The user's youth intake (pes::team::youth_intake) keeps the best 20 or
  // more of the state-3 pool by rating and releases the rest, which would mask the gate: the copy gives the four the rating inputs of the
  // pool's best record, so the intake keeps them.
  auto intake_rating = [&](const ml::World& w, uint32_t i) {
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
    return pes::team::position_rating(g, t.development.rating, 0xD, 2);
  };
  std::vector<uint32_t> youth;
  uint32_t best = UINT32_MAX;
  for (uint32_t i = 0; i < a0.players.size(); ++i) {
    const ml::Player& p = a0.players[i];
    if (!a0.dev[i].present || (p.w13c & 0xF) != 3) continue;
    if (best == UINT32_MAX || intake_rating(a0, i) > intake_rating(a0, best)) best = i;
    if (youth.size() < 4 && p.age >= 20 && p.age <= 30 && !(p.w13c >> 26 & 1) && !rostered(a0, i)) youth.push_back(i);
  }
  CHECK(youth.size() == 4 && best != UINT32_MAX);
  if (fails) return 1;
  ml::World a = a0;
  for (uint32_t i : youth) std::copy_n(a0.dev[best].f.begin(), pes::team::kGetters, a.dev[i].f.begin());
  int icc = -1, non = -1;
  for (size_t k = 0; k < a.teams.size() && (icc < 0 || non < 0); ++k) {
    const ml::Team& tm = a.teams[k];
    if (!ml::is_club_team(tm) || tm.user) continue;
    if (ml::icc_eligible(a, t.competitions, tm.handle)) { if (icc < 0) icc = int(k); } else if (non < 0) non = int(k);
  }
  const ml::Team* ut = ml::detail::manager_team(a);
  const bool user_icc = ut && ml::icc_eligible(a, t.competitions, ut->handle);
  std::printf("youth %zu, eligible club %d, ineligible club %d, manager's club eligible %d\n", youth.size(), icc, non, int(user_icc));
  CHECK(youth.size() == 4 && icc >= 0 && non >= 0);
  if (fails) return 1;

  // Summer.
  {
    ml::World w = a;
    place(w, youth[0], icc);
    place(w, youth[1], non);
    place(w, youth[2], icc);
    queue_deal(w, youth[2]);
    place(w, youth[3], -1);
    std::vector<int> age0;
    for (uint32_t i : youth) age0.push_back(w.players[i].age);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    (void)ml::run_season_switch(w, t, rng);
    auto regen = [&](size_t k) { return w.players[youth[k]].age < age0[k]; };  // a regen is reset younger; a kept record ages
    std::printf("summer: eligible %d, ineligible %d, eligible+queued %d (queue %zu), no club %d\n", int(regen(0)), int(regen(1)), int(regen(2)),
                w.deals.queued.size(), int(regen(3)));
    CHECK(regen(0));
    CHECK(!regen(1));
    CHECK(!regen(2));
    CHECK(regen(3) == user_icc);
  }

  // Winter (the 31 December call; the departures run before the renewals and the regen pass).
  {
    ml::World w = a;
    place(w, youth[0], non);
    place(w, youth[1], icc);
    place(w, youth[2], non);
    queue_deal(w, youth[2]);
    place(w, youth[3], -1);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    (void)ml::run_winter_switch(w, t, rng, 2023, nullptr);
    auto state = [&](size_t k) { return int(w.players[youth[k]].w13c & 0xF); };
    std::printf("winter states: ineligible %d, eligible %d, ineligible+queued %d, no club %d\n", state(0), state(1), state(2), state(3));
    CHECK(state(0) == 4);
    CHECK(state(1) == 3);
    CHECK(state(2) == 3);
    CHECK(state(3) == (user_icc ? 3 : 4));
  }

  // T7 A1-V3 (session 145): a flagged player of the manager's own club leaves on 31 December exactly when that club is not eligible, like any other
  // club's. Emulated Retirement_PostPlayerLeaves on probe 114's 31 December 2023 with the manager moved to club 116: 674 records posted, 673 left in the
  // port, the one missing being the manager's (private-reference/t7/w2/leaves.py).
  for (const int club : {non, icc}) {
    ml::World w = a;
    for (ml::Team& tm : w.teams) tm.user = false;
    ml::Team& mine = w.teams[size_t(club)];
    mine.user = true;
    w.manager_club = mine.handle;
    const auto own = std::find_if(mine.roster.begin(), mine.roster.end(), [&](uint32_t i) { return !ml::on_loan(w.players[i]) && !(w.players[i].w13c >> 26 & 1); });
    CHECK(own != mine.roster.end());
    if (fails) return 1;
    const uint32_t idx = *own;
    w.players[idx].w13c |= 1u << 26;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    (void)ml::run_winter_switch(w, t, rng, 2023, nullptr);
    const bool waits = w.players[idx].w13c >> 26 & 1;  // the leave operation clears the flag; a player who waits for 30 June keeps it
    std::printf("winter, manager's club eligible %d: flagged player waits %d\n", int(club == icc), int(waits));
    CHECK(waits == (club == icc));
  }

  // The 1 January youth path (search on): a state-4 record's count (+0x13C bits 29-30) goes down by one, then every record at 0 is reset, those that just
  // reached it included. Game: all 26 state-4 records of 31 December 2023 with count 1 are youths on 1 February 2024 (probe 114); 17 of 17 on probe 51.
  {
    ml::World w = a;
    std::vector<uint32_t> free;
    for (uint32_t i = 0; i < w.players.size() && free.size() < 3; ++i) if (w.dev[i].present && (w.players[i].w13c & 0xF) == 2 && w.players[i].age >= 30) free.push_back(i);
    CHECK(free.size() == 3);
    if (fails) return 1;
    for (uint32_t k = 0; k < 3; ++k) w.players[free[k]].w13c = (w.players[free[k]].w13c & ~0x6000000Fu) | 4u | k << 29;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    (void)ml::winter_youth_path(w, t, rng, nullptr);
    std::printf("winter countdown: ages after counts 0, 1, 2: %d %d %d\n", w.players[free[0]].age, w.players[free[1]].age, w.players[free[2]].age);
    CHECK(w.players[free[0]].age == 16 && w.players[free[1]].age == 16);
    CHECK(w.players[free[2]].age >= 30 && (w.players[free[2]].w13c & 0xF) == 4 && (w.players[free[2]].w13c >> 29 & 3) == 1);
  }

  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}

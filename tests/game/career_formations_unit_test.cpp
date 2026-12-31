// Constructor stage K4: unit checks of ml::formation_positions (block 0, kind 0 only) and match::auto_lineup with locked starters.
#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

#include "match/match_day.h"
#include "ml/career_formations.h"
#include "ml/squad.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  // team 7: tactic 1 in block 0, tactic 2 in block 1; team 8: only a block 1 tactic
  const std::vector<pesdb::Tactic> tactics = {{1, 7, 0}, {2, 7, 1u << 24}, {3, 8, 1u << 24}};
  std::vector<pesdb::TacticSlot> slots;
  for (uint8_t s = 0; s < 11; ++s) {
    slots.push_back({1, uint32_t(s + 1), 0, 0, s, 0});   // kind 0 of tactic 1: codes 1..11
    slots.push_back({1, 99, 0, 0, s, 1});                 // kind 1: ignored
    slots.push_back({2, uint32_t(20 + s), 0, 0, s, 0});  // block 1: ignored
  }
  const auto loaded = ml::load_tactics(tactics, slots, {});
  CHECK(loaded.size() == 1 && loaded.count(7));  // team 8's tactic has no formation rows
  CHECK(loaded.at(7)[0].position(0, 0) == 1 && loaded.at(7)[0].position(0, 10) == 11 && loaded.at(7)[0].position(1, 0) == 99);
  CHECK(loaded.at(7)[1].position(0, 0) == 20 && loaded.at(7)[2] == loaded.at(7)[0]);

  // a 12-player squad, every player able to play every position: with slots 0-9 kept, only slot 10 is picked and it is a player not kept
  match::SimTeam t;
  for (int k = 0; k < 12; ++k) {
    match::SimPlayer p;
    p.g.fill(2);
    p.g[0] = k == 0 ? 0 : 5;
    t.roster.push_back(p);
  }
  t.pos = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  std::array<int, 11> keep;
  for (int k = 0; k < 11; ++k) keep[size_t(k)] = k < 10 ? k : -1;
  team::RatingTables rt;  // empty tables: candidate scores 0, the order is the roster order
  const auto xi = match::auto_lineup(t, rt, keep);
  bool kept = true;
  for (int k = 0; k < 10; ++k) kept = kept && xi[size_t(k)] == k;
  CHECK(kept);
  CHECK(xi[10] == 10 || xi[10] == 11);

  // auto_lineup_slots: formation positions 0..10, two identical specialists per position (players i and i + 11, flag 2 at position i
  // only, registered there). Whichever twin the XI takes at slot k, the bench rounds put the other at slot 11 + k (one pick per position
  // per round, slots in order); with cap 0x17 the quotas (3, 6, 2) never bind, no swap fires (the twins tie) and the sort by registered
  // position keeps that order.
  match::SimTeam tw;
  for (int k = 0; k < 22; ++k) {
    match::SimPlayer p;
    p.g.fill(0);
    p.g[0] = k % 11;
    tw.roster.push_back(p);
  }
  static constexpr int kField[13] = {13, 10, 11, 12, 6, 7, 8, 9, 5, 3, 4, 2, 1};  // position code -> getter id of its flag
  for (int k = 0; k < 22; ++k) tw.roster[size_t(k)].g[size_t(kField[k % 11])] = 2;
  for (int k = 0; k < 11; ++k) tw.pos[size_t(k)] = uint8_t(k);
  for (int cap : {7, 0x17}) {
    const auto s = match::auto_lineup_slots(tw, rt, cap);
    bool twins = true;
    for (int k = 0; k < 11; ++k)
      twins = twins && s[size_t(k)] >= 0 && s[size_t(k)] % 11 == k && s[size_t(11 + k)] >= 0 && s[size_t(11 + k)] % 11 == k &&
              s[size_t(k)] != s[size_t(11 + k)];
    bool empty_tail = true;
    for (int k = 22; k < 40; ++k) empty_tail = empty_tail && s[size_t(k)] == -1;
    CHECK(twins && empty_tail);
  }
  // Regression (2026-11-28, a 9-hour hang): a team without formation positions (every slot code out of range, as an Original Lineup user
  // club before its positions were set) must not loop forever in the bench rounds. It returns, and no player is placed twice.
  {
    match::SimTeam np = tw;
    np.pos.fill(0xFF);
    const auto s = match::auto_lineup_slots(np, rt, 0x17);
    std::vector<int> seen(np.roster.size(), 0);
    for (int x : s) if (x >= 0 && size_t(x) < seen.size()) ++seen[size_t(x)];
    bool at_most_once = true;
    for (int c : seen) at_most_once = at_most_once && c <= 1;
    CHECK(at_most_once);
  }
  // Mode 1 against mode 3 (synthetic; empty rating tables, so every position rating with condition != 2 clamps to 40 and the variant
  // totals S, cond, reg, F are equal unless a test sets them). Formation codes 1..11 (no goalkeeper slot), players 0-9 locked in slots
  // 0-9 and scored below the two candidates (no flag at code 11, condition 0); slot 10 (code 11, flag getter 2) is open. Candidates A
  // (index 10) and B (index 11), registered position 5 like the rest.
  auto pair_team = [&](int flag_a, int flag_b, int cond_a, int cond_b, int stamina_a) {
    match::SimTeam s;
    for (int k = 0; k < 12; ++k) {
      match::SimPlayer p;
      p.g.fill(0);
      p.g[0] = 5;
      p.cond = 0;
      s.roster.push_back(p);
    }
    s.roster[10].g[2] = flag_a; s.roster[10].cond = cond_a; s.roster[10].stamina = stamina_a;
    s.roster[11].g[2] = flag_b; s.roster[11].cond = cond_b;
    for (int k = 0; k < 11; ++k) s.pos[size_t(k)] = uint8_t(k + 1);
    return s;
  };
  std::array<int, 11> keep10;
  for (int k = 0; k < 11; ++k) keep10[size_t(k)] = k < 10 ? k : -1;
  // With empty tables a position rating is 67, moved by the condition factor (conditions 0, 1, 3, 4: 61, 64, 70, 73; condition 2: 67).
  {  // score weight of criterion 1 (0x14297E3E0): mode 3 = 10, mode 1 = 5. A: flag 2, cond 1; B: flag 1, cond 2. Mode 3: A 20 + 2 + 1 + 1
     // + 64 + 64 = 152, B 10 + 2 + 2 + 2 + 67 + 67 = 150: A first. Mode 1: A 142, B 145: B first.
    const auto s = pair_team(2, 1, 1, 2, 100);
    const auto o3 = match::detail::candidate_order(s, 11, rt, match::kLineupRebuild);
    const auto o1 = match::detail::candidate_order(s, 11, rt, match::kLineupRepair);
    CHECK(o3.size() == 12 && o3[0] == 10 && o3[1] == 11);
    CHECK(o1.size() == 12 && o1[0] == 11 && o1[1] == 10);
    // Mode 4 ("By Form"): criteria 4 and 5, the form, weigh 5 each. A 10 + 5 + 5 + 2 + 64 + 64 = 150, B 5 + 10 + 10 + 2 + 67 + 67 = 161: B first.
    const auto o4 = match::detail::candidate_order(s, 11, rt, match::kLineupByForm);
    CHECK(o4.size() == 12 && o4[0] == 11 && o4[1] == 10);
  }
  {  // Lineup_VariantBetter (0x1415041A0, weights 0x14297E438): the mode's weighted sum, the flag rule and the ties
    using T = match::detail::VariantTotals;
    const T a{100, 11, 0, 11, 10, 1089}, cond_up{100, 11, 0, 11, 12, 1089}, s_up{101, 11, 0, 11, 10, 1089};
    CHECK(match::detail::variant_better(a, cond_up, match::kLineupRebuild));   // mode 3 weighs cond (3)
    CHECK(!match::detail::variant_better(a, cond_up, match::kLineupRepair));   // mode 1 weighs S only: a tie keeps the first variant
    CHECK(match::detail::variant_better(a, s_up, match::kLineupRepair) && match::detail::variant_better(a, s_up, match::kLineupRebuild));
    CHECK(!match::detail::variant_better(a, a, match::kLineupRepair) && !match::detail::variant_better(a, a, match::kLineupRebuild));
    const T reg_up{100, 11, 1, 11, 10, 1089};
    CHECK(match::detail::variant_better(a, reg_up, match::kLineupRepair));  // equal sums: reg ascending decides in every mode
    const T more_flags{100, 11, 0, 12, 10, 1089}, fewer_flags_better_s{150, 11, 0, 10, 10, 1089};
    CHECK(!match::detail::variant_better(more_flags, fewer_flags_better_s, match::kLineupRepair));  // a.flag > b.flag: never replaced
    CHECK(!match::detail::variant_better(more_flags, fewer_flags_better_s, match::kLineupRebuild));
    const T form{100, 11, 0, 11, 11, 1089}, strength{110, 11, 0, 11, 10, 1089};  // mode 4 weighs form 10 and strength 1: equal sums, form decides
    CHECK(match::detail::variant_better(strength, form, match::kLineupByForm) && !match::detail::variant_better(form, strength, match::kLineupByForm));
  }
  {  // stamina scaling (0x141503A71, mode 3 only): A: flag 2, stamina 10 (criteria 6 and 7 scaled 40 -> 27); B: flag 1. Equal variants.
    const auto s = pair_team(2, 1, 1, 1, 10);
    CHECK(match::auto_lineup(s, rt, keep10, match::kLineupRebuild)[10] == 11);  // scaled: A 78, B 94
    CHECK(match::auto_lineup(s, rt, keep10, match::kLineupRepair)[10] == 10);   // unscaled: A 94, B 89
    const auto full = pair_team(2, 1, 1, 1, 100);
    CHECK(match::auto_lineup(full, rt, keep10, match::kLineupRebuild)[10] == 10);  // the same squad at full stamina: A
  }

  // repair_lineup_slots (Team_AutoSelectLineup mode 1) on the twin squad tw (22 players, XI 0-10, bench 11-21).
  auto map_of = [](std::initializer_list<int> v) {
    std::array<int, 40> m;
    m.fill(-1);
    size_t k = 0;
    for (int x : v) m[k++] = x;
    return m;
  };
  {  // no fill needed: a full, valid map comes back unchanged, whatever the bench order
    auto m = map_of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11});
    CHECK(match::repair_lineup_slots(tw, rt, m, 0x17) == m);
  }
  {  // an empty starter slot: filled (by position 5's other twin, 16), the bench keeps its order without the filler and closes up; entries
     // past the roster count are cleared
    auto m = map_of({0, 1, 2, 3, 4, -1, 6, 7, 8, 9, 10, 21, 16, 20, 19, 18, 17, 15, 14, 13, 12, 11, 5});
    m[30] = 35;  // stale entry above the roster count
    const auto r = match::repair_lineup_slots(tw, rt, m, 0x17);
    CHECK(r[5] == 5 || r[5] == 16);
    std::vector<int> bench(r.begin() + 11, r.begin() + 22), want;
    for (int x : {21, 16, 20, 19, 18, 17, 15, 14, 13, 12, 11, 5}) if (x != r[5]) want.push_back(x);
    CHECK(bench == want);
    bool tail = true;
    for (size_t k = 22; k < 40; ++k) tail = tail && r[k] == -1;
    CHECK(tail);
  }
  {  // an unavailable starter: cleared and refilled from the bench; an unavailable player is not taken from the bench and ends up last
    match::SimTeam u = tw;
    u.roster[3].available = false;
    u.roster[15].available = false;
    const auto m = map_of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21});
    const auto r = match::repair_lineup_slots(u, rt, m, 0x17);
    CHECK(r[3] == 14);  // position 3's available twin
    CHECK(std::find(r.begin(), r.begin() + 11, 3) == r.begin() + 11);
    CHECK(r[20] == 3 || r[21] == 3);
    CHECK(r[20] == 15 || r[21] == 15);
    std::vector<int> bench(r.begin() + 11, r.begin() + 20);
    CHECK(bench == (std::vector<int>{11, 12, 13, 16, 17, 18, 19, 20, 21}));  // old order, without 14 (filler) and 15 (unavailable)
  }
  {  // a bench entry past the roster count marks the map for a fill even when the XI is intact; the result is the closed-up bench
    auto m = map_of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, -1, 13, 14, 15, 16, 17, 18, 19, 20, 21});
    const auto r = match::repair_lineup_slots(tw, rt, m, 0x17);
    CHECK(r == map_of({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21}));
  }

  // ml::remove_and_repair: the threshold of Team_Squad_RemovePlayer (repair only with more than 10 players left)
  for (const int size : {11, 12}) {
    ml::World w;
    w.players.resize(size_t(size));
    w.dev.resize(size_t(size));
    for (auto& d : w.dev) { d.f.fill(0); d.f[0] = 5; }
    for (int k = 0; k < size; ++k) w.dev[size_t(k)].f[size_t(kField[k % 11])] = 2;
    ml::Team t;
    for (int k = 0; k < size; ++k) t.roster.push_back(uint32_t(k));
    t.tactics.set_positions({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10});
    t.slots.fill(0xFF);
    for (int k = 0; k < size; ++k) t.slots[size_t(k)] = uint8_t(k);
    CHECK(ml::remove_and_repair(w, t, 4, rt));
    if (size == 11) {  // 10 left: renumbered, the hole stays in slot 4
      CHECK(t.slots[4] == 0xFF && t.slots[5] == 4 && t.slots[10] == 9 && t.slots[11] == 0xFF);
    } else {  // 11 left: player 11 (now index 10) fills slot 4
      CHECK(t.slots[4] == 10 && t.slots[5] == 4 && t.slots[11] == 0xFF);
    }
  }
  CHECK(!ml::remove_and_repair(ml::World{}, *std::make_unique<ml::Team>(), 1, rt));

  {  // the set-piece takers: a holder in the eleven stays, role 2 never doubles role 1, else the best available one; a goalkeeper's slot counts 1
    match::SimTeam team;
    team.pos = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    team.roster.resize(12);
    team.roster[9].available = false;
    std::array<int, 40> places;
    places.fill(-1);
    for (int k = 0; k < 12; ++k) places[size_t(k)] = k;
    const auto score = [](int role, int k) { return k == 0 ? 99 : k == 9 ? 95 : role == 5 && k == 3 ? 90 : k == 7 ? 80 : k == 8 ? 79 : 50; };
    CHECK((match::lineup_takers(team, places, {-1, -1, -1, -1, -1, -1}, score) == std::array<int, 6>{0, 7, 8, 7, 7, 3}));
    CHECK((match::lineup_takers(team, places, {4, 5, 5, 11, 9, 6}, score) == std::array<int, 6>{4, 5, 7, 7, 9, 6}));  // 11 is on the bench; 9 stays though injured
    for (auto& p : team.roster) p.available = false;
    CHECK(match::lineup_takers(team, places, {-1, -1, -1, -1, -1, -1}, score)[3] == 0);  // nobody available: the first place
  }
  {  // a removal renumbers the takers with the slots; one that leaves keeps his number until the choice
    ml::Team t;
    t.slots.fill(0xFF);
    for (int k = 0; k < 12; ++k) t.slots[size_t(k)] = uint8_t(k);
    t.tactics.takers = {3, 4, 5, 11, 0xFF, 0};
    ml::squad_detail::renumber_after_removal(t, 4);
    CHECK((t.tactics.takers == std::array<uint8_t, 6>{3, 4, 4, 10, 0xFF, 0}));
  }
  {  // the score of a role: averaged terms, then the added ones; truncated and kept within 40 to 99
    team::RatingTables terms;
    terms.stat_terms = {{13, 1, false, 1.5f}, {13, 2, false, 0.5f}, {13, 3, true, 5.0f}, {22, 1, false, 9.0f}};
    const auto value = [](int field) { return field == 1 ? 80 : field == 2 ? 71 : 1; };
    CHECK(team::taker_score(0, value, terms) == 83);  // (120 + 35.5) / 2 + 5 + 0.5
    CHECK(team::taker_score(1, value, terms) == 40);
  }
  {  // an option needs its positions in the second or third formation
    team::TacticBlock b = team::first_block();
    CHECK(team::option_allowed(b, 3) && team::option_allowed(b, 9) && team::option_allowed(b, 16) && team::option_allowed(b, 12));
    for (size_t k = 0; k < 11; ++k) b.set_slot(1, k, 1, 0, 0), b.set_slot(2, k, 6, 0, 0);
    CHECK(!team::option_allowed(b, 4) && !team::option_allowed(b, 9) && team::option_allowed(b, 16));
    for (size_t k = 0; k < 5; ++k) b.set_slot(2, k, 1, 0, 0);
    CHECK(!team::option_allowed(b, 16));
  }

  // The in-season entry (ml::roster_remove on the World, MLTransfer_Player_RemoveFromTeam): the twin squad as World records, XI 0-10,
  // bench 11-21. Starter 3 leaves; his twin 14 is injured (days_out, player +0x148), so the slot takes another player, 14 is not taken
  // from the bench and goes last, the rest of the bench keeps its order and closes up, and slot 0 of the leaver is cleared.
  {
    ml::World w;
    w.players.resize(22);
    w.dev.resize(22);
    for (int k = 0; k < 22; ++k) { w.dev[size_t(k)].f.fill(0); w.dev[size_t(k)].f[0] = k % 11; w.dev[size_t(k)].f[size_t(kField[k % 11])] = 2; }
    w.players[14].days_out = 5;
    ml::Team t;
    t.kind = 7;
    t.handle = 0x4000;
    for (int k = 0; k < 22; ++k) t.roster.push_back(uint32_t(k));
    t.tactics.set_positions({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10});
    t.slots.fill(0xFF);
    for (int k = 0; k < 22; ++k) t.slots[size_t(k)] = uint8_t(k);
    w.teams.push_back(t);
    w.players[3].team0 = 0x4000;
    CHECK(ml::roster_remove(w, w.teams[0], 3, rt) && w.players[3].team0 == ml::kNoTeamSlot);
    const auto& s = w.teams[0].slots;  // roster indices after the removal: old k > 3 is k - 1 (14 -> 13)
    CHECK(s[3] != 0xFF && s[3] != 13);
    std::vector<int> bench;
    for (size_t k = 11; k < 40 && s[k] != 0xFF; ++k) bench.push_back(s[k]);
    CHECK(bench.size() == 10 && bench.back() == 13);
    std::vector<int> want;
    for (int x = 10; x <= 20; ++x) if (x != 13 && x != s[3]) want.push_back(x);
    want.push_back(13);
    CHECK(bench == want);
  }

  std::printf(fails ? "FAILED\n" : "career_formations_unit ok\n");
  return fails ? 1 : 0;
}

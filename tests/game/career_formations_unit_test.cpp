// Constructor stage K4: unit checks of ml::formation_positions (block 0, kind 0 only) and match::auto_lineup with locked starters.
#include <cstdio>

#include "match/match_day.h"
#include "ml/career_formations.h"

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
  const auto pos = ml::formation_positions(tactics, slots);
  CHECK(pos.size() == 1 && pos.count(7) && pos.at(7)[0] == 1 && pos.at(7)[10] == 11);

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
  std::printf(fails ? "FAILED\n" : "career_formations_unit ok\n");
  return fails ? 1 : 0;
}

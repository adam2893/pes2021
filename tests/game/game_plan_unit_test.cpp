// The rules of the game plan (ml/game_plan.h) on a squad made here: no game data. They pin the reading of the original's rules; the formations of the list were
// compared with its page (FINDINGS 2026-12-31).
#include <algorithm>
#include <cstdio>

#include "match/match_day.h"
#include "ml/career_formations.h"
#include "ml/game_plan.h"
#include "ml/squad.h"
#include "ml/world_save.h"

using namespace pes;
using ml::Team;
using ml::World;
using team::kNoTaker;
using team::TacticBlock;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static constexpr uint32_t kClub = 5u << 14;

// 23 men in order: places 1 to 11 start. `kSkill` is the one ability that the takers' scores read here, for every role.
static constexpr int kSkill = 9;
static World make_world() {
  World w;
  Team t;
  t.handle = kClub;
  t.kind = 1;
  t.user = true;
  t.tactics.blocks.fill(team::first_block());
  t.slots.fill(0xFF);
  for (uint32_t k = 0; k < 23; ++k) {
    ml::Player p;
    p.id30 = 1000 + k;
    p.team0 = kClub;
    p.age = 25;
    w.players.push_back(p);
    w.dev.emplace_back();
    w.dev.back().f[0] = k == 0 ? 0 : 5;
    w.dev.back().f[kSkill] = int(50 + k);
    t.roster.push_back(k);
    t.slots[k] = uint8_t(k);
  }
  t.captain = 4;
  t.tactics.takers = {5, 6, 7, 8, 9, 10};
  w.teams.push_back(t);
  w.manager_club = kClub;
  return w;
}

static team::RatingTables rating() {
  team::RatingTables r;
  for (const int stat : {13, 20, 21, 22}) {
    team::StatTerm x{};
    x.stat = decltype(x.stat)(stat);
    x.field = decltype(x.field)(kSkill);
    x.weight = 1;
    r.stat_terms.push_back(x);
  }
  return r;
}

static void formations() {
  TacticBlock b = team::first_block();
  const TacticBlock own = b;
  CHECK(ml::plan::formation_rows(b) == 15);
  // Every place of every formation of the list allows the position that stands there.
  for (size_t row = 1; row < 15; ++row) {
    CHECK(ml::plan::choose_formation(b, own, 0, row));
    for (size_t f = 0; f < 3; ++f)
      for (size_t s = 0; s < 11; ++s) {
        const auto at = b.place(f, s);
        const auto p = ml::plan::positions_at(b, f, s, at[0], at[1]);
        CHECK(b.position(f, s) == b.position(0, s));
        CHECK(b.position(f, s) == p.side || b.position(f, s) == p.middle);
      }
  }
  CHECK(!ml::plan::choose_formation(b, own, 0, 15));
  CHECK(ml::plan::choose_formation(b, own, 0, 0) && b == own);
  // Fluid: only the shown formation changes; the rows 1 and 2 copy the other two.
  b.set_fluid(true);
  CHECK(ml::plan::formation_rows(b) == 17);
  CHECK(ml::plan::choose_formation(b, own, 1, 3 + 7) && ml::plan::choose_formation(b, own, 2, 3 + 4));
  CHECK(b.positions(0) == own.positions(0) && b.positions(1) != b.positions(0) && b.positions(2) != b.positions(1));
  const auto second = b.positions(1), third = b.positions(2);
  TacticBlock c = b;
  CHECK(ml::plan::choose_formation(c, own, 0, 1) && c.positions(0) == second);
  CHECK(ml::plan::choose_formation(c, own, 0, 2) && c.positions(0) == third);
  c = b;
  CHECK(ml::plan::choose_formation(c, own, 2, 2) && c.positions(2) == second);
  // Places. A second left back is not allowed, a centre back is.
  b = own;
  CHECK(ml::plan::place_slot(b, 0, 1, 10, 10, 1) && b.position(0, 1) == 1);
  CHECK(!ml::plan::place_slot(b, 0, 1, 10, 10, 2));
  CHECK(!ml::plan::place_slot(b, 0, 0, 10, 50, 1) && !ml::plan::place_slot(b, 0, 3, 48, 50, 12));
  CHECK(b.positions(2) == b.positions(0) && b.place(1, 1) == b.place(0, 1));   // not fluid: the same three times
  {
    TacticBlock x = b;
    CHECK(ml::plan::exchange_places(x, 0, 1, 9) && x.position(0, 1) == b.position(0, 9) && x.place(0, 9) == b.place(0, 1) && x.place(2, 9) == b.place(2, 9));
    CHECK(!ml::plan::exchange_places(x, 0, 0, 9) && !ml::plan::exchange_places(x, 0, 3, 11));
    x.set_fluid(true);
    CHECK(ml::plan::exchange_places(x, 1, 2, 3) && x.positions(0) != x.positions(1));
  }
  // The names of the list are those of the formations' own lines.
  static constexpr const char* kNames[] = {"4-5-1 ( 4-2-3-1 )", "4-5-1 ( 4-1-4-1 )", "4-5-1 ( 4-3-2-1 )", "4-4-2 ( 4-2-2-2 )", "4-4-2 ( 4-3-1-2 )", "4-3-3 ( 4-2-1-3 )", "4-3-3 ( 4-1-2-3 )",
                                           "3-6-1 ( 3-2-4-1 )", "3-5-2 ( 3-2-3-2 )", "3-5-2 ( 3-3-2-2 )", "3-4-3 ( 3-2-2-3 )", "5-4-1 ( 5-2-2-1 )", "5-3-2 ( 5-2-1-2 )", "5-3-2 ( 5-3-2 )"};
  for (size_t row = 1; row < 15; ++row) {
    TacticBlock x = own;
    CHECK(ml::plan::choose_formation(x, own, 0, row));
    if (ml::plan::formation_text(x, 0, true) != kNames[row - 1]) std::printf("  row %zu: %s, the list says %s\n", row, ml::plan::formation_text(x, 0, true).c_str(), kNames[row - 1]);
    CHECK(ml::plan::formation_text(x, 0, true) == kNames[row - 1]);
  }
  {  // One who can play only on the right in midfield, as in the running original: the five zones that stayed dark for J. Doku are among the twelve.
    std::array<int, 13> can{};
    can[0] = 2;
    CHECK(ml::plan::dark_zones(can, false).size() == 12);
    can[7] = 2;
    const auto dark = ml::plan::dark_zones(can, false);
    CHECK(dark.size() == 11 && std::none_of(dark.begin(), dark.end(), [](const auto& z) { return z.depth0 == 16 && z.across0 == 84; }));
  }
  const auto other = b.positions(1);
  // Styles set one formation, or all three when fluid, and leave what they do not name.
  b.slider(2) = 6;
  CHECK(ml::plan::choose_style(b, 0) && b.slider(0) == 10 && b.slider(2) == 6 && b.flag(4) == 1 && b.positions(1) == other);
  CHECK(ml::plan::choose_style(b, 8) && b.slider(1) == 1 && b.slider(2) == 3 && b.slider(4) == 3);
  b.set_fluid(true);
  CHECK(ml::plan::choose_style(b, 0) && b.positions(1) != own.positions(1));
  CHECK(!ml::plan::choose_style(b, 9) && !ml::plan::set_slider(b, 4, 4) && ml::plan::set_slider(b, 0, 10) && !ml::plan::set_switch(b, 7, true));
}

static void eleven() {
  World w = make_world();
  const auto r = rating();
  Team p = w.teams[0];
  // Captain and the taker of role 0 leave the eleven: both roles go to the best of the new one, who came in.
  p.tactics.joins = {4, 9, kNoTaker};
  p.tactics.takers[0] = 4;
  CHECK(ml::plan::exchange(w, p, 0, 4, 22, r));
  CHECK(p.slots[4] == 22 && p.slots[22] == 4 && p.captain != 4 && p.tactics.takers[0] == 22);
  CHECK(p.tactics.joins[0] == kNoTaker && p.tactics.joins[1] == 9);
  // Who becomes the goalkeeper joins no attack, and the others move up.
  p.tactics.joins = {9, 8, kNoTaker};
  CHECK(ml::plan::exchange(w, p, 0, 0, 9, r));
  CHECK(p.slots[0] == 9 && p.tactics.joins[0] == 8 && p.tactics.joins[1] == kNoTaker);
  // Corner takers are not looked for in the goal.
  p.tactics.takers = {8, 6, 7, 5, 5, 8};
  w.dev[9].f[kSkill] = 99;
  CHECK(ml::plan::exchange(w, p, 0, 5, 20, r));
  CHECK(p.tactics.takers[3] == 22 && p.tactics.takers[4] == 22);
  // Roles 1 and 2 never have the same man.
  CHECK(ml::plan::set_taker(w, p, 1, 7, r) && p.tactics.takers[1] == 7 && p.tactics.takers[2] != 7);
  CHECK(!ml::plan::set_taker(w, p, 1, 5, r) && !ml::plan::set_captain(p, 5) && ml::plan::set_captain(p, 7));
  CHECK(ml::plan::set_joins(p, 0, 7) && !ml::plan::set_joins(p, 1, 7) && !ml::plan::set_joins(p, 1, 9));
  // An injured man comes neither in nor into the goal, but two starters may change places.
  w.players[15].days_out = 10;
  w.players[6].days_out = 10;
  CHECK(!ml::plan::exchange(w, p, 0, 3, 15, r) && !ml::plan::exchange(w, p, 0, 0, 6, r) && ml::plan::exchange(w, p, 0, 3, 6, r));
  // An instruction about a man goes with him.
  CHECK(!ml::plan::set_instruction(p, 0, 0, 8) && !ml::plan::set_instruction(p, 0, 0, 16) && !ml::plan::set_instruction(p, 0, 2, 14, uint8_t(7)));
  CHECK(ml::plan::set_instruction(p, 0, 0, 8, uint8_t(7)) && ml::plan::set_instruction(p, 0, 2, 16));
  Team q = p;
  ml::plan::drop_lost_instructions(q);
  CHECK(q.tactics == p.tactics);
  const size_t at = size_t(std::find(q.slots.begin(), q.slots.end(), 7) - q.slots.begin());
  CHECK(ml::plan::exchange(w, q, 0, at, 21, r));
  ml::plan::drop_lost_instructions(q);
  CHECK(q.tactics.blocks[0].option(0) == 0 && q.tactics.blocks[0].option(2) == 16);
}

static void dragged() {
  team::TacticBlock b;
  team::apply_formation_preset(b, 0, 0);
  std::array<int, 3> men{};
  for (const uint8_t p : b.positions()) if (p) ++men[p < 4 ? 0 : p < 9 ? 1 : 2];
  const uint8_t back = 1, middle = 5, front = 12;
  CHECK(ml::plan::lines_allow(b, 0, back, 2) && ml::plan::lines_allow(b, 0, back, middle) == (men[0] > 2 && men[1] < 6));
  while (men[2] > 1) {   // the last forward stays one
    for (size_t s = 0; s < 11; ++s)
      if (b.position(0, s) >= 9) { b.set_slot(0, s, 4, 20, 50); break; }
    --men[2];
  }
  CHECK(!ml::plan::lines_allow(b, 0, front, middle) && ml::plan::lines_allow(b, 0, front, 9));
}

static void kept() {
  World w = make_world();
  const auto r = rating();
  Team p = w.teams[0];
  CHECK(ml::plan::choose_style(p.tactics.blocks[1], 4) && ml::plan::set_joins(p, 0, 3) && ml::plan::set_instruction(p, 1, 1, 10, uint8_t(9)));
  p.tactics.support = {2, 1, 1, 1, 1, match::kLineupByForm};
  CHECK(ml::store_game_plan(w, 2, p) && !ml::store_game_plan(w, 3, p));
  CHECK(w.stored_plans[2].used && w.stored_plans[2].team == kClub && !w.stored_plans[0].used);
  // Loaded into a changed plan it is the stored one again.
  Team q = w.teams[0];
  CHECK(ml::plan::exchange(w, q, 0, 5, 15, r) && ml::plan::exchange(w, q, 0, 2, 7, r));
  ml::plan::load(w, q, w.stored_plans[2], r);
  CHECK(std::equal(q.slots.begin(), q.slots.begin() + 11, p.slots.begin()) && q.tactics == p.tactics && q.captain == p.captain);
  // A man who has left is replaced by another; his part goes to somebody else.
  World gone = w;
  Team& club = gone.teams[0];
  club.roster.erase(club.roster.begin() + 9);
  ml::squad_detail::renumber_after_removal(club, 9);
  Team s = club;
  ml::plan::load(gone, s, gone.stored_plans[2], r);
  CHECK(std::all_of(s.slots.begin(), s.slots.begin() + 11, [&](uint8_t k) { return k < s.roster.size(); }));
  CHECK(s.tactics.blocks[1].option(1) == 0);
  // Written as a whole, only for his club and only when it is a plan of its squad.
  CHECK(ml::set_game_plan(w, q) && w.teams[0].tactics == p.tactics);
  Team bad = q;
  bad.slots[0] = bad.slots[1];
  CHECK(!ml::set_game_plan(w, bad));
  bad = q;
  bad.handle += 1u << 14;
  CHECK(!ml::set_game_plan(w, bad));
  // The setting for the eleven counts where the original asks it: 0 and 1 repair, the others choose anew.
  Team by_setting = w.teams[0], by_mode = w.teams[0];
  ml::choose_team_lineup(w, by_setting, r);
  ml::rebuild_team_lineup(w, by_mode, r, 0x17, match::kLineupByForm);
  CHECK(by_setting.slots == by_mode.slots);
  by_setting = by_mode = w.teams[0];
  by_setting.tactics.support.lineup = 0;
  ml::choose_team_lineup(w, by_setting, r);
  ml::repair_team_lineup(w, by_mode, r);
  CHECK(by_setting.slots == by_mode.slots);
  Team d = q;
  CHECK(ml::plan::choose_style(d.tactics.blocks[0], 2));
  ml::plan::restore_default(w, d, w.teams[0], r);
  CHECK(d.tactics.blocks == w.teams[0].tactics.blocks && d.tactics.support.switch_preset == 0 && d.tactics.support.substitutions == 2);
}

int main() {
  formations();
  eleven();
  dragged();
  kept();
  std::printf("game_plan_unit: %d failures\n", fails);
  return fails ? 1 : 0;
}

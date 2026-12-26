// src/game/ml/world_save.h without game data. Acceptance criteria, written first:
//  1. A world with non-default values in the fields the state hash leaves out (world_state.h: Player::stored_wage / stored_value,
//     Team::pool_first / search, World::club_team_lineup, manager_club, season_month, objective_latch, renew_thr, agents) and in a sample of
//     the others loads back with every one of them equal, with both generators' states; a re-save is byte-identical.
//  2. Fail closed: a flipped payload byte (checksum), a truncated save, another version, a foreign file and an empty input all throw.
//  3. A session snapshot without the second generator loads with none.
//  4. A career save leaves out the process-lifetime state (world_save.h): it loads with no generators, objective_latch 0, the renewal table
//     unset and the agents' index unbuilt, every persistent field equal (agents.difficulty and the search layers' clubs, cursors and sets
//     included, T7 W3), and re-saves byte-identically.
//  5. C26a: the loan bit round-trips through f14a, drives sim_team's post_draw, and a save with f148 byte 2 set does not load.
//  6. Days out round-trips through days_out; a save with f148 byte 0 set does not load.
//  7. IA1-2 (docs/integrated-audit-criteria-2026-12-12.md): the pending-event vector (World::player_events) round-trips in both save kinds.
//  8. T7 W3, the search layers at a career load (scout::reload_search_layers, 0x140F6DA40 / 0x140F9BF00): with unchanged ranking bytes the
//     four lists, cursors and sets come back as saved; a club whose byte moved to another band is in that band's list, at its place in the
//     one list of all layers, and nowhere else; cursors and sets stay, also a cursor past the end of a shorter list, whose next batch
//     hands out no club and starts the next set.
//  9. A career save loaded in the running program (keep_process_state): the latches and the renewal table of the career before it, the rest from
//     the save.
// The full-world continuation on a real career is season_run_test criterion 6.
#include <cstdio>
#include <stdexcept>
#include <vector>

#include "ml/calendar.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "ml/ml_day.h"
#include "scout/search_layers.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static bool throws(const std::vector<uint8_t>& b) {
  try { (void)load_world(b); } catch (const std::runtime_error&) { return true; }
  return false;
}

int main() {
  World w;
  w.players.resize(3);
  w.players[1].stored_wage = 1234; w.players[1].stored_value = 0xDEADBEEF; w.players[1].age = 31;
  w.players[2].loan_end = 0x0F070816; set_loan_flag(w.players[2], true);
  w.dev.resize(3);
  w.dev[2].pairs = {-100, 5, 0, 100}; w.dev[2].f[0x7F] = -7; w.dev[2].phase_mark = 0x12;
  w.teams.resize(2);
  w.teams[0].handle = 0x4001; w.teams[0].pool_first = true; w.teams[0].roster = {0, 2}; w.teams[0].cpu_budget = -5000000000LL;
  w.teams[0].search.w598 = 77; w.teams[0].search.related = {1, 2, 3}; w.teams[0].search.region3 = {9, 8, 7};
  w.teams[1].competitions[14] = {155, 33, 30, 20, 3, 7, 9, 61, 25, -2};  // a gap before it: slots keep their positions
  Match m; m.record = 4; m.reg = 17; m.goals.pen_home = 5; m.rules.extra_time = true; m.lineup[1] = {0, 2}; m.hour = 20;
  w.matches.push_back(m);
  calendar_add(w, 0x19, 0x1E060714); w.reg_teams[105] = {1, 2}; w.squad_meter.insert(2, 100);
  w.reg_words[3].below = 4; w.reg_words[3].next = 4; w.venue.pairs.push_back({300, 2, 9}); w.league_keys.push_back({30, {5, 6}});
  w.finance.loaded = true; w.finance.month_income = -(1LL << 40); w.finance.entries.push_back({8, 3, 100, 2, 1, true});
  w.objectives[87].squad_ref = 0x123456789ABCull; w.objectives[87].flag = 2;
  w.club_team_lineup = false; w.manager_club = 0x4001; w.season_month = 7; w.objective_latch[88] = 1; w.renew_thr[23] = -1; w.renew_thr_set = true;
  w.agents.layers[3].clubs = {0x4001}; w.agents.layers[3].set = 4; w.agents.layers[3].cursor = 1; w.agents.layers_built = true; w.agents.index.built = true; w.agents.difficulty = 2;
  { pes::scout::ClubPlan& p = w.agents.plans[0x4001]; p.team = 0x4001; p.tier = 9; p.average = 77; p.low[12] = 61; p.starters_at[3] = 2; p.squad = {{1, 5, 80, 4, 6, 33, 6u}}; p.starters = {0}; p.by_rating = {0}; p.by_pos[6] = {0}; p.id_sum = 0xFEDCBA98u; }
  w.streaks.losses = 4095; w.date = 0x0F070816; w.day = 365; w.year = 2022;
  w.training.resize(82); w.training[81].ref = 0x0001A4B200000123ull; w.training[81].kind = 0x17; w.training[81].weights[6] = -3;
  w.training[81].b104 = 5; w.training[81].appearances = 61; w.training[81].since_phase = 15;
  w.training[81].style = 12; w.training[81].style_progress = 0x28; w.training[81].style_progress0 = 7;
  w.player_events.pending = {{2, 19, 37, 0x1E060714, false, 0xFFFFFFFFu}, {1, 16, 5, 0x0F070816, true, 0x4001}};

  pes::competition::Xorshift128 rng;
  rng.s = {1, 2, 3, 0xFFFFFFFFu};
  pes::competition::XorshiftAlt alt = pes::competition::XorshiftAlt::from_seed(0x2F3D2);

  const std::vector<uint8_t> b = save_session(w, rng, &alt);
  const WorldSave s = load_world(b);
  const World& l = s.world;
  // 1.
  CHECK(l.players.size() == 3 && l.players[1].stored_wage == 1234 && l.players[1].stored_value == 0xDEADBEEF);
  CHECK(l.teams.size() == 2 && l.teams[0].pool_first && l.teams[0].search.w598 == 77 && l.teams[0].search.related[2] == 3 &&
        l.teams[0].search.region3[0] == 9 && l.teams[0].cpu_budget == -5000000000LL);
  CHECK(l.teams[1].competitions[13].reg == 0xFFFF && l.teams[1].competitions[14].reg == 155 && l.teams[1].competitions[14].points == 33 &&
        l.teams[1].competitions[14].away_wins == 9 && l.teams[1].competitions[14].goals_against == 25 && l.teams[1].competitions[14].away_goals == -2);
  CHECK(l.dev[2].pairs[0] == -100 && l.dev[2].f[0x7F] == -7 && l.dev[2].phase_mark == 0x12);
  CHECK(l.matches.size() == 1 && l.matches[0].goals.pen_home == 5 && l.matches[0].rules.extra_time && l.matches[0].lineup[1].size() == 2);
  CHECK(!l.club_team_lineup && l.manager_club == 0x4001 && l.season_month == 7 && l.objective_latch[88] == 1 && l.renew_thr[23] == -1 &&
        l.renew_thr_set);
  CHECK(l.agents.layers[3].clubs.size() == 1 && l.agents.layers[3].set == 4 && l.agents.layers_built && l.agents.index.built && l.agents.difficulty == 2);
  { const pes::scout::ClubPlan& p = l.agents.plans.at(0x4001); CHECK(p.team == 0x4001 && p.tier == 9 && p.average == 77 && p.low[12] == 61 && p.starters_at[3] == 2 && p.squad.size() == 1 && p.squad[0].age == 33 && p.squad[0].slot_pos == 6 && p.starters.size() == 1 && p.by_rating.size() == 1 && p.by_pos[6].size() == 1 && p.id_sum == 0xFEDCBA98u); }
  CHECK(l.finance.month_income == -(1LL << 40) && l.finance.entries.size() == 1 && l.finance.entries[0].done);
  CHECK(l.objectives[87].squad_ref == 0x123456789ABCull && l.streaks.losses == 4095 && l.day == 365 && l.year == 2022);
  CHECK(l.training.size() == 82 && l.training[81].ref == 0x0001A4B200000123ull && l.training[81].kind == 0x17 &&
        l.training[81].weights[6] == -3 && l.training[81].b104 == 5 && l.training[81].appearances == 61 && l.training[81].since_phase == 15 &&
        l.training[81].style == 12 && l.training[81].style_progress == 0x28 && l.training[81].style_progress0 == 7);
  // 7.
  auto same_pending = [&](const World& x) {
    if (x.player_events.pending.size() != 2) return false;
    for (size_t i = 0; i < 2; ++i) {
      const PendingEvent& a = x.player_events.pending[i]; const PendingEvent& e = w.player_events.pending[i];
      if (a.player != e.player || a.type != e.type || a.param != e.param || a.date != e.date || a.matured != e.matured || a.clubs != e.clubs || a.value != e.value) return false;
    }
    return true;
  };
  CHECK(same_pending(l));
  CHECK(same_pending(load_world(save_career(w)).world));
  CHECK(s.kind == SaveKind::SessionSnapshot && s.rng);
  CHECK(world_state::snapshot(l, *s.rng) == world_state::snapshot(w, rng));
  CHECK(s.rng->s == rng.s && s.rng->trace == nullptr);
  CHECK(s.alt && s.alt->s == alt.s);
  CHECK(save_session(l, *s.rng, &*s.alt) == b);
  // 2.
  {
    std::vector<uint8_t> c = b;
    c[c.size() / 2] ^= 0x40;
    CHECK(throws(c));
    CHECK(throws(std::vector<uint8_t>(b.begin(), b.end() - 1)));
    c = b;
    c[8] = uint8_t(kWorldSaveVersion + 1);
    CHECK(throws(c));
    c = b;
    c[0] = 'X';
    CHECK(throws(c));
    CHECK(throws({}));
  }
  // 3.
  CHECK(!load_world(save_session(w, rng, nullptr)).alt);
  // 4.
  {
    const std::vector<uint8_t> cb = save_career(w);
    const WorldSave c = load_world(cb);
    const World& cw = c.world;
    CHECK(c.kind == SaveKind::Career && !c.rng && !c.alt);
    CHECK(cw.objective_latch[88] == 0 && !cw.renew_thr_set && cw.renew_thr[23] == 0 && !cw.agents.index.built && cw.agents.plans.empty());
    CHECK(cw.agents.layers_built && cw.agents.layers[3].clubs == w.agents.layers[3].clubs && cw.agents.layers[3].cursor == 1 && cw.agents.layers[3].set == 4);
    CHECK(cw.agents.difficulty == 2 && cw.players[1].stored_value == 0xDEADBEEF && cw.teams[0].search.w598 == 77 && !cw.club_team_lineup &&
          cw.manager_club == 0x4001 && cw.season_month == 7 && cw.finance.month_income == -(1LL << 40));
    World fresh = w;  // the hash holds objective_latch ("objectives") and the renewal table ("misc"); reset as at a process start
    fresh.objective_latch = {};
    fresh.renew_thr = {};
    fresh.renew_thr_set = false;
    fresh.agents.index = {};
    fresh.agents.plans = {};
    CHECK(world_state::snapshot(cw, rng) == world_state::snapshot(fresh, rng));
    CHECK(save_career(cw) == cb);
    CHECK(cb.size() < b.size());
    // 9.
    World other, kept = cw;
    other.objective_latch[5] = 1; other.renew_thr[2] = 99; other.renew_thr_set = true; other.day = 12;
    keep_process_state(other, kept);
    CHECK(kept.objective_latch == other.objective_latch && kept.renew_thr == other.renew_thr && kept.renew_thr_set && save_career(kept) == cb);
  }
  // 8.
  {
    SearchLayerTables t;
    const std::array<std::array<uint8_t, 7>, 4> rows{{{8, 9, 1, 2, 3, 4, 5}, {6, 7, 2, 4, 6, 8, 10}, {3, 5, 3, 6, 9, 12, 15}, {0, 2, 4, 8, 12, 16, 20}}};
    for (size_t l = 0; l < 4; ++l) std::copy(rows[l].begin(), rows[l].end(), t.rows[l].begin());
    World x;
    std::array<pes::scout::SearchLayer, 4> saved;
    const std::array<std::vector<uint32_t>, 4> lists{{{12, 11}, {23, 21, 22}, {31}, {44, 41, 43, 42}}};
    const std::array<uint8_t, 4> byte{8, 6, 3, 0};
    for (size_t l = 0; l < 4; ++l) {
      saved[l].layer = int(l); saved[l].clubs = lists[l]; saved[l].cursor = uint32_t(l + 1); saved[l].set = 2 + int(l % 3);
      for (uint32_t club : lists[l]) x.club_rank_byte[club] = byte[l];
    }
    const auto kept = pes::scout::reload_search_layers(x, t, saved);
    for (size_t l = 0; l < 4; ++l)
      CHECK(kept[l].layer == int(l) && kept[l].clubs == lists[l] && kept[l].cursor == l + 1 && kept[l].set == 2 + int(l % 3));
    x.club_rank_byte[21] = 9;  // up one band
    x.club_rank_byte[23] = 2;  // down two
    x.club_rank_byte[43] = 5;  // up one
    const auto moved = pes::scout::reload_search_layers(x, t, saved);
    CHECK((moved[0].clubs == std::vector<uint32_t>{12, 11, 21}) && (moved[1].clubs == std::vector<uint32_t>{22}));
    CHECK((moved[2].clubs == std::vector<uint32_t>{31, 43}) && (moved[3].clubs == std::vector<uint32_t>{23, 44, 41, 42}));
    for (size_t l = 0; l < 4; ++l) CHECK(moved[l].cursor == saved[l].cursor && moved[l].set == saved[l].set);
    auto past = moved[1];  // cursor 2 of 1 club
    pes::competition::Xorshift128 r1 = rng;
    const auto batch = pes::scout::next_club_batch(past, t, 2, r1);
    CHECK(batch.clubs.empty() && batch.set == 3 && past.cursor == 0 && past.set == 4);
  }
  // 5. C26a: the loan bit (+0x14A bit 0) has one store, f14a. It survives a save and load, the match simulation's post-match draw
  // follows it (MatchSim_PostMatchDraw draws only when it is clear), and a save whose f148 holds the +0x14A byte is refused.
  {
    CHECK(on_loan(l.players[2]) && !on_loan(l.players[1]));
    World t = w;
    t.teams[0].kind = 1;
    const auto st = sim_team(t, t.teams[0]);
    CHECK(st.roster.size() == 2 && st.roster[0].post_draw && !st.roster[1].post_draw);
    set_loan_flag(t.players[2], false);
    CHECK(sim_team(t, t.teams[0]).roster[1].post_draw);
    t.players[0].f148 = 0x10000;  // the pre-C26a copy of the loan bit
    CHECK(throws(save_session(t, rng, nullptr)));
  }
  // 6. Days out: one store, Player::days_out (record byte +0x148). It survives a save and load; a save whose f148 holds byte 0 is refused.
  {
    World t = w;
    t.players[1].days_out = 9;
    CHECK(load_world(save_session(t, rng, nullptr)).world.players[1].days_out == 9);
    t.players[1].f148 = 9;  // the pre-v14 copy of days out
    CHECK(throws(save_session(t, rng, nullptr)));
    t.players[1].f148 = 0x500;  // the pre-v15 copy of f149
    CHECK(throws(save_session(t, rng, nullptr)));
  }

  std::printf("%s (save %zu bytes)\n", fails ? "FAILED" : "world_save ok", b.size());
  return fails ? 1 : 0;
}

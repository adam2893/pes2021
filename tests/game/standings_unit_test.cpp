// B5 standings comparator unit cases (plan criterion 4b, private-reference/b5/plan_standings.md): constructed tables, no game data.
#include <cstdio>

#include "competition/standings.h"
#include "ml/standings_world.h"

using namespace pes::competition;

namespace {
int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}
uint32_t h(uint32_t id) { return id << 14 | (id & 0x3FFF); }
StandingsRow row(uint32_t id, int points, int gf, int ga, uint8_t control = 0xFF) {
  StandingsRow r;
  r.team = h(id);
  r.stats.reg = 17;
  r.stats.points = uint8_t(points);
  r.stats.goals_for = gf;
  r.stats.goals_against = ga;
  r.control = control;
  return r;
}
}  // namespace

int main() {
  // 1. Modes: the four forced regulations, a missing regulation, and the lists' shape.
  check(standings_mode(9, true, 2) == 1 && standings_mode(0x4D, true, 0) == 1 && standings_mode(0x29, true, 7) == 1 && standings_mode(0x68, true, 8) == 1,
        "regulations 9, 0x29, 0x4D, 0x68 use mode 1");
  check(standings_mode(17, false, 2) == 9 && standings_mode(17, true, 8) == 8, "missing regulation mode 9, else the row's mode");
  check(standings_criteria(9) == std::vector<int>{13} && standings_criteria(42) == std::vector<int>{13}, "mode 9 and unknown modes: [13]");
  check(standings_criteria(2) == std::vector<int>{1, 8, 9, 11, 2, 3, 13}, "mode 2 list");

  // 2. Three-club head-to-head mini-league (mode 2: points, h2h points, h2h goal difference, ...). Clubs 1, 2, 3 tie on 6 points and
  // beat each other once in the cycle 1 > 2 (2-0), 2 > 3 (1-0), 3 > 1 (1-0); h2h points 3 each, h2h GD: 1 +1, 2 -1, 3 0. Club 4 leads.
  // Their overall goal difference says the opposite (3 best), so only the head-to-head order 1, 3, 2 passes.
  {
    std::vector<StandingsRow> rows = {row(1, 6, 5, 5), row(2, 6, 9, 4), row(3, 6, 10, 2), row(4, 9, 3, 0)};
    const std::vector<HeadToHeadMatch> m = {{h(1), h(2), 2, 0}, {h(2), h(3), 1, 0}, {h(3), h(1), 1, 0}, {h(4), h(1), 1, 0}};
    const SortReport r = sort_standings(rows, standings_criteria(2), m);
    check(rows[0].team == h(4) && rows[1].team == h(1) && rows[2].team == h(3) && rows[3].team == h(2), "h2h order 4, 1, 3, 2");
    check(rows[0].position == 1 && rows[1].position == 2 && rows[2].position == 3 && rows[3].position == 4, "h2h positions 1..4");
    check(r.date_rule_runs == 0, "no criterion 12");
  }
  // 3. Full ties share the position; the display order puts the user club (control 0) first, then CPU clubs by team id.
  {
    std::vector<StandingsRow> rows = {row(9, 10, 4, 4), row(7, 10, 4, 4), row(8, 10, 4, 4, 0), row(5, 12, 1, 0)};
    sort_standings(rows, standings_criteria(1), {});
    check(rows[0].team == h(5) && rows[1].team == h(8) && rows[2].team == h(7) && rows[3].team == h(9), "fallback: user, then id ascending");
    check(rows[0].position == 1 && rows[1].position == 2 && rows[2].position == 2 && rows[3].position == 2, "tied clubs share position 2");
  }
  // 4. Criterion 12 (mode 6) is reported and leaves the tied run as it stands at that level (no guessed key, no fallback).
  {
    std::vector<StandingsRow> rows = {row(9, 10, 4, 4), row(7, 10, 4, 4)};
    const SortReport r = sort_standings(rows, standings_criteria(6), {});
    check(r.date_rule_runs == 1 && rows[0].team == h(9) && rows[1].team == h(7) && rows[0].position == 1 && rows[1].position == 1,
          "criterion 12 reported, run untouched");
  }
  // 5. Mode 9 ([13] alone): display order only, positions keep their earlier values.
  {
    std::vector<StandingsRow> rows = {row(9, 10, 4, 4), row(7, 1, 0, 0)};
    rows[0].position = 2;
    sort_standings(rows, standings_criteria(9), {});
    check(rows[0].team == h(7) && rows[1].team == h(9) && rows[0].position == -1 && rows[1].position == 2, "mode 9 keeps positions");
  }
  // 6. Away criteria (mode 8: points, wins, GD, GF, away goals, away wins).
  {
    std::vector<StandingsRow> rows = {row(1, 10, 6, 3), row(2, 10, 6, 3)};
    rows[0].stats.wins = rows[1].stats.wins = 3;
    rows[0].stats.away_goals = 1; rows[1].stats.away_goals = 1;
    rows[0].stats.away_wins = 0; rows[1].stats.away_wins = 1;
    sort_standings(rows, standings_criteria(8), {});
    check(rows[0].team == h(2) && rows[0].position == 1 && rows[1].position == 2, "away wins decide in mode 8");
  }
  // 7. The slot writer (update_competition_slots): an away win in child regulation 166 (parent 51). Team 1 holds slots 166 and 51 (wins 4,
  // away wins 1 before); team 0 holds only 51. Record: 166 adds the win; 51 gets the same result and away wins = wins + 1 = 6 (the game's
  // bug); team 0 has no 166 slot and is skipped. LiveMatch: 51's away wins add up correctly (2); team 0 is written into its slot 0.
  for (const auto src : {pes::ml::SlotUpdateSource::Record, pes::ml::SlotUpdateSource::LiveMatch}) {
    pes::ml::World w;
    w.teams.resize(2);
    for (uint32_t i = 0; i < 2; ++i) w.teams[i].handle = h(i + 100) & ~0x3FFFu | i;
    w.reg_words[166].w76 = 51; w.reg_words[166].type = 1; w.reg_words[51].type = 1;
    w.teams[1].competitions[3].reg = 166;
    w.teams[1].competitions[5].reg = 51; w.teams[1].competitions[5].wins = 4; w.teams[1].competitions[5].away_wins = 1;
    w.teams[0].competitions[2].reg = 51;
    pes::ml::Match m;
    m.reg = 166; m.home = w.teams[0].handle; m.away = w.teams[1].handle; m.played = true;
    m.goals.away = 2; m.home_goals = 0; m.away_goals = 2;
    pes::ml::update_competition_slots(w, m, src);
    const auto &c = w.teams[1].competitions[3], &p = w.teams[1].competitions[5];
    const bool rec = src == pes::ml::SlotUpdateSource::Record;
    check(c.played == 1 && c.points == 3 && c.wins == 1 && c.away_wins == 1 && c.goals_for == 2 && c.away_goals == 2, "child slot away win");
    check(p.played == 1 && p.wins == 5 && p.away_wins == (rec ? 6 : 2) && p.away_goals == 2, rec ? "Record parent: away wins = wins + flag" : "LiveMatch parent adds");
    const auto& z = w.teams[0].competitions[0];
    check(rec ? z.played == 0 : (z.played == 1 && z.losses == 1 && z.goals_against == 2), rec ? "Record skips a side without the slot" : "LiveMatch falls back to slot 0");
    check(w.teams[0].competitions[2].played == (rec ? 0 : 1), rec ? "Record: no own slot, no parent update" : "LiveMatch: parent updated after the fallback");
  }
  if (failures == 0) std::printf("standings_unit ok\n");
  return failures == 0 ? 0 : 1;
}

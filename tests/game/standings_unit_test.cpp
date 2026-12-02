// B5 standings comparator unit cases (plan criterion 4b, private-reference/b5/plan_standings.md): constructed tables, no game data.
#include <cstdio>

#include "competition/standings.h"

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
  if (failures == 0) std::printf("standings_unit ok\n");
  return failures == 0 ? 0 : 1;
}

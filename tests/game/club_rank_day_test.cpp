// The club ranking's rebuild (ml/club_rank_day.h) on a small synthetic world. The rules themselves are checked against the game's code by
// src/tools/oracle/spec_club_ranking.py and against captured rebuilds (FINDINGS "S1c package B: the club ranking follows the results").
#include <cstdio>
#include <vector>

#include "ml/club_rank_day.h"
#include "ml/regulation_queries.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

constexpr int kCup = 70;
constexpr uint32_t H(uint32_t i) { return (100 + i) << 14 | i; }

static void play(World& w, int round, uint32_t home, uint32_t away, int hg, int ag) {
  Match m;
  m.record = uint32_t(w.matches.size());
  m.reg = kCup;
  m.round = round;
  m.home = home;
  m.away = away;
  m.recorded = true;
  m.rules.leg = 2;  // a single match
  m.goals = {hg, ag};
  w.matches.push_back(m);
}

int main() {
  CHECK(club_ranking_points(22, 0, 0) == 50 && club_ranking_points(22, 1, 0) == 40 && club_ranking_points(22, 4, 0) == 0);
  CHECK(club_ranking_points(1, 13, 1) == 40 && club_ranking_points(1, 13, 2) == 30 && club_ranking_points(1, 13, 3) == 0);
  CHECK(club_ranking_points(9, 4, 0) == 10 && club_ranking_points(9, 4, 2) == 10);  // the division counts for period 1 only

  // Five clubs; H(3) beats H(4) in the final of the first continental cup. H(0) is the user club when asked for.
  const auto world = [](bool user) {
    World w;
    for (uint32_t i = 0; i < 5; ++i) {
      Team t;
      t.handle = H(i);
      t.user = user && i == 0;
      w.teams.push_back(t);
      w.club_ranking.push_back(H(i));
      w.club_rank_points.push_back({int16_t(100 - 10 * int(i)), int16_t(100 - 10 * int(i)), 0});
      w.club_rank_byte[H(i)] = 9 - int(i);
    }
    World::RegWords r;
    r.type = 3;
    r.w76 = -1;
    r.w300 = 2u << 19;
    r.w308 = 22u << 23;  // the period
    w.regs.push_back({kCup, 4});
    w.reg_words[kCup] = r;
    w.reg_teams[kCup] = {H(1), H(2), H(3), H(4)};
    play(w, 0x34, H(1), H(3), 0, 1);
    play(w, 0x34, H(2), H(4), 1, 2);
    play(w, 0x35, H(3), H(4), 2, 0);
    return w;
  };
  World w = world(false);
  CHECK(period_of(w.reg_words[kCup]) == 22);
  CHECK(regulation_complete(w, kCup));
  CHECK(competition_place(w, kCup, H(3)) == 0 && competition_place(w, kCup, H(4)) == 1);
  CHECK(competition_place(w, kCup, H(1)) == 4);  // by the last round the club played, not the competition's first
  rebuild_club_ranking(w);
  // Strengths 100, 90, 80, 70 + 50, 60 + 40: the winner moves up; the bonus and the tier stay at the table positions 4 and 5.
  CHECK(w.club_ranking.front() == H(3) && w.club_rank_points[0].base == 70 && w.club_rank_points[0].current == 120);
  CHECK(w.club_ranking[3] == H(1) && w.club_ranking[4] == H(2));
  CHECK(w.club_rank_points[0].bonus == 0 && w.club_rank_points[3].bonus == 50 && w.club_rank_points[4].bonus == 40);
  CHECK(w.club_rank_byte[H(3)] == 9 && w.club_rank_byte[H(2)] == 5);

  World unfinished = world(false);
  unfinished.matches.back().recorded = false;
  rebuild_club_ranking(unfinished);
  CHECK(unfinished.club_ranking == (std::vector<uint32_t>{H(0), H(1), H(2), H(3), H(4)}));

  // A user club without a league has no points: its rank goes half way to 201, here to the last place, with its own strengths.
  World mine = world(true);
  rebuild_club_ranking(mine);
  CHECK(mine.club_ranking.back() == H(0) && mine.club_rank_points.back().base == 100 && mine.club_ranking.front() == H(3));
  CHECK(mine.club_rank_byte[H(0)] == 9);

  std::printf(fails ? "FAILED\n" : "club_rank_day ok\n");
  return fails != 0;
}

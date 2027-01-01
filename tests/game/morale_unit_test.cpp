// Morale rules without game data (ml/morale.h): the month's step, and what a match does to one player and to his row in the squad meter.
#include <cstdio>

#include "ml/ml_day_internal.h"
#include "ml/morale.h"

using namespace pes::ml;

static int failed = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failed; } } while (0)

int main() {
  // Importance 1: first choice. The captured months (FINDINGS 2026-11-09) hold - 7, - 6 and + 3 with the + 1 every club player gets on that day.
  CHECK(month_morale_step(0, 4, 1.0f) == -8);
  CHECK(month_morale_step(0, 4, 2.0f) == -8);
  CHECK(month_morale_step(0, 4, 3.0f) == -7);
  CHECK(month_morale_step(0, 4, 5.0f) == -5);
  CHECK(month_morale_step(4, 4, 1.0f) == 2);
  CHECK(month_morale_step(4, 4, 3.0f) == 3);  // never more
  CHECK(month_morale_step(2, 4, 1.0f) == -3);

  World w;
  MlTables t;
  w.players.resize(3);
  w.dev.resize(3);
  for (Player& p : w.players) detail::set_morale(p, 50);
  auto morale = [&](uint32_t i) { return w.players[i].morale == int(w.players[i].w13c >> 18 & 0x7F) ? w.players[i].morale : -1; };
  after_match_morale(w, t, 0, true, 19);
  CHECK(morale(0) == 51);
  after_match_morale(w, t, 0, true, 20);
  CHECK(morale(0) == 51);
  after_match_morale(w, t, 0, false, 14);  // no club of the manager: importance 5, so 15 is the border
  CHECK(morale(0) == 50);
  after_match_morale(w, t, 0, false, 15);
  CHECK(morale(0) == 50);
  after_match_morale(w, t, 0, true, -1);  // on loan: no roll
  CHECK(morale(0) == 50);
  detail::set_morale(w.players[1], 100);
  after_match_morale(w, t, 1, true, 0);
  CHECK(morale(1) == 100);
  detail::set_morale(w.players[1], 0);
  after_match_morale(w, t, 1, false, 0);
  CHECK(morale(1) == 0);

  w.squad_meter.insert(2, 1);
  after_match_morale(w, t, 2, true, 50);
  CHECK(*w.squad_meter.find(2) == 0);
  after_match_morale(w, t, 2, true, 50);  // one byte: below 0 is above 100
  CHECK(*w.squad_meter.find(2) == 100);
  after_match_morale(w, t, 2, true, 50);
  CHECK(*w.squad_meter.find(2) == 99);

  // A player on loan to the manager's club: + 2 when he played, - 1 when he was not even on the bench.
  w.teams.resize(1);
  Team& club = w.teams[0];
  club.handle = 0x4000;
  club.user = true;
  club.roster = {0, 1, 2};
  club.slots.fill(0xFF);
  club.slots[0] = 0;
  club.slots[12] = 2;
  w.manager_club = w.club_job = club.handle;
  Match m;
  for (Player& p : w.players) p.team0 = club.handle, p.f14a |= 1;
  w.squad_meter = {};
  for (uint32_t i = 0; i < 3; ++i) w.squad_meter.insert(i, 20);
  const auto loan = [&](uint32_t i) { return w.squad_meter.row(i)->loan; };
  after_match_loan(w, m, club, 1, false);
  CHECK(loan(1) == 0);  // never below
  for (int i = 0; i < 60; ++i) after_match_loan(w, m, club, 0, true);
  CHECK(loan(0) == 100);
  after_match_loan(w, m, club, 1, true);
  after_match_loan(w, m, club, 1, false);
  CHECK(loan(1) == 1);
  after_match_loan(w, m, club, 2, true);
  after_match_loan(w, m, club, 2, false);  // on the bench
  CHECK(loan(2) == 2 && *w.squad_meter.find(2) == 20);
  w.players[0].team0 = 0x8000;  // lent to another club
  after_match_loan(w, m, club, 0, false);
  CHECK(loan(0) == 100);

  if (!failed) std::printf("morale rules ok\n");
  return failed != 0;
}

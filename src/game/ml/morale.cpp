#include "ml/morale.h"

#include <algorithm>
#include <map>

#include "ml/match_exchange.h"
#include "ml/ml_day_internal.h"
#include "ml/player_event.h"
#include "ml/regulation_queries.h"
#include "ml/squad_meter.h"
#include "ml/user_dev_pass.h"

namespace pes::ml {
namespace {

// 0x1428E5020: the lift by occasion.
enum Occasion { kPromoted = 0, k1 = 1, k2 = 2, k3 = 3, k4 = 4, kLeagueTitle = 5, k6 = 6, k7 = 7, k8 = 8, kMonth = 10, kNothing = 11 };
constexpr int kLift[] = {10, 5, 3, 2, 1, 5, 3, 3, 1, 0, 1, 0};

void add(Player& p, int delta) { detail::set_morale(p, std::clamp(p.morale + delta, 0, 100)); }

}  // namespace

void after_match_morale(World& w, const MlTables& t, uint32_t player, bool played, int roll) {
  if (roll < 0) return;
  Player& p = w.players[player];
  if (played) {
    if (roll < 20) add(p, 1);
  } else if (roll < 30) {
    const Team* club = detail::manager_team(w);
    const bool wanted = roll < 15 || int((club ? team_importance(w, t.development, player, *club, club->tactics.positions()) : 5.0f) * 100.0f) <= 100;
    if (wanted) add(p, -1);
  }
  if (int* meter = w.squad_meter.find(player)) {
    const int step = played ? -1 : age_curve_class(t.transfers.pe, w.dev[player].f[0], p.age, p.age_adj) <= 1 ? 1 : 0;
    *meter = std::min<int>(uint8_t(*meter + step), 100);  // one byte in the original
  }
}

void after_match_loan(World& w, const Match& m, const Team& team, uint32_t player, bool played) {
  const Player& p = w.players[player];
  const Team* club = detail::manager_team(w);
  if (!on_loan(p) || !club || p.team0 != club->handle) return;
  SquadMeter::Row* row = w.squad_meter.row(player);
  if (!row) return;
  const auto place = [&] {  // Match_Player_LineupRole (0x14154DCA0)
    const auto k = uint8_t(std::find(team.roster.begin(), team.roster.end(), player) - team.roster.begin());
    return int(std::find(team.slots.begin(), team.slots.end(), k) - team.slots.begin());
  };
  if (played) row->loan = std::min(row->loan + 2, 100);
  else if (place() >= lineup_cap(w, m)) row->loan = std::max(row->loan - 1, 0);
}

int month_morale_step(uint32_t appearances, uint32_t matches, float importance) {
  // Single precision, step by step in the original's order.
  const float share = float(appearances) / float(matches);
  const float played = share * 100.0f;
  float wanted = (10.0f - importance) / importance;
  wanted = wanted * 10.0f;
  if (wanted - 80.0f >= 0.0f) wanted = 80.0f;
  float step = played - wanted;
  step = step * importance;
  step = step / 10.0f;
  if (step - 3.0f >= 0.0f) step = 3.0f;
  return int(step);
}

void month_turn_morale(World& w, const MlTables& t) {
  const Team* club = detail::club_job_team(w);
  if (!club || !window_month_turn(w, t.competitions)) return;
  for (Player& p : w.players)  // ML_Morale_AddToTeamPlayers (0x141320F70)
    if (p.id30 != 0 && (p.w13c & 0xF) == 0 && !on_loan(p) && p.team0 != pes::competition::kInvalidTeamHandle) add(p, kLift[kMonth]);
  uint32_t matches = 0;
  std::map<uint32_t, uint32_t> appearances;
  for (const Match& m : w.matches) {
    if (date_month(m.date) != date_month(w.date) || date_year(m.date) != date_year(w.date) || !date_before(m.date, w.date)) continue;
    const int side = m.home == club->handle ? 0 : m.away == club->handle ? 1 : -1;
    if (side < 0) continue;
    ++matches;
    if (m.has_result) {
      for (const Match::ResultEntry& e : m.result[side])
        if (e.played) ++appearances[uint32_t(e.ref)];
    } else {
      for (uint32_t p : m.lineup[side]) ++appearances[p];
    }
  }
  if (matches == 0) return;
  for (uint32_t p : club->roster) {
    const auto it = appearances.find(p);
    add(w.players[p], month_morale_step(it == appearances.end() ? 0 : it->second, matches, team_importance(w, t.development, p, *club, club->tactics.positions())));
  }
}

int title_morale(const World& w, const CompetitionTables& t, int reg, uint32_t team) {
  const auto row = w.reg_words.find(reg);
  if (row == w.reg_words.end() || !regulation_complete(w, reg)) return 0;
  const int place = competition_place(w, reg, team);
  const bool won = place == 0, first = place == 13;  // of a knockout, of a table
  Occasion o = kNothing;
  switch (row->second.period()) {  // the competition's period
    case 1: case 13:
      if (row->second.division() > 1) { if (is_promoted(w, t, reg, team)) o = kPromoted; }
      else if (first) o = kLeagueTitle;
      break;
    case 2: if (won) o = k7; break;
    case 4: if (knockout_winner(w, reg) == team) o = kPromoted; break;
    case 7: if (first && linked_playoff(w, t, reg, 9) < 0) o = k6; break;
    case 8: if (first && linked_playoff(w, t, reg, 10) < 0) o = k6; break;
    case 9: case 10: if (won) o = k6; break;
    case 16: case 17: if (won) o = k8; break;
    case 22: if (won) o = k1; break;
    case 30: if (won) o = k3; break;
    case 31: if (won) o = k4; break;
    case 35: if (won) o = k2; break;
    default: break;
  }
  return kLift[o];
}

}  // namespace pes::ml

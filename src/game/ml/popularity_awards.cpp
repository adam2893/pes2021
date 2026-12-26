#include "ml/popularity_awards.h"

#include <algorithm>

#include "ml/awards.h"
#include "ml/calendar.h"
#include "ml/career_values.h"
#include "ml/national_squads.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

using pes::competition::kInvalidTeamHandle;

namespace event {
constexpr int kFirstHalf = 6, kSeasonEnd = 25, kWorldPlayer = 27, kUefaPlayer = 28, kConmebolPlayer = 29, kAfcPlayer = 30;
}

void squad(World& w, uint32_t team, int n) {
  if (const Team* tm = w.team_of(team))
    for (const uint32_t idx : tm->roster) add_popularity(w.players[idx], n);
}

int tier_of(const World::RegWords& r) { return int(r.w304 >> 30); }
bool first_half(int period) { return period == 7 || period == 9 || period == 16; }                             // Competition_Regulation_IsLinkTypeA
bool half(int period) { return first_half(period) || period == 8 || period == 10 || period == 17; }            // or IsLinkTypeB

void player_of_year(World& w, World::PlayerOfYear::Kind k) {
  if (const auto& p = w.players_of_year[size_t(k)].published[0]; p.valid()) add_popularity(w.players[p.player], 300);
}

// 0x14131FAE0: the players in the award tables of the running season, those of the first halves of divided leagues or those of all others.
void competition_awards(World& w, bool first_halves) {
  for (const auto& [reg, table] : w.awards) {
    const World::RegWords* r = reg_of(w, reg);
    if (!r || first_half(period_of(*r)) != first_halves || !regulation_complete(w, reg)) continue;  // not complete: the table is last season's
    struct Amounts { int best, scorer, assists, eleven; };
    const Amounts n = tier_of(*r) >= 2 ? Amounts{100, 50, 30, 30} : half(period_of(*r)) ? Amounts{150, 100, 50, 25} : Amounts{250, 200, 100, 50};
    for (const World::Award& a : table)
      add_popularity(w.players[a.player], a.kind == award::kBestPlayer ? n.best : a.kind == award::kTopScorer ? n.scorer : a.kind == award::kTopAssists ? n.assists : n.eleven);
  }
}

// A cup's winner (0x14131F0B0), by the type of the competition.
int cup_amount(int period) {
  switch (period) {
    case 3: case 4: return 0;
    case 22: return 100;
    case 30: return 50;
    case 31: case 35: return 20;
    default: return half(period) ? 25 : 50;
  }
}

// ML_FameAwards_Winners (0x14131F430): the squads of the winners of all complete competitions, without those of first halves unless asked for.
void winners(World& w, const CompetitionTables& t, bool with_first_halves) {
  for (const auto& [reg, n] : w.regs) {
    const World::RegWords* r = reg_of(w, reg);
    if (!r || !regulation_complete(w, reg)) continue;
    const int period = period_of(*r);
    if (first_half(period) && !with_first_halves) continue;
    if (r->type == 3) squad(w, knockout_winner(w, reg), cup_amount(period));
    if (!is_league_type(period) || period == 6 || regulation_parent_or_self(w, reg) != reg) continue;
    // Of a league split into groups late in the season (0x1414CF8E0) only the first group counts.
    const auto split = [&](const auto& e) { const World::RegWords* o = reg_of(w, e.first); return o && o->kind == r->kind && period_of(*o) >= 11 && period_of(*o) <= 15; };
    if (period != 13 && std::any_of(w.regs.begin(), w.regs.end(), split)) continue;
    const auto teams = w.reg_teams.find(reg);
    if (teams == w.reg_teams.end()) continue;
    for (const uint32_t team : teams->second) {
      if (team == kInvalidTeamHandle) continue;
      if (tier_of(*r) >= 2 && is_promoted(w, t, reg, team)) squad(w, team, 25);
      else if (competition_place(w, reg, team) == 13) squad(w, team, half(period) ? 25 : 50);
    }
  }
}

// The squads of the clubs that enter a continental competition next season: 25 for the first (types 18 to 21), 10 for the second (26 to 29).
// The game asks a club's four entries (team +0x428) in their order; no captured club is in two such competitions.
void continental_places(World& w) {
  std::vector<uint32_t> done;
  for (const auto& [reg, teams] : w.next_entrants) {
    const World::RegWords* r = reg_of(w, reg);
    const int period = r ? period_of(*r) : 0;
    const int n = period >= 18 && period <= 21 ? 25 : period >= 26 && period <= 29 ? 10 : 0;
    if (!n) continue;
    for (const uint32_t team : teams) {
      const Team* tm = w.team_of(team);
      if (!tm || tm->non_club || std::find(done.begin(), done.end(), team) != done.end()) continue;
      done.push_back(team);
      squad(w, team, n);
    }
  }
}

}  // namespace

void add_popularity(Player& p, int n) {
  p.f13c = uint32_t(std::clamp(int(p.f13c) + n, 0, kFameMax));
  p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6;
}

void popularity_awards_day(World& w, const CompetitionTables& t) {
  using Kind = World::PlayerOfYear::Kind;
  const auto today = [&](int type) { return calendar_has_event(w, type, w.date); };
  if (today(event::kWorldPlayer)) player_of_year(w, Kind::World);
  // 0x144796D50: any of the three days gives to all three players, so each gains three times a year.
  if (today(event::kUefaPlayer) || today(event::kConmebolPlayer) || today(event::kAfcPlayer))
    for (const Kind k : {Kind::Uefa, Kind::Conmebol, Kind::Afc}) player_of_year(w, k);
  if (today(event::kSeasonEnd)) {
    competition_awards(w, false);
    winners(w, t, false);
    continental_places(w);
  }
  if (today(event::kFirstHalf)) {
    competition_awards(w, true);
    winners(w, t, true);
  }
  if (today(kCallUpDay))  // 0x14131F850: every player of a national team
    for (const Team& tm : w.teams)
      if (tm.national) squad(w, tm.handle, 10);
}

}  // namespace pes::ml

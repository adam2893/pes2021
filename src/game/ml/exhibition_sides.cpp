#include "ml/exhibition_sides.h"

#include <algorithm>
#include <array>
#include <vector>

#include "competition/club_ranking.h"
#include "ml/calendar.h"
#include "ml/career_formations.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

constexpr size_t kSquad = 23, kEleven = 11;
constexpr int kPositions = 13, kOwnPosition = 13;  // position codes 0 to 12; 13: the rating at the player's own position
constexpr int kOldBoysMatch = 103;  // regulation: the manager's club at home, the Old Boys away
constexpr int kWinterWindowEnds = 8, kSelectionLeaves = 0x36, kSelectionPicked = 0x37;  // calendar events

struct Candidate { uint32_t player; int value; };
bool higher(const Candidate& a, const Candidate& b) { return a.value > b.value; }

std::array<int32_t, pes::team::kGetters> fields(const World& w, uint32_t player) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[player].f.begin(), g.size(), g.begin());
  return g;
}

template <class T> bool holds(const std::vector<T>& v, T x) { return std::find(v.begin(), v.end(), x) != v.end(); }

Team* team_by_id(World& w, uint32_t id) {
  const auto it = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& t) { return t.handle >> 14 == id; });
  return it == w.teams.end() ? nullptr : &*it;
}

}  // namespace

void pick_old_boys(World& w, const MlTables& t, Team& team) {
  const Team* own = detail::manager_team(w);
  if (!own) return;
  const bool zone = icc_eligible(w, t.competitions, own->handle);
  std::vector<bool> club_zone(w.teams.size());
  for (size_t k = 0; k < w.teams.size(); ++k) club_zone[k] = icc_eligible(w, t.competitions, w.teams[k].handle);
  std::vector<Candidate> squad, others;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    if (p.id30 == 0 || holds(own->roster, i)) continue;
    const uint32_t state = p.w13c & 0xF;
    const bool free = p.team0 == pes::competition::kInvalidTeamHandle;
    const bool same_zone = zone == (!free && club_zone[p.team0 & 0x3FFF]);
    if (!same_zone && !(free && (state == 1 || state == 2))) continue;
    const Candidate c{i, std::min(w.dev[i].f[0x30], 7)};
    if (p.w13c >> 26 & 1) squad.push_back(c);
    else if (others.size() < kSquad) others.push_back(c);
  }
  for (size_t k = 0; k < others.size() && squad.size() < kSquad; ++k) squad.push_back(others[k]);
  pes::competition::msvc_sort(squad, higher);

  const auto formation = team.tactics.positions();
  std::vector<int> places(formation.begin(), formation.end());
  places.insert(places.end(), formation.begin(), formation.end());
  places.push_back(0);
  std::vector<int64_t> taken(kSquad, -1);
  const auto take = [&](size_t place, std::vector<Candidate>::iterator it) { taken[place] = it->player, squad.erase(it); };
  for (size_t k = 0; k < kSquad; ++k) {
    const auto it = std::find_if(squad.begin(), squad.end(), [&](const Candidate& c) { return pes::team::position_flag(fields(w, c.player), places[k]) != 0; });
    if (it != squad.end()) take(k, it);
  }
  for (size_t k = 0; k < kSquad; ++k)
    if (taken[k] < 0 && !squad.empty()) take(k, squad.begin());
  team.roster.clear();
  for (int64_t p : taken) if (p >= 0) team.roster.push_back(uint32_t(p));
  rebuild_team_lineup(w, team, t.development.rating, int(kSquad));
}

bool pick_world_selection(World& w, const DevelopmentTables& t, Team& team) {
  const uint32_t winner = knockout_winner(w, 1);
  const Team* own = detail::manager_team(w);
  std::vector<Candidate> left;
  std::vector<std::array<int32_t, pes::team::kGetters>> of(w.players.size());
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    const uint32_t state = p.w13c & 0xF;
    if (p.id30 == 0 || (state >= 3 && state <= 6) || p.days_out != 0 || p.team0 == winner || (own && p.team0 == own->handle)) continue;
    of[i] = fields(w, i);
    left.push_back({i, 0});
  }
  const auto sort_at = [&](int position) {  // the original sorts all of them again for every place, over the order the last sort left
    for (Candidate& c : left) c.value = pes::team::position_rating(of[c.player], t.rating, position, 2) & 0xFF;
    pes::competition::msvc_sort(left, higher);
  };
  sort_at(kOwnPosition);
  size_t forwards = 0;
  for (size_t k = 0; k < kEleven && k < left.size(); ++k) forwards += of[left[k].player][0] == 9 || of[left[k].player][0] == 10 || of[left[k].player][0] == 12;
  const bool known = forwards >= 3;
  static constexpr std::array<uint8_t, kEleven> kFormation = {0, 1, 1, 3, 2, 4, 8, 8, 10, 9, 12};  // captured (probes 40, 42, 47)
  if (known) team.tactics.set_positions(kFormation);

  const auto formation = team.tactics.positions();
  std::vector<int> places(formation.begin(), formation.end()), again;
  for (int p = 0; p < kPositions; ++p)
    if (!holds(places, p)) again.push_back(p);
  std::vector<int> once;
  for (size_t k = 0; k < kEleven && places.size() == kEleven; ++k)
    if (!holds(once, places[k])) once.push_back(places[k]);
  places.insert(places.end(), again.begin(), again.end());
  places.insert(places.end(), once.begin(), once.end());
  places.resize(std::min(places.size(), kSquad));

  team.roster.clear();
  for (int p : places) {
    if (left.empty()) break;
    sort_at(p);
    team.roster.push_back(left.front().player);
    left.erase(left.begin());
  }
  rebuild_team_lineup(w, team, t.rating, int(kSquad), 2);
  return known;
}

namespace {
void pick_selection(World& w, const DevelopmentTables& t, Team& team, std::vector<std::string>* issues) {
  if (!pick_world_selection(w, t, team) && issues) issues->push_back("exhibition: the World Selection's second formation is not known; it keeps the one it has");
}
}  // namespace

void old_boys_day(World& w, const MlTables& t) {
  if (!t.development.rating.complete() || !calendar_has_event(w, kWinterWindowEnds, w.date)) return;
  if (Team* side = team_by_id(w, kOldBoys)) pick_old_boys(w, t, *side);
}

void exhibition_sides_day(World& w, const DevelopmentTables& t, uint32_t date, std::vector<std::string>* issues) {
  Team* side = t.rating.complete() ? team_by_id(w, kWorldSelection) : nullptr;
  if (!side) return;
  if (calendar_has_event(w, kSelectionLeaves, date)) side->roster.clear();
  if (calendar_has_event(w, kSelectionPicked, date)) pick_selection(w, t, *side, issues);
}

void exhibition_side_match(World& w, const MlTables& t, const Match& m, std::vector<std::string>* issues) {
  if (!t.development.rating.complete()) return;
  if (m.reg == kOldBoysMatch)
    if (Team* side = w.team_of(m.away)) pick_old_boys(w, t, *side);
  for (uint32_t handle : {m.home, m.away})
    if (Team* side = w.team_of(handle); side && side->handle >> 14 == kWorldSelection && side->roster.empty()) pick_selection(w, t.development, *side, issues);
}

void exhibition_sides_leave(World& w) {
  if (w.job.dismissed) return;
  for (const Match& m : w.matches)
    if (m.reg == kOldBoysMatch && m.date == w.date)
      if (Team* side = w.team_of(m.away)) side->roster.clear();
}

}  // namespace pes::ml

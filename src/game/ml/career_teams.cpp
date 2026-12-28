#include "ml/career_teams.h"

#include <algorithm>

namespace pes::ml {

int club_slot(const std::vector<int>& keys, const std::set<int>& league_keys, bool own_fake_slots) {
  std::vector<int> v;
  for (int k : keys) {
    if (k == 16) v.push_back(own_fake_slots ? k : 69);
    else if (k == 17) v.push_back(own_fake_slots ? k : 73);
    else if (k == 26 || k == 27 || k == 28 || k == 67 || k == 74) v.push_back(73);
    else if (k == 30) v.push_back(70);
    else if (k == 71) v.push_back(69);
    else if (k >= 76 && k <= 80) continue;
    else v.push_back(k);
  }
  if (v.empty()) return kNoSlot;
  for (int x : v) if (league_keys.count(x)) return x;
  for (int x : v) if (x == 69 || x == 70 || x == 73) return x;
  return v[0];
}

int team_stadium(int file_stadium, const std::set<uint16_t>* available) {
  constexpr int kFallback = 0x1D;
  if (file_stadium == 0) return kFallback;
  if (available && !available->count(uint16_t(file_stadium))) return kFallback;
  return file_stadium;
}

BuiltTeams build_teams(const std::vector<TeamFile>& clubs, const std::vector<TeamFile>& others, const std::set<int>& league_keys,
                       uint32_t user_team, bool own_fake_slots, const std::set<uint16_t>* available_stadiums) {
  BuiltTeams b;
  // squads and loans (K3), formations (K4), captains (K8: the formation replay)
  b.provisional = {"team.roster", "team.pos", "team.tactics", "team.takers", "team.slots", "team.captain"};
  struct Row { const TeamFile* f; int slot; };
  std::vector<Row> order;
  for (const TeamFile& f : clubs) order.push_back({&f, club_slot(f.keys, league_keys, own_fake_slots)});
  std::vector<Row> nations, rest;
  for (const TeamFile& f : others) (f.national ? nations : rest).push_back({&f, club_slot(f.keys, league_keys, own_fake_slots)});
  std::stable_sort(nations.begin(), nations.end(), [](const Row& a, const Row& c) { return a.slot != c.slot ? a.slot < c.slot : a.f->name < c.f->name; });
  order.insert(order.end(), nations.begin(), nations.end());
  order.insert(order.end(), rest.begin(), rest.end());

  for (const Row& r : order) {
    const TeamFile& f = *r.f;
    Team t;
    t.handle = f.id << 14 | uint32_t(b.teams.size());
    t.kind = r.slot;
    t.user = user_team != 0 && f.id == user_team;
    // +0x420 bits 26-28 (TeamFile::cls): 1 for the nations, 2 for World Selection, 0 for the clubs and the other special side.
    t.national = f.national;
    t.non_club = f.cls != 0;
    t.pool_first = f.pool_first;
    t.roll_skipped = t.non_club || t.kind == kNoSlot;
    t.country = f.country;
    t.tier = f.tier;
    t.stadium = team_stadium(f.stadium, available_stadiums);
    t.parent = 0xFFFFFFFFu;  // no team has a parent at creation (659 of 659)
    if (f.rank) b.club_rank_byte[t.handle] = f.rank_byte;
    t.coach = uint16_t(t.user ? order.size() : b.teams.size());
    b.coaches.push_back({f.coach, f.favoured_coach});
    b.teams.push_back(std::move(t));
  }
  b.coaches.resize(order.size() + 2, Coach{kManagerCoachId});  // the manager at his club, then as national coach
  std::vector<std::pair<uint32_t, size_t>> ranked;  // rank, record
  for (size_t i = 0; i < order.size(); ++i) if (order[i].f->rank) ranked.push_back({order[i].f->rank, i});
  std::sort(ranked.begin(), ranked.end());
  for (const auto& [r, i] : ranked) {
    b.club_ranking.push_back(b.teams[i].handle);
    const int16_t s = int16_t(order[i].f->strength);
    b.club_rank_points.push_back({s, s, 0});
  }
  return b;
}

}  // namespace pes::ml

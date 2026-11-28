#include "ml/career_population.h"

#include <algorithm>

#include <utility>

#include "ml/regulation_queries.h"

namespace pes::ml {

std::vector<Member> creation_population(const PopulationInput& in) {
  std::vector<Member> out;
  std::set<std::pair<uint32_t, int>> held;  // duplicate-test keys of the records appended so far
  const std::set<uint32_t> present(in.players.begin(), in.players.end());
  auto key = [&](uint32_t id) {
    const auto n = in.nationality.find(id);
    return std::pair<uint32_t, int>{id & 0x8FFBFFFFu, n == in.nationality.end() ? -1 : n->second};
  };
  auto add = [&](uint32_t id, int state, Source s) { out.push_back({id, state, s}); held.insert(key(id)); };
  auto add_new = [&](uint32_t id, int state, Source s) {
    if (present.count(id) && !held.count(key(id))) add(id, state, s);
  };
  auto roster = [&](uint32_t team) -> const std::vector<uint32_t>& {
    static const std::vector<uint32_t> none;
    const auto r = in.rosters.find(team);
    return r == in.rosters.end() ? none : r->second;
  };

  for (const auto& t : in.teams)
    if (t.cls == 0) for (uint32_t id : t.roster) if (present.count(id)) add(id, 0, Source::Club);
  for (const auto& t : in.teams)
    if (t.cls == 1) for (uint32_t id : t.roster) add_new(id, 1, Source::Nation);
  for (uint32_t team : in.extra_teams)
    for (uint32_t id : roster(team)) add_new(id, 1, Source::Extra);
  for (size_t k = 0; k < in.special_clubs.size(); ++k)
    for (uint32_t id : roster(in.special_clubs[k])) add_new(id, in.special_state[k], Source::Special);
  for (size_t k = 0; k < in.newface.size(); ++k)
    for (uint32_t id : in.newface[k]) add_new(id, int(k) == in.newface_region ? 3 : 2, Source::Newface);

  std::set<uint32_t> on_roster;
  for (const auto& [team, ids] : in.rosters) on_roster.insert(ids.begin(), ids.end());
  for (uint32_t id : in.players) {
    if (on_roster.count(id) || in.excluded.count(id)) continue;
    if ((id >= 0x80000000u && id <= 0x800000BAu) || (id & 0x0FF00000u) != 0) continue;
    add_new(id, 2, Source::Free);
  }
  return out;
}

std::array<int, 3> special_club_states(int region) {
  if (region == 0 || region == 2) return {4, 4, 10};
  if (region == 3 || region == 5) return {4, 10, 4};
  return {10, 4, 4};
}

UserRegion user_region(const std::vector<Regulation>& regs, uint32_t user, int chosen) {
  UserRegion u;
  u.user_league = chosen;
  auto find = [&](int id) -> const Regulation* {
    for (const Regulation& r : regs) if (r.id == id) return &r;
    return nullptr;
  };
  for (const Regulation& r : regs) {
    if (chosen >= 0) break;
    if (r.id == -1 || !is_first_league_period(int(r.w308 >> 23 & 0x3F))) continue;
    if (std::any_of(r.teams.begin(), r.teams.end(), [&](uint32_t h) { return (h >> 14) == user; })) { u.user_league = r.id; break; }
  }
  const Regulation* l = find(u.user_league);
  if (!l) return u;  // newface_region stays 0: 0x141511070 of -1 finds no regulation (group 6 -> list 0)
  u.league_region = int(l->w300 >> 25 & 0xF);
  const Regulation* g = l->parent != -1 ? find(l->parent) : l;
  const int group = g ? confederation_group_of(int(g->w300 >> 25 & 0xF)) : 6;
  u.newface_region = group <= 3 ? group : 0;
  return u;
}

std::vector<uint32_t> extra_team_list(const std::map<int, std::vector<uint32_t>>& key_teams, const std::vector<int>& keys, uint32_t skip_id,
                                      bool own_fake_slots, const std::vector<std::pair<uint32_t, uint32_t>>& variant_rank) {
  auto base = [](uint32_t id) { return id & 0x23FFFu; };  // Team_IdFromHandle on an id below 0x40000
  std::vector<uint32_t> list;
  auto add = [&](int key, bool skip) {
    const auto it = key_teams.find(key);
    if (it == key_teams.end()) return;
    for (uint32_t id : it->second) {
      if (skip && id == skip_id && id != 0x3FFFFu) continue;
      if (std::none_of(list.begin(), list.end(), [&](uint32_t x) { return base(x) == base(id); })) list.push_back(id);
    }
  };
  for (int k : keys) add(k, true);
  if (!own_fake_slots) { add(0x10, false); add(0x11, false); }
  auto rank = [&](uint32_t id) {
    uint32_t r = 0xFFFFFFFFu;
    for (const auto& [v, rk] : variant_rank) if (v == (id >> 14 & 7)) r = rk;
    return r;
  };
  const std::vector<uint32_t> snap = list;
  for (size_t i = 0; i < list.size();) {
    const uint32_t x = list[i];
    int64_t best = -1;
    for (uint32_t y : snap) {
      if (y == x || base(y) != base(x)) continue;
      const uint32_t cand = rank(x) < rank(y) ? x : y;
      if (best == -1) best = cand;
      else if (base(cand) == base(uint32_t(best))) best = rank(cand) < rank(uint32_t(best)) ? cand : uint32_t(best);
      else best = -1;
    }
    if (best == -1 || uint32_t(best) == x) ++i;
    else list.erase(list.begin() + std::ptrdiff_t(i));
  }
  return list;
}

}  // namespace pes::ml

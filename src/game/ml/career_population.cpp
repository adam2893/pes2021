#include "ml/career_population.h"

#include <algorithm>

#include <utility>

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
  if (region == 0 || region == 2) return {4, 4, 2};
  if (region == 3 || region == 5) return {4, 2, 4};
  return {2, 4, 4};
}

UserRegion user_region(const std::vector<Regulation>& regs, uint32_t user) {
  UserRegion u;
  auto find = [&](int id) -> const Regulation* {
    for (const Regulation& r : regs) if (r.id == id) return &r;
    return nullptr;
  };
  for (const Regulation& r : regs) {
    const uint32_t period = r.w308 >> 23 & 0x3F;
    if (r.id == -1 || period >= 50 || !(0x2000000000842ull >> period & 1)) continue;
    if (std::any_of(r.teams.begin(), r.teams.end(), [&](uint32_t h) { return (h >> 14) == user; })) { u.user_league = r.id; break; }
  }
  const Regulation* l = find(u.user_league);
  if (!l) return u;  // newface_region stays 0: 0x141511070 of -1 finds no regulation (group 6 -> list 0)
  u.league_region = int(l->w300 >> 25 & 0xF);
  const Regulation* g = l->parent != -1 ? find(l->parent) : l;
  int group = 6;
  if (g) switch (g->w300 >> 25 & 0xF) {
      case 0: case 2: group = 2; break;
      case 1: group = 0; break;
      case 3: group = 5; break;
      case 5: group = 1; break;
      case 6: group = 4; break;
      default: break;
    }
  u.newface_region = group <= 3 ? group : 0;
  return u;
}

}  // namespace pes::ml

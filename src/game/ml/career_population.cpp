#include "ml/career_population.h"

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

}  // namespace pes::ml

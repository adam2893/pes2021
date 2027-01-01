#include "ml/ranking_view.h"

#include <map>

#include "ml/regulation_queries.h"

namespace pes::ml::view {
namespace {

// The group a team belongs to by its kind (0x1429802B0), of those that the two rankings can show: a nation's part of the world, clubs without a league. The
// table goes on with the leagues, whose names come from the competitions.
uint32_t group_text(const Team* t) {
  static const std::map<int, uint32_t> kGroups{{0, 6684815}, {1, 6684799}, {2, 6684925}, {3, 6684825}, {4, 6684801}, {69, 6684882}, {70, 6684942}, {73, 6684883}, {75, 6684943}};
  const auto g = t ? kGroups.find(t->kind & 0x7F) : kGroups.end();
  return g == kGroups.end() ? 0 : g->second;
}

}  // namespace

std::vector<RankedTeam> club_ranking(const World& w) {
  std::vector<RankedTeam> out;
  for (const uint32_t team : w.club_ranking)
    out.push_back({int(out.size()) + 1, team, first_league_regulation(w, team), group_text(w.team_of(team)), team == w.manager_club});
  return out;
}

std::vector<RankedTeam> nation_ranking(const World& w) {
  std::vector<RankedTeam> out;
  for (const auto& [team, place] : w.nation_ranking) out.push_back({int(place), team, -1, group_text(w.team_of(team)), team == w.national_job});
  return out;
}

}  // namespace pes::ml::view

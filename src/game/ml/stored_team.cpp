#include "ml/stored_team.h"

#include <algorithm>
#include <set>
#include <utility>

#include "ml/career_view.h"

namespace pes::ml {

std::vector<std::string> TeamFiles::names() {
  std::vector<std::string> out;
  for (const std::string& n : all_.names()) if (n.starts_with(kPrefix)) out.push_back(n.substr(kPrefix.size()));
  return out;
}

// 0x1413FAAA0 (what is taken and reset), 0x140ACB650 (the checks), 0x141522C30 (into the match).
BroughtTeam bring_team(World& w, const World& career) {
  using Refused = BroughtTeam::Refused;
  const view::ManagerView manager = view::manager_view(career);
  const Team* own = career.team_of(manager.club != view::kNoTeam ? manager.club : manager.nation);
  const auto same = own ? std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& t) { return view::team_id(t.handle) == view::team_id(own->handle); }) : w.teams.end();
  if (same == w.teams.end()) return {.refused = Refused::unknown_team};
  if (own->roster.size() < 11) return {.refused = Refused::too_few};

  std::set<uint32_t> known;
  for (const Player& p : w.players) known.insert(p.id30);
  BroughtTeam out{.team = view::team_id(own->handle) << 14 | uint32_t(w.teams.size())};
  Team team = *own;
  team.handle = out.team;
  team.user = false;
  team.coach = same->coach;
  team.roster.clear();
  for (const uint32_t index : own->roster) {
    Player p = career.players.at(index);
    out.strangers |= !known.contains(p.id30) && !known.contains(p.id30 & 0xF00FFFFFu);   // a player the career made goes by the one he was made from
    p.cond = 2;
    p.stamina = 100;
    p.days_out = 0;
    p.f14a = p.f148 = 0;
    p.team0 = p.club164 = out.team;
    team.roster.push_back(uint32_t(w.players.size()));
    w.players.push_back(std::move(p));
    w.dev.push_back(career.dev.at(index));
  }
  w.teams.push_back(std::move(team));
  return out;
}

}  // namespace pes::ml

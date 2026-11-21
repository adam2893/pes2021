#include "ml/career_squads.h"

#include <algorithm>
#include <set>

#include "team/ml_squads.h"

namespace pes::ml {

SquadReport build_creation_squads(std::vector<Player>& players, const std::vector<PlayerFile>& files, std::vector<Team>& teams,
                                  const std::map<uint32_t, std::vector<uint32_t>>& file_rosters, uint32_t date) {
  constexpr uint32_t kInvalid = 0xFFFFFFFFu;
  std::map<uint32_t, uint32_t> handle;  // Team.bin id -> handle
  std::set<uint32_t> non_club;
  for (const Team& t : teams) {
    handle[t.handle >> 14] = t.handle;
    if (t.non_club) non_club.insert(t.handle >> 14);
  }
  pes::team::MlInput in;
  for (const auto& [t, ids] : file_rosters)
    if (handle.count(t)) in.rosters[t] = ids;
  for (size_t i = 0; i < players.size(); ++i) in.players.push_back({players[i].id30, files[i].loan_owner, files[i].loan_end, uint8_t(files[i].rating)});
  in.is_ml_team = [&](uint32_t t) { return handle.count(t) != 0; };
  in.is_national = [&](uint32_t t) { return non_club.count(t) != 0; };
  in.ml_date = date;
  const auto r = pes::team::build_ml_squads(in);

  std::map<uint32_t, size_t> index;  // player id -> record index
  for (size_t i = 0; i < players.size(); ++i) index.emplace(players[i].id30, i);
  std::map<uint32_t, uint32_t> club_of;  // player id -> first club handle in record order holding him
  for (Team& t : teams) {
    t.roster.clear();
    if (t.non_club) continue;  // national squads: emptied by the setup, picked again later (not read)
    const auto it = r.rosters.find(t.handle >> 14);
    if (it == r.rosters.end()) continue;
    for (uint32_t id : it->second)
      if (const auto p = index.find(id); p != index.end()) {
        t.roster.push_back(uint32_t(p->second));
        club_of.emplace(id, t.handle);
      }
  }
  for (size_t i = 0; i < players.size(); ++i) {
    Player& p = players[i];
    const auto c = club_of.find(p.id30);
    p.team0 = c == club_of.end() ? kInvalid : c->second;
    p.club164 = p.team0;
    p.loan_owner = kInvalid;
    p.loan_end = 0;
    p.post_draw = true;
    if (!r.loaded.count(p.id30)) continue;
    const auto owner = handle.find(files[i].loan_owner);
    if (owner == handle.end()) continue;
    if (r.returned.count(p.id30)) {
      // the club he returned from: the first club in record order whose file roster listed him
      for (const Team& t : teams) {
        if (t.non_club || t.handle == owner->second) continue;
        const auto f = file_rosters.find(t.handle >> 14);
        if (f != file_rosters.end() && std::find(f->second.begin(), f->second.end(), p.id30) != f->second.end()) {
          p.loan_owner = p.club164 = t.handle;
          break;
        }
      }
    } else {
      p.loan_owner = owner->second;
      // shortcut: a later setup step moves the end to the close of its half-year (July to December -> 31 December, January to June ->
      // 30 June): a fit of 144 of 145 loans in probe 52, the step is not read (docs/ml-constructor-plan-2026-11-20.md section 12)
      const uint32_t e = files[i].loan_end, y = e / 10000, m = e / 100 % 100;
      p.loan_end = y | (m >= 7 ? 12u : 6u) << 16 | (m >= 7 ? 31u : 30u) << 24;
      p.post_draw = false;
    }
  }
  SquadReport rep{r.loaded.size(), r.returned.size(), {}};
  for (size_t i = 0; i < players.size(); ++i)
    if (r.returned.count(players[i].id30)) rep.returns.emplace_back(players[i].id30, files[i].loan_owner);
  return rep;
}

}  // namespace pes::ml

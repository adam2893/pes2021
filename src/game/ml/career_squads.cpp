#include "ml/career_squads.h"

#include <algorithm>
#include <set>

#include "ml/shirt_numbers.h"
#include "team/ml_squads.h"

namespace pes::ml {
namespace {
constexpr uint32_t kInvalidTeam = pes::competition::kInvalidTeamHandle;
}  // namespace


void build_creation_squads(std::vector<Player>& players, const std::vector<PlayerFile>& files, std::vector<Team>& teams,
                           const std::map<uint32_t, std::vector<uint32_t>>& file_rosters, uint32_t drop_owner) {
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
  in.drop_owner = drop_owner;
  const auto r = pes::team::load_ml_loans(in);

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
    p.team0 = c == club_of.end() ? kInvalidTeam : c->second;
    p.club164 = p.team0;
    p.loan_owner = kInvalidTeam;
    p.loan_end = 0;
    set_loan_flag(p, false);
    if (!r.loaded.count(p.id30)) continue;
    const auto owner = handle.find(files[i].loan_owner);
    if (owner == handle.end()) continue;
    p.loan_owner = owner->second;
    p.loan_end = files[i].loan_end == 0 ? 0 : date_from_yyyymmdd(files[i].loan_end);  // the World's 0 = no loan end
    set_loan_flag(p, true);
  }
}

SquadReport return_expired_loans(World& w, const std::map<uint32_t, std::vector<uint32_t>>& file_rosters, uint32_t season_start) {
  std::vector<Player>& players = w.players;
  std::vector<Team>& teams = w.teams;
  SquadReport rep;
  for (size_t i = 0; i < players.size(); ++i) {  // record order
    Player& p = players[i];
    if (!on_loan(p)) continue;
    ++rep.loaded;
    if (!date_before(p.loan_end, season_start)) continue;
    Team* owner = nullptr;
    for (Team& t : teams) if (t.handle == p.loan_owner) owner = &t;
    if (!owner || p.team0 == kInvalidTeam) continue;  // MLTransfer_Player_Move skips an invalid team
    // the club he returns from: the first club in record order, other than the owner, whose file roster listed him
    uint32_t from = kInvalidTeam;
    for (const Team& t : teams) {
      if (t.non_club || t.handle == owner->handle) continue;
      const auto f = file_rosters.find(t.handle >> 14);
      if (f != file_rosters.end() && std::find(f->second.begin(), f->second.end(), p.id30) != f->second.end()) { from = t.handle; break; }
    }
    for (Team& t : teams)
      if (&t != owner && !t.non_club) t.roster.erase(std::remove(t.roster.begin(), t.roster.end(), uint32_t(i)), t.roster.end());
    owner->roster.push_back(uint32_t(i));
    give_shirt(w, *owner, uint32_t(i));
    p.team0 = owner->handle;
    p.loan_owner = from;
    p.club164 = from != kInvalidTeam ? from : owner->handle;
    p.loan_end = 0;       // +0x16C = Date_Invalid
    set_loan_flag(p, false);  // +0x148 bit 16 cleared
    ++rep.returned;
    rep.returns.emplace_back(p.id30, owner->handle >> 14);
  }
  return rep;
}

}  // namespace pes::ml

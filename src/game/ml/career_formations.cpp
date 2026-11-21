#include "ml/career_formations.h"

#include <algorithm>

#include "ml/squad.h"

namespace pes::ml {

std::map<uint32_t, std::array<uint8_t, 11>> formation_positions(const std::vector<pesdb::Tactic>& tactics, const std::vector<pesdb::TacticSlot>& slots) {
  std::map<uint32_t, std::array<uint8_t, 11>> by_tactic;  // tactic id -> kind 0 positions
  for (const auto& s : slots)
    if (s.kind == 0 && s.slot < 11) by_tactic[s.tactic_id][s.slot] = uint8_t(s.position);
  std::map<uint32_t, std::array<uint8_t, 11>> out;
  for (const auto& t : tactics) {
    if (t.block() != 0) continue;
    const auto it = by_tactic.find(t.id);
    if (it != by_tactic.end()) out[t.team_id] = it->second;
  }
  return out;
}

FormationReport build_creation_formations(World& w, const FormationInput& in) {
  FormationReport rep;
  std::map<uint32_t, uint32_t> index;  // player id -> record index
  for (size_t i = 0; i < w.players.size(); ++i) index.emplace(w.players[i].id30, uint32_t(i));
  std::map<uint32_t, size_t> team_at;  // Team.bin id -> position in w.teams
  for (size_t i = 0; i < w.teams.size(); ++i) team_at.emplace(w.teams[i].handle >> 14, i);

  std::vector<Team> work = w.teams;  // the replay: load squads, then the setup's lineup steps
  rep.last_step.assign(w.teams.size(), FormationReport::kNone);
  for (Team& t : work) {
    const uint32_t id = t.handle >> 14;
    if (const auto p = in.positions.find(id); p != in.positions.end()) { t.pos = p->second; ++rep.positioned; }
    t.roster.clear();
    t.slots.fill(squad_detail::kEmpty);
    if (!is_club_team(t)) continue;
    if (const auto r = in.file_rosters.find(id); r != in.file_rosters.end())
      for (uint32_t pid : r->second)
        if (const auto x = index.find(pid); x != index.end()) t.roster.push_back(x->second);
    for (size_t k = 0; k < t.roster.size() && k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);  // step 1: squad order
    rep.last_step[size_t(&t - work.data())] = FormationReport::kLoad;
  }
  // Team_AutoSelectLineup mode 3: the ported search gives the XI; the bench order it leaves is the unread finaliser (Lineup_FinaliseA/B).
  // shortcut: squad.h set_starters keeps the previous bench order minus the new starters, so the bench (slots 11-39) of a rebuilt club
  // differs from the game's (0 of 319 rebuilt clubs equal on all 40 slots, probe 52); read the finaliser to replace it (plan section 12).
  auto rebuild = [&](Team& t) {
    if (!t.roster.empty()) set_starters(t, pes::match::auto_lineup(sim_team(w, t), in.rating));
  };
  // Team_Squad_RemovePlayer with the transfer flag: renumber the map (squad.h), then with more than 10 players left Team_AutoSelectLineup
  // context mode 1, here the kept starters locked and the open slots picked by the mode 3 search.
  auto repair_remove = [&](Team& t, uint32_t idx) {
    const auto it = std::find(t.roster.begin(), t.roster.end(), idx);
    if (it == t.roster.end()) return false;
    const size_t k = size_t(it - t.roster.begin());
    t.roster.erase(it);
    for (uint8_t& s : t.slots) {
      if (s == squad_detail::kEmpty) continue;
      if (s == k) s = squad_detail::kEmpty;
      else if (s > k) --s;
    }
    squad_detail::close_bench(t);
    if (t.roster.size() > 10) {
      std::array<int, 11> keep;
      for (size_t h = 0; h < 11; ++h) keep[h] = t.slots[h] == squad_detail::kEmpty ? -1 : int(t.slots[h]);
      set_starters(t, pes::match::auto_lineup(sim_team(w, t), in.rating, keep));
    }
    return true;
  };
  if (in.user_league_august_start)  // step 3
    for (Team& t : work)
      if (is_club_team(t) && in.rebuild_kinds.count(t.kind)) {
        rebuild(t);
        ++rep.kind_rebuilds;
        rep.last_step[size_t(&t - work.data())] = FormationReport::kKindRebuild;
      }
  for (const auto& [pid, owner] : in.returns) {  // step 4
    const auto x = index.find(pid);
    const auto o = team_at.find(owner);
    if (x == index.end() || o == team_at.end()) continue;
    for (Team& t : work) {  // the club holding him: first club in record order other than the owner
      if (!is_club_team(t) || (t.handle >> 14) == owner) continue;
      if (repair_remove(t, x->second)) { rep.last_step[size_t(&t - work.data())] = FormationReport::kRepair; break; }
    }
    roster_add(work[o->second], x->second);
    rebuild(work[o->second]);
    rep.last_step[o->second] = FormationReport::kAddRebuild;
    ++rep.returns;
  }

  for (size_t i = 0; i < w.teams.size(); ++i) {
    Team& t = w.teams[i];
    t.pos = work[i].pos;
    if (!is_club_team(t)) { t.slots.fill(squad_detail::kEmpty); continue; }
    if (work[i].roster == t.roster) { t.slots = work[i].slots; continue; }
    ++rep.roster_mismatch;  // keep the map valid: roster order
    t.slots.fill(squad_detail::kEmpty);
    for (size_t k = 0; k < t.roster.size() && k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);
  }
  return rep;
}

}  // namespace pes::ml

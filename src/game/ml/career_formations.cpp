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

uint8_t load_captain(const Team& t, const std::vector<Player>& players, const std::map<uint32_t, uint32_t>& file_captains) {
  const auto c = file_captains.find(t.handle >> 14);
  if (c == file_captains.end()) return squad_detail::kEmpty;
  for (size_t k = 0; k < t.roster.size() && k < squad_detail::kEmpty; ++k)
    if (t.roster[k] < players.size() && players[t.roster[k]].id30 == c->second) return uint8_t(k);
  return squad_detail::kEmpty;
}

void rebuild_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap) {
  if (t.roster.empty()) return;
  const auto sim = sim_team(w, t);
  const auto s = pes::match::auto_lineup_slots(sim, rating, cap);
  for (size_t k = 0; k < 40; ++k) t.slots[k] = s[k] < 0 ? squad_detail::kEmpty : uint8_t(s[k]);
  const int c = pes::match::lineup_captain(sim, s, t.captain == squad_detail::kEmpty ? -1 : int(t.captain));
  t.captain = c < 0 ? squad_detail::kEmpty : uint8_t(c);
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
    t.captain = squad_detail::kEmpty;
    if (!is_club_team(t)) continue;
    if (const auto r = in.file_rosters.find(id); r != in.file_rosters.end())
      for (uint32_t pid : r->second)
        if (const auto x = index.find(pid); x != index.end()) t.roster.push_back(x->second);
    const auto cb = in.captain_bytes.find(id);
    t.captain = cb != in.captain_bytes.end() ? cb->second : load_captain(t, w.players, in.file_captains);
    // step 1: squad order, all 40 slots (slot s = s also past the roster count, as at Run entry; probes 58 and 60: 97 load-only clubs)
    for (size_t k = 0; k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);
    rep.last_step[size_t(&t - work.data())] = FormationReport::kLoad;
  }
  // Lineup_FinaliseA after a lineup select: the captain on the new map.
  auto finalise_captain = [&](Team& t, const pes::match::SimTeam& sim, const std::array<int, 40>& s) {
    const int c = pes::match::lineup_captain(sim, s, t.captain == squad_detail::kEmpty ? -1 : int(t.captain));
    t.captain = c < 0 ? squad_detail::kEmpty : uint8_t(c);
  };
  // Team_AutoSelectLineup mode 3, all 40 slots: the XI search and Lineup_AssignB's bench (match::auto_lineup_slots). `cap` is the
  // lineup context's byte +8: 7 in MLSetup_RebuildLineupsByKind, 0x17 (Lineup_Context_Init) in Team_Squad_AddPlayer.
  auto rebuild = [&](Team& t, int cap) { rebuild_team_lineup(w, t, in.rating, cap); };
  auto repair_remove = [&](Team& t, uint32_t idx) { return remove_and_repair(w, t, idx, in.rating); };
  if (in.user_rebuild_at_load)  // step 1b
    for (Team& t : work)
      if (t.user) { rebuild(t, 0x17); rep.last_step[size_t(&t - work.data())] = FormationReport::kKindRebuild; }
  if (in.user_league_august_start)  // step 3
    for (Team& t : work)
      if (is_club_team(t) && in.rebuild_kinds.count(t.kind)) {
        rebuild(t, 7);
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
    // Team_Squad_AddPlayer: append (no slot byte written), then with more than 10 players Team_AutoSelectLineup, mode 1 on the kept map
    // for the user's team (formation +0x257: 0 on every team at Run entry and through creation in probes 52, 57, 58 and 60, the team
    // loader does not write it, so the zeroed record's 0; 0 means mode 1), mode 3 for the others.
    Team& add = work[o->second];
    const auto kept = add.slots;
    roster_add(add, x->second);
    if (add.user) {
      add.slots = kept;
      if (add.roster.size() > 10) {
        std::array<int, 40> map;
        for (size_t h = 0; h < 40; ++h) map[h] = kept[h] == squad_detail::kEmpty ? -1 : int(kept[h]);
        const auto sim = sim_team(w, add);
        const auto s = pes::match::repair_lineup_slots(sim, in.rating, map, 0x17);
        for (size_t h = 0; h < 40; ++h) add.slots[h] = s[h] < 0 ? squad_detail::kEmpty : uint8_t(s[h]);
        finalise_captain(add, sim, s);
      }
    } else if (add.roster.size() > 10) {
      rebuild(add, 0x17);
    }
    rep.last_step[o->second] = FormationReport::kAddRebuild;
    ++rep.returns;
  }

  for (size_t i = 0; i < w.teams.size(); ++i) {
    Team& t = w.teams[i];
    t.pos = work[i].pos;
    if (t.national && !t.roster.empty()) continue;  // the national squad pick's lineup (ml/national_squads.h), before these steps
    t.captain = squad_detail::kEmpty;
    if (!is_club_team(t)) { t.slots.fill(squad_detail::kEmpty); continue; }
    if (work[i].roster == t.roster) { t.slots = work[i].slots; t.captain = work[i].captain; continue; }
    ++rep.roster_mismatch;  // keep the map valid: roster order, no captain
    t.slots.fill(squad_detail::kEmpty);
    for (size_t k = 0; k < t.roster.size() && k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);
  }
  return rep;
}

}  // namespace pes::ml

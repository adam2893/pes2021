#include "ml/career_formations.h"

#include <algorithm>

#include "ml/manager_posts.h"
#include "ml/squad.h"

namespace pes::ml {

std::map<uint32_t, TacticBlocks> load_tactics(const std::vector<pesdb::Tactic>& tactics, const std::vector<pesdb::TacticSlot>& slots, const TacticOptions& options) {
  std::map<uint32_t, std::vector<const pesdb::TacticSlot*>> by_tactic;
  for (const auto& s : slots)
    if (s.kind < pes::team::TacticBlock::kFormations && s.slot < 11) by_tactic[s.tactic_id].push_back(&s);
  static constexpr int kFlagBit[7] = {25, 30, 28, 23, 29, 27, 26};
  static constexpr int kSliderField[5][2] = {{4, 4}, {19, 2}, {8, 4}, {0, 4}, {21, 2}};  // first bit, width; stored less 1
  std::map<uint32_t, TacticBlocks> out;
  for (const auto& t : tactics) {
    const auto rows = by_tactic.find(t.id);
    if (rows == by_tactic.end()) continue;
    const auto [team, added] = out.try_emplace(t.team_id);
    if (added) team->second.fill(pes::team::first_block());
    pes::team::TacticBlock& b = team->second[size_t(t.block())];
    for (size_t i = 0; i < b.kFlags; ++i) b.flag(i) = uint8_t(t.field(kFlagBit[i], 1));
    for (size_t i = 0; i < b.kSliders; ++i) b.slider(i) = uint8_t(t.field(kSliderField[i][0], kSliderField[i][1]) + 1);
    for (const pesdb::TacticSlot* s : rows->second) b.set_slot(s->kind, s->slot, uint8_t(s->position), s->x, s->y);
  }
  for (auto& [team, blocks] : out) {
    if (const auto o = options.find(team); o != options.end())
      for (size_t i = 0; i < 2; ++i)
        for (size_t k = 0; k < o->second.size(); ++k)
          if (pes::team::option_allowed(blocks[i], o->second[k])) blocks[i].option(k) = o->second[k];
    blocks[2] = blocks[0];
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

namespace {
int index_or_none(uint8_t x) { return x == squad_detail::kEmpty ? -1 : int(x); }
uint8_t byte_or_empty(int x) { return x < 0 ? squad_detail::kEmpty : uint8_t(x); }
}  // namespace

void finalise_lineup(const World& w, Team& t, const pes::match::SimTeam& sim, const pes::team::RatingTables& rating) {
  std::array<int, 40> slots;
  std::array<int, 6> takers;
  std::transform(t.slots.begin(), t.slots.end(), slots.begin(), index_or_none);
  std::transform(t.tactics.takers.begin(), t.tactics.takers.end(), takers.begin(), index_or_none);
  t.captain = byte_or_empty(pes::match::lineup_captain(sim, slots, index_or_none(t.captain)));
  takers = pes::match::lineup_takers(sim, slots, takers, [&](int role, int k) {
    const auto& f = w.dev[t.roster[size_t(k)]].f;
    return pes::team::taker_score(role, [&](int field) { return f[size_t(field)]; }, rating);
  });
  std::transform(takers.begin(), takers.end(), t.tactics.takers.begin(), byte_or_empty);
}

uint8_t load_third_taker(const World& w, const std::vector<uint32_t>& roster, const std::array<uint8_t, 6>& takers, const pes::team::RatingTables& rating) {
  uint8_t out = takers[2];
  int top = 0;
  for (size_t k = 0; k < 11 && k < roster.size(); ++k) {
    if (roster[k] >= w.dev.size() || k == takers[0] || k == takers[1]) continue;
    const auto& f = w.dev[roster[k]].f;
    const int score = f[0] == 0 ? 1 : pes::team::taker_score(2, [&](int field) { return f[size_t(field)]; }, rating);
    if (score > top) out = uint8_t(k), top = score;
  }
  return out;
}

void rebuild_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap, int mode, bool his_match) {
  if (t.roster.empty()) return;
  auto sim = sim_team(w, t);
  sim.user_match = his_match;
  const auto s = pes::match::auto_lineup_slots(sim, rating, cap, mode);
  std::transform(s.begin(), s.end(), t.slots.begin(), byte_or_empty);
  finalise_lineup(w, t, sim, rating);
}

void repair_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap, bool his_match) {
  std::array<int, 40> map;
  std::transform(t.slots.begin(), t.slots.end(), map.begin(), index_or_none);
  auto sim = sim_team(w, t);
  sim.user_match = his_match;
  const auto s = pes::match::repair_lineup_slots(sim, rating, map, cap);
  std::transform(s.begin(), s.end(), t.slots.begin(), byte_or_empty);
  finalise_lineup(w, t, sim, rating);
}

void choose_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap, bool his_match) {
  if (const int mode = t.tactics.support.lineup; mode <= pes::match::kLineupRepair) repair_team_lineup(w, t, rating, cap, his_match);
  else rebuild_team_lineup(w, t, rating, cap, mode, his_match);
}

std::vector<std::string> complete_tactics(World& w, const std::map<uint32_t, TacticBlocks>& of_team, const std::map<uint32_t, uint32_t>& team_of_coach_id,
                                          const pes::team::RatingTables& rating) {
  using pes::team::Tactics;
  size_t own = 0, by_rule = 0, changed = 0;
  const auto missing = [](const Tactics& t) { return t.blocks[0].slider(0) == 0 && t.positions() != std::array<uint8_t, 11>{}; };
  const TacticBlocks first = [] { TacticBlocks b; b.fill(pes::team::first_block()); return b; }();
  const auto complete = [&](Tactics& t, uint16_t at, const Team* team) {
    const auto positions = t.positions();
    const auto same = [&](const TacticBlocks& b) { return b[0].positions() == positions; };
    const TacticBlocks* found = nullptr;
    if (const auto of = at < w.coaches.size() && !is_manager(w, at) ? team_of_coach_id.find(w.coaches[at].id) : team_of_coach_id.end(); of != team_of_coach_id.end()) {
      if (const auto b = of_team.find(of->second); b != of_team.end()) found = &b->second, ++own;
    } else {
      ++by_rule;
      if (is_national_manager(w, at) && same(first)) found = &first;
      if (const auto b = team ? of_team.find(team->handle >> 14) : of_team.end(); !found && b != of_team.end() && same(b->second)) found = &b->second;
      if (!found)
        if (const auto b = std::find_if(of_team.begin(), of_team.end(), [&](const auto& x) { return same(x.second); }); b != of_team.end()) found = &b->second;
    }
    t.blocks = found ? *found : first;
    if (!same(t.blocks)) ++changed;
    t.set_positions(positions);
    t.blocks[2] = t.blocks[0];
  };
  for (Team& t : w.teams) {
    if (!missing(t.tactics)) continue;
    complete(t.tactics, t.coach, &t);
    if (!t.roster.empty()) finalise_lineup(w, t, sim_team(w, t), rating);
  }
  for (size_t c = 0; c < w.coaches.size(); ++c)
    if (missing(w.coaches[c].tactics)) complete(w.coaches[c].tactics, uint16_t(c), nullptr);
  std::vector<std::string> notes;
  if (own) notes.push_back("tactics of " + std::to_string(own) + " coaches taken from the game's files");
  if (by_rule) notes.push_back("the manager's tactics (records: " + std::to_string(by_rule) + ") chosen by their positions; such a save does not hold which they were");
  if (changed) notes.push_back(std::to_string(changed) + " of them have other positions than the files give; the saved positions stay");
  return notes;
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
    if (const auto p = in.tactics.find(id); p != in.tactics.end()) { t.tactics.blocks = p->second; ++rep.positioned; }
    t.roster.clear();
    t.slots.fill(squad_detail::kEmpty);
    t.captain = squad_detail::kEmpty;
    t.tactics.takers.fill(pes::team::kNoTaker);
    if (!is_club_team(t)) continue;
    if (const auto r = in.file_rosters.find(id); r != in.file_rosters.end())
      for (uint32_t pid : r->second)
        if (const auto x = index.find(pid); x != index.end()) t.roster.push_back(x->second);
    const auto cb = in.captain_bytes.find(id);
    t.captain = cb != in.captain_bytes.end() ? cb->second : load_captain(t, w.players, in.file_captains);
    if (const auto k = in.file_takers.find(id); k != in.file_takers.end()) t.tactics.takers = k->second;
    // step 1: squad order, all 40 slots (slot s = s also past the roster count, as at Run entry; probes 58 and 60: 97 load-only clubs)
    for (size_t k = 0; k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);
    rep.last_step[size_t(&t - work.data())] = FormationReport::kLoad;
  }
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
    // Team_Squad_AddPlayer (add_and_rebuild): mode 1 on the kept map for the manager's club, the mode 3 rebuild for the others.
    add_and_rebuild(w, work[o->second], x->second, in.rating);
    rep.last_step[o->second] = FormationReport::kAddRebuild;
    ++rep.returns;
  }

  for (size_t i = 0; i < w.teams.size(); ++i) {
    Team& t = w.teams[i];
    t.tactics.blocks = work[i].tactics.blocks;
    if (t.national && !t.roster.empty()) continue;  // the national squad pick's lineup (ml/national_squads.h), before these steps
    t.captain = squad_detail::kEmpty;
    t.tactics.takers.fill(pes::team::kNoTaker);
    if (!is_club_team(t)) { t.slots.fill(squad_detail::kEmpty); continue; }
    if (work[i].roster == t.roster) { t.slots = work[i].slots; t.captain = work[i].captain; t.tactics.takers = work[i].tactics.takers; continue; }
    ++rep.roster_mismatch;  // keep the map valid: roster order, no captain
    t.slots.fill(squad_detail::kEmpty);
    for (size_t k = 0; k < t.roster.size() && k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);
  }
  return rep;
}

}  // namespace pes::ml

#include "ml/national_squads.h"

#include <algorithm>
#include <array>
#include <utility>

#include "competition/club_ranking.h"
#include "ml/calendar.h"
#include "ml/career_formations.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/shirt_numbers.h"
#include "ml/squad.h"

namespace pes::ml {

namespace {

constexpr uint32_t kNone = UINT32_MAX;
constexpr size_t kSquad = 23;

std::array<int32_t, pes::team::kGetters> getters(const World& w, uint32_t idx) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return g;
}

// FUN_1413179A0: one pass over the slots (raw position per slot), filling `ref` (player index per slot, kNone = empty).
void select(const World& w, const pes::team::RatingTables& t, const std::vector<uint32_t>& cand, const std::array<int, kSquad>& pos,
            std::array<uint32_t, kSquad>& ref, int mode) {
  auto used = [&](uint32_t idx) { return std::find(ref.begin(), ref.end(), idx) != ref.end(); };
  for (size_t s = 0; s < ref.size(); ++s) {
    uint32_t best = kNone;
    int best_r = 0;
    for (uint32_t idx : cand) {
      const Player& p = w.players[idx];
      const auto g = getters(w, idx);
      if (mode <= 2) {
        const bool ok = (p.w13c & 0xF) != 4 && !(p.w13c >> 26 & 1) && p.days_out == 0 && std::min(w.dev[idx].f[0x30], 7) != 0;
        if (!ok) continue;
      }
      if (used(idx)) continue;
      if (mode < 3 && pes::team::position_flag(g, pos[s]) == 0) continue;
      const int r = pes::team::position_rating(g, t, pos[s], 2) & 0xFF;
      if (best == kNone || best_r < r) { best = idx; best_r = r; }
    }
    if (best != kNone && !used(best)) ref[s] = best;
  }
}

// NationalSquad_Pick (0x1413162E0) for one team, whose captain stays as Lineup_FinaliseA's first choice. `in_order`: the numbers are 1 to 23, else
// the rule of ml/shirt_numbers.h gives them one after the other (the original's numbering flag).
void pick_squad(World& w, const pes::team::RatingTables& t, Team& team, NationalSquads& out, bool in_order) {
  ++out.teams;
  std::vector<uint32_t> cand;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const uint32_t state = w.players[i].w13c & 0xF;
    if (state != 5 && state != 6 && int(w.players[i].f144) == team.country) cand.push_back(i);
  }
  std::array<int, kSquad> pos{};
  for (size_t k = 0; k < 11; ++k) pos[k] = pos[11 + k] = team.tactics.blocks[0].position(0, k);
  pos[22] = 0;
  std::array<uint32_t, kSquad> ref;
  ref.fill(kNone);
  select(w, t, cand, pos, ref, 2);
  if (std::count(ref.begin(), ref.end(), kNone)) {
    ++out.mode3;
    select(w, t, cand, pos, ref, 3);
    if (std::count(ref.begin(), ref.end(), kNone)) ++out.short_squads;
  }
  for (const uint32_t p : team.roster) w.players[p].nation_shirt = 0;
  team.roster.clear();
  for (size_t s = 0; s < ref.size(); ++s)
    if (ref[s] != kNone) {
      if (in_order) w.players[ref[s]].nation_shirt = uint16_t(s + 1);
      else give_shirt(w, team, ref[s]);
      team.roster.push_back(ref[s]);
    }
  // Team_AutoSelectLineup mode 3 (cap 0x17), then Lineup_FinaliseA
  team.slots.fill(squad_detail::kEmpty);
  team.tactics.takers.fill(pes::team::kNoTaker);
  if (team.roster.empty()) { team.captain = squad_detail::kEmpty; return; }
  rebuild_team_lineup(w, team, t, 0x17);
}

}  // namespace

NationalSquads pick_national_squads(World& w, const pes::team::RatingTables& t, const std::map<uint32_t, uint8_t>& load_captains) {
  NationalSquads out;
  for (Team& team : w.teams) {
    if (!team.national) continue;
    const auto c = load_captains.find(team.handle);  // formation +0x251, not reset by the pick
    team.captain = c == load_captains.end() ? squad_detail::kEmpty : c->second;
    pick_squad(w, t, team, out, true);
  }
  return out;
}

std::optional<int> call_up_competition(const World& w, uint32_t date) {
  constexpr int kFriendlies = 56, kWorldCup = 34;
  if (!calendar_has_event(w, kCallUpDay, date) && !calendar_has_event(w, kCallUpDay + 1, date)) return std::nullopt;
  // By confederation: its own tournament and its qualifying rounds for the World Cup.
  constexpr std::array<std::array<int, 2>, 6> kOwn{{{41, 36}, {43, 38}, {44, 39}, {-1, -1}, {46, 40}, {43, 37}}};
  const int group = nation_group(w, w.national_job);
  if (group < 0 || size_t(group) >= kOwn.size() || kOwn[size_t(group)][0] < 0) return kFriendlies;
  const auto& own = kOwn[size_t(group)];
  const Match* next = nullptr;
  for (const auto& day : matches_by_day(w))
    for (const Match* one : day) {
      const Match& m = *one;
      if (day_number(m.date) <= day_number(date) || m.home == competition::kInvalidTeamHandle || m.away == competition::kInvalidTeamHandle) continue;
      const World::RegWords* r = reg_of(w, m.reg);
      const int parent = regulation_parent_or_self(w, m.reg);
      if (!r || r->w230 != 1 || (parent != kWorldCup && parent != own[0] && parent != own[1] && parent != kFriendlies)) continue;
      if (!next || day_number(m.date) < day_number(next->date)) next = &m;
    }
  return next ? regulation_parent_or_self(w, next->reg) : kFriendlies;
}

bool names_squad(const World& w, uint32_t nation, uint32_t date) {
  const int year = date_year(date) & 3, month = date_month(date), group = nation_group(w, nation);
  constexpr int kEurope = 0, kSouthAmerica = 1;
  if (year == 1 && month == 3) return group == kEurope;
  return year != 0 || (month != 9 && month != 10) || group != kSouthAmerica;
}

void national_squads_day(World& w, const pes::team::RatingTables& t, std::vector<std::string>* issues) {
  if (!calendar_has_event(w, kCallUpDay, w.date)) return;
  NationalSquads out;
  for (Team& team : w.teams)
    if (team.national && team.handle != w.national_job && names_squad(w, team.handle, w.date)) pick_squad(w, t, team, out, false);
  Team* own = w.team_of(w.national_job);
  if (!own) return;
  if (std::exchange(w.job.squad_nation, w.national_job) != w.national_job) return pick_squad(w, t, *own, out, false);
  // On these two days (30 June, 31 December) it would also replace the injured; no calendar has a call-up on either.
  if (issues && (calendar_has_event(w, 15, w.date) || calendar_has_event(w, 17, w.date))) issues->push_back("national squad: injured players replaced on a call-up day");
  repair_team_lineup(w, *own, t);
  if (own->roster.size() < kSquad) pick_squad(w, t, *own, out, false);
}

bool may_choose_national_squad(const World& w) { return w.team_of(w.national_job) && calendar_has_event(w, kCallUpDay, w.date); }

std::vector<uint32_t> national_candidates(const World& w) {
  std::vector<uint32_t> out;
  const Team* own = w.team_of(w.national_job);
  if (!own) return out;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    if (int(p.f144) == own->country && (p.w13c & 0xF) != 6 && std::find(own->roster.begin(), own->roster.end(), i) == own->roster.end()) out.push_back(i);
  }
  return out;
}

bool change_national_player(World& w, const pes::team::RatingTables& t, uint32_t leaves, uint32_t comes) {
  const std::vector<uint32_t> candidates = national_candidates(w);
  if (!may_choose_national_squad(w) || std::find(candidates.begin(), candidates.end(), comes) == candidates.end()) return false;
  Team& own = *w.team_of(w.national_job);
  const auto at = std::find(own.roster.begin(), own.roster.end(), leaves);
  if (at == own.roster.end()) return false;
  // Without the flag of a transfer the removal empties the man's place in the line-up, renumbers no other, and forgets who takes the set pieces.
  const auto place = std::find(own.slots.begin(), own.slots.end(), uint8_t(at - own.roster.begin()));
  if (place != own.slots.end()) *place = squad_detail::kEmpty;
  own.roster.erase(at);
  own.tactics.takers.fill(pes::team::kNoTaker);
  if (own.roster.size() > 10) choose_team_lineup(w, own, t);
  w.players[leaves].nation_shirt = 0;
  give_shirt(w, own, comes);
  add_and_rebuild(w, own, comes, t);
  return true;
}

std::vector<std::pair<uint32_t, uint32_t>> national_strengths(const World& w, const pes::team::RatingTables& t) {
  std::vector<std::pair<uint32_t, uint32_t>> out;
  for (const Team& team : w.teams) {
    if (!team.national) continue;
    std::vector<uint8_t> v;
    for (uint32_t idx : team.roster)
      v.push_back(uint8_t((pes::team::player_rating(getters(w, idx), t) & 0xFF) + std::min(w.dev[idx].f[0x30], 7)));
    out.push_back({team.handle, pes::competition::club_strength(v)});
  }
  return out;
}

}  // namespace pes::ml

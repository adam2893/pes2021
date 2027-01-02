#include "ml/regulation_queries.h"

#include <algorithm>
#include <bit>
#include <span>
#include <unordered_map>

#include "ml/competition_mode.h"

namespace pes::ml {

const World::RegWords* reg_of(const World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  return it == w.reg_words.end() ? nullptr : &it->second;
}

int period_of(const World::RegWords& r) { return int(r.period()); }
int area_of(const World::RegWords& r) { return int(r.area()); }
int conf_of(const World::RegWords& r) { return int(r.conf()); }

int filed_rounds(const World& w, int reg) {
  uint64_t seen = 0;
  for (const Match& m : w.matches) if (m.reg == reg) seen |= uint64_t{1} << (m.round & 0x3F);
  return std::popcount(seen);
}

bool is_league_type(int period) { return period >= 0 && period < 16 && (0xF9C2u >> period & 1); }
bool is_preliminary_type(int period) { return period >= 0 && period < 64 && (0x140001040630ull >> period & 1); }
bool is_first_league_period(int period) { return period >= 0 && period < 50 && (0x2000000000842ull >> period & 1); }

int first_league_regulation(const World& w, uint32_t team) {
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (id == -1 || !r || !is_first_league_period(period_of(*r))) continue;
    const auto lt = w.reg_teams.find(id);
    if (lt != w.reg_teams.end() && std::find(lt->second.begin(), lt->second.end(), team) != lt->second.end()) return id;
  }
  return -1;
}

int regulation_parent_or_self(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  return r && r->w76 != -1 ? r->w76 : reg;
}

int previous_stage(const World& w, int reg) {
  const int top = regulation_parent_or_self(w, reg);
  for (const auto& [id, r] : w.regs) {
    const World::RegWords* rw = reg_of(w, id);
    if (rw && rw->w76 < 0 && rw->next == top) return id;
  }
  return -1;
}

std::vector<std::vector<const Match*>> matches_by_day(const World& w) {
  std::unordered_map<int, const Match*> of;
  for (const Match& m : w.matches) of.emplace(int(m.record), &m);
  std::vector<std::vector<const Match*>> out(w.day_matches.size());
  for (size_t d = 0; d < out.size(); ++d)
    for (const int record : w.day_matches[d])
      if (const auto it = of.find(record); it != of.end()) out[d].push_back(it->second);
  return out;
}

std::vector<int> regulation_children(const World& w, int reg) {
  std::vector<int> out;
  for (const auto& [id, r] : w.reg_words) if (id != reg && r.w76 == reg) out.push_back(id);
  return out;
}

std::vector<int> competition_regulations(const World& w, int code, bool groups) {
  static constexpr int kStages[] = {1, 2, 3, 4, 5, 6, 12, 13, 14, 15, 16, 17, 18, 20, 22, 24, 26, 28, 30, 31, 32, 33, 34, 35, 36, 37, 39, 40, 42, 44, 46, 48, 49, 50, 52, 23};
  static constexpr int kParts[] = {1, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 19, 21, 22, 25, 27, 29, 30, 31, 32, 33, 34, 35, 36, 38, 39, 41, 43, 45, 47, 48, 49, 51, 52, 23};
  std::vector<int> out;
  for (const int period : groups ? std::span<const int>(kParts) : std::span<const int>(kStages))
    for (const auto& [id, _] : w.regs)
      if (const World::RegWords* r = reg_of(w, id); r && r->kind == code && period_of(*r) == period) out.push_back(id);
  return out;
}

int competition_stage(const World& w, int code, int which) {
  std::vector<int> parents;
  for (const auto& [id, _] : w.regs) {
    const World::RegWords* r = reg_of(w, id);
    if (!r || r->kind != code) continue;
    const int parent = regulation_parent_or_self(w, id);
    if (std::find(parents.begin(), parents.end(), parent) != parents.end()) continue;
    parents.push_back(parent);
    const bool qualifying = is_preliminary_type(r->period());
    if (which == 0 ? qualifying : which == 2 ? r->type == 2 && !qualifying : r->type == which) return id;
  }
  return -1;
}

int last_country_regulation(const World& w, int country, int period) {
  int out = -1;
  for (const auto& [id, n] : w.regs)
    if (const World::RegWords* r = reg_of(w, id); r && area_of(*r) == country && period_of(*r) == period) out = id;
  return out;
}

int national_cup(const World& w, int league) {
  const World::RegWords* l = reg_of(w, league);
  if (!l || !is_league_type(period_of(*l))) return -1;
  for (const auto& [id, n] : w.regs)
    if (const World::RegWords* r = reg_of(w, id); r && period_of(*r) == 2 && area_of(*r) == area_of(*l)) return id;
  return -1;
}

bool lists_team(const World& w, int reg, uint32_t team) {
  if (!reg_of(w, reg)) return false;
  const auto l = w.reg_teams.find(regulation_parent_or_self(w, reg));
  return l != w.reg_teams.end() && std::find(l->second.begin(), l->second.end(), team) != l->second.end();
}

bool lists_team_competition(const World& w, int reg) {
  const World::RegWords* rw = reg_of(w, reg);
  if (!rw) return false;
  if (rw->type == 1 || rw->type == 5 || rw->type == 6 || reg == 9 || reg == 41 || reg == 77 || reg == 104) return true;
  for (const auto& [c, cw] : w.reg_words) if (c != reg && cw.w76 == reg) return false;  // Competition_Regulation_GetChildIds non-empty
  return !(rw->type == 4 && rw->w230 == 0);
}

bool in_relegation_zone(const World& w, const CompetitionTables& t, int reg, uint32_t team) {
  const World::RegWords* r = reg_of(w, reg);
  const auto* row = t.kickoff.find(reg);
  if (!r || r->below == -1 || !row) return false;
  const auto table = reg_table(w, reg);
  const auto at = std::find_if(table.begin(), table.end(), [&](const auto& place) { return place.team == team; });
  return at != table.end() && table.end() - at <= row->relegated;
}

int country_regulation(const World& w, int reg, int period) {
  const World::RegWords* own = reg_of(w, reg);
  const int area = own ? area_of(*own) : 0;
  for (const auto& [id, teams] : w.regs)
    if (const World::RegWords* o = reg_of(w, id); o && area_of(*o) == area && period_of(*o) == period) return id;
  return 0xFFFF;
}

int promotion_playoff(const World& w, int league) {
  const World::RegWords* r = reg_of(w, league);
  return r && r->division() == 2 ? country_regulation(w, league, 4) : 0xFFFF;
}

bool is_promoted(const World& w, const CompetitionTables& t, int league, uint32_t team) {
  const World::RegWords* r = reg_of(w, league);
  const auto* row = t.kickoff.find(league);
  if (!r || r->division() != 2) return false;
  const int playoff = promotion_playoff(w, league);
  const uint32_t winner = playoff == 0xFFFF ? pes::competition::kInvalidTeamHandle : knockout_winner(w, playoff);
  if (winner != pes::competition::kInvalidTeamHandle && winner == team) return true;
  int up = winner != pes::competition::kInvalidTeamHandle;
  for (const auto& place : reg_table(w, league)) {
    if (!row || up >= row->promoted) break;
    const Team* tm = place.team == winner ? nullptr : w.team_of(place.team);
    if (!tm || tm->parent != pes::competition::kInvalidTeamHandle) continue;
    if (place.team == team) return true;
    ++up;
  }
  return false;
}

int last_place_into(const World& w, const CompetitionTables& t, int league, int kind) {
  constexpr int kLeagueHead = 12, kLast = 28;   // a slot's place: 12 and the place in the table
  const World::RegWords* r = reg_of(w, league);
  int last = 0;
  if (!r || r->division() != 1 || !is_league_type(period_of(*r))) return last;
  for (const auto& s : t.qual_slots)
    if (s.reg == league && s.kind == kind && s.pos > kLeagueHead && s.pos <= kLeagueHead + kLast) last = std::max(last, int(s.pos) - kLeagueHead);
  return last;
}

int second_stage(const World& w, int league) {
  constexpr int kOpening = 7, kClosing = 8, kOpeningTitle = 9, kClosingTitle = 10;
  const World::RegWords* r = reg_of(w, league);
  const int period = r ? period_of(*r) : 0;
  return period == kOpening ? country_regulation(w, league, kOpeningTitle) : period == kClosing ? country_regulation(w, league, kClosingTitle) : 0xFFFF;
}

bool is_super_cup(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  return r && period_of(*r) == 3;
}

bool is_cup_period(int period) { return period == 2 || period == 16 || period == 17; }

bool is_cup(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  return r && is_cup_period(period_of(*r));
}

int confederation_group_of(int conf) {
  switch (conf) {
    case 0: case 2: return 2;
    case 1: return 0;
    case 3: return 5;
    case 5: return 1;
    case 6: return 4;
    default: return 6;
  }
}

int confederation_group(const World& w, int reg) {
  const auto* r = reg_of(w, reg);
  if (r && r->w76 != -1) r = reg_of(w, r->w76);
  return r ? confederation_group_of(conf_of(*r)) : 6;
}

int nation_group(const World& w, uint32_t team) {
  constexpr std::array<int, 5> kGroup{0, 4, 5, 1, 2};
  const Team* t = w.team_of(team);
  return t && t->kind >= 0 && size_t(t->kind) < kGroup.size() ? kGroup[size_t(t->kind)] : 6;
}

int regulation_zone(const World& w, const CompetitionTables& t, int reg) {
  if (reg == 99) return 0;
  const auto* r = reg_of(w, reg);
  const auto z = r ? t.area_zone.find(area_of(*r)) : t.area_zone.end();
  return z == t.area_zone.end() ? 5 : z->second;
}

int calendar_type(const World& w, const CompetitionTables& t, int reg) {
  const auto* r = reg_of(w, reg);
  return reg == 99 || (r && is_league_type(period_of(*r))) ? regulation_zone(w, t, reg) : 5;
}

// The KONAMI League counts as a league of two calendar years whatever its clubs are (EditData +0x1787B58 == 0x56).
static bool in_konami_league(const World& w) { return w.mode.kind == World::Mode::Kind::league && own_rules(w.mode); }

bool icc_zone(const World& w, const CompetitionTables& t, int reg) {
  if (in_konami_league(w)) return true;
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return false;
  const int a = area_of(*r);
  if (a == 0 || a == 0x1D) return false;
  const auto z = t.area_zone.find(a);
  const int zone = z == t.area_zone.end() ? 5 : z->second;
  return zone == 0 || zone == 3;
}

bool icc_eligible(const World& w, const CompetitionTables& t, uint32_t team) {
  if (in_konami_league(w)) return true;
  const int league = first_league_regulation(w, team);
  return league >= 0 && icc_zone(w, t, league);
}

Season club_season(const World& w, const CompetitionTables& t, uint32_t team) {
  const int y = date_year(w.date);
  if (!icc_eligible(w, t, team)) return {make_date(y, 1, 1), make_date(y, 12, 31)};
  const int start = date_before(w.date, make_date(y, 7, 1)) ? y - 1 : y;
  return {make_date(start, 7, 1), make_date(start + 1, 6, 30)};
}

bool league_regulation_19_or_80(const World& w, uint32_t team) {
  if (team == 0xFFFFFFFFu) return false;
  const int r = first_league_regulation(w, team);
  return r == 19 || r == 80;
}

bool reserve_pair(const World& w, uint32_t team) {
  const Team* t = w.team_of(team);
  return t && t->parent != pes::competition::kInvalidTeamHandle && league_regulation_19_or_80(w, team) && league_regulation_19_or_80(w, t->parent);
}

bool player_young_or_regulated(const World& w, uint32_t player) {
  const Player& pl = w.players[player];
  if ((pl.age & 0xFF) <= 24) return true;
  if (league_regulation_19_or_80(w, pl.team0)) return true;
  return on_loan(pl) && league_regulation_19_or_80(w, pl.loan_owner);
}

}  // namespace pes::ml

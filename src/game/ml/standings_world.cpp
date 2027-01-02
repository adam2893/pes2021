#include "ml/standings_world.h"

#include <algorithm>

#include "ml/regulation_queries.h"

namespace pes::ml {

using pes::competition::CompetitionSlot;

bool plays_in(const World& w, const Team& t, int reg) {
  if (competition_slot(t, reg)) return true;
  const auto list = w.reg_teams.find(reg);
  return list != w.reg_teams.end() && std::find(list->second.begin(), list->second.end(), t.handle) != list->second.end();
}

const CompetitionSlot* competition_slot(const Team& t, int reg) {
  for (const CompetitionSlot& s : t.competitions)
    if (s.reg != pes::competition::kFreeCompetitionSlot && s.reg == uint16_t(reg)) return &s;
  return nullptr;
}

CompetitionSlot* competition_slot(Team& t, int reg) {
  return const_cast<CompetitionSlot*>(competition_slot(static_cast<const Team&>(t), reg));
}

std::vector<pes::competition::HeadToHeadMatch> head_to_head_matches(const World& w, int reg) {
  std::vector<pes::competition::HeadToHeadMatch> out;
  for (const Match& m : w.matches) {
    if (!(m.played || m.recorded)) continue;
    if (m.reg != reg) {
      const World::RegWords* r = reg_of(w, m.reg);
      if (!r || r->w76 != reg) continue;
    }
    out.push_back({m.home, m.away, m.goals.home + m.goals.et_home, m.goals.away + m.goals.et_away});
  }
  return out;
}

std::vector<int> regulation_criteria(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  return pes::competition::standings_criteria(pes::competition::standings_mode(reg, r != nullptr, r ? r->w2f8 : 0));
}

std::vector<pes::competition::StandingsRow> standings_rows(const World& w, int reg, const std::vector<uint32_t>& teams) {
  std::vector<pes::competition::StandingsRow> rows;
  for (uint32_t h : teams) {
    pes::competition::StandingsRow row;
    row.team = h;
    const size_t i = h & 0x3FFF;
    if (i < w.teams.size()) {
      if (const CompetitionSlot* s = competition_slot(w.teams[i], reg)) row.stats = *s;
      row.control = w.teams[i].user ? 0 : 0xFF;
    }
    rows.push_back(row);
  }
  return rows;
}

void update_competition_slots(World& w, const Match& m, SlotUpdateSource src) {
  const bool neutral = match_venue_needed(w, m);
  for (int side = 0; side < 2; ++side) {
    const uint32_t h = side == 0 ? m.home : m.away;
    if ((h & 0x3FFF) >= w.teams.size()) continue;
    Team& t = w.teams[h & 0x3FFF];
    CompetitionSlot* s = competition_slot(t, m.reg);
    if (!s) {
      if (src == SlotUpdateSource::Record) continue;
      s = &t.competitions[0];
    }
    const int outcome = match_record_outcome(m, side);
    const uint8_t pts = outcome == 0 ? 3 : outcome == 2 ? 1 : 0;
    const bool won = outcome == 0, drawn = outcome == 2, lost = outcome == 1;
    const bool away_counts = side == 1 && !neutral;
    const bool away_win = won && away_counts;
    // The game sums each side's goals and extra-time goals as bytes.
    const uint8_t gf = uint8_t((side == 0 ? m.goals.home + m.goals.et_home : m.goals.away + m.goals.et_away) & 0xFF);
    const uint8_t ga = uint8_t((side == 0 ? m.goals.away + m.goals.et_away : m.goals.home + m.goals.et_home) & 0xFF);
    const int away_goals = away_counts ? gf : 0;
    auto add = [&](CompetitionSlot& c) {
      c.played = uint8_t(c.played + 1);
      c.points = uint8_t(c.points + pts);
      c.wins = uint8_t(c.wins + won);
      c.draws = uint8_t(c.draws + drawn);
      c.losses = uint8_t(c.losses + lost);
      c.goals_for += gf;
      c.goals_against += ga;
      c.away_goals += away_goals;
    };
    add(*s);
    s->away_wins = uint8_t(s->away_wins + away_win);
    const int kind = regulation_parent_or_self(w, m.reg);
    if (kind == m.reg || !lists_team_competition(w, kind)) continue;
    CompetitionSlot* p = competition_slot(t, kind);
    if (!p) continue;
    add(*p);
    p->away_wins = src == SlotUpdateSource::Record ? uint8_t(p->wins + away_win) : uint8_t(p->away_wins + away_win);
  }
}

void clear_competition_slots(World& w, const std::vector<int>& regs) {
  for (Team& t : w.teams)
    for (int r : regs)
      if (CompetitionSlot* s = competition_slot(t, r)) *s = CompetitionSlot{};
}

namespace {
Team* live_team(World& w, uint32_t h) {
  if (h == pes::competition::kInvalidTeamHandle || (h & 0x3FFF) >= w.teams.size()) return nullptr;
  return &w.teams[h & 0x3FFF];
}
}  // namespace

void enter_competition(World& w, int reg, const std::vector<uint32_t>& live) {
  const World::RegWords* rw = reg_of(w, reg);
  if (!rw) return;
  for (auto* races : {&w.title_races, &w.group_races}) std::erase_if(*races, [&](const TitleRace& r) { return r.reg == reg; });  // 0x14134EB80
  if (lists_team_competition(w, reg))
    for (uint32_t h : live) {
      Team* t = live_team(w, h);
      if (!t || competition_slot(*t, reg)) continue;
      for (CompetitionSlot& s : t->competitions)
        if (s.reg == pes::competition::kFreeCompetitionSlot) { s.reg = uint16_t(reg); break; }
    }
  // Competition_Team_CopySplitStageByte
  const int period = period_of(*rw);
  if (period < 13 || period > 15) return;
  const int country = area_of(*rw);
  int phase = -1;
  for (const auto& [id, n] : w.regs) {
    const World::RegWords* p = reg_of(w, id);
    if (p && area_of(*p) == country && period_of(*p) == 12) { phase = id; break; }
  }
  if (phase < 0) return;
  const bool halve = country == 8 || country == 11, copy = country == 12 || country == 15;
  if (!halve && !copy) return;
  for (uint32_t h : live) {
    Team* t = live_team(w, h);
    if (!t) continue;
    CompetitionSlot* to = competition_slot(*t, reg);
    const CompetitionSlot* from = competition_slot(*t, phase);
    if (!to || !from) continue;
    to->points = halve ? uint8_t((from->points >> 1) + (from->points & 1)) : from->points;
  }
}

pes::competition::SortReport sort_regulation_standings(const World& w, int reg, std::vector<pes::competition::StandingsRow>& rows) {
  return pes::competition::sort_standings(rows, regulation_criteria(w, reg), head_to_head_matches(w, reg));
}

}  // namespace pes::ml

#include "ml/standings_world.h"

#include "ml/regulation_queries.h"

namespace pes::ml {

using pes::competition::CompetitionSlot;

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
    const int kind = regulation_kind_of(w, m.reg);
    if (kind == m.reg || !lists_team_competition(w, kind)) continue;
    CompetitionSlot* p = competition_slot(t, kind);
    if (!p) continue;
    add(*p);
    p->away_wins = src == SlotUpdateSource::Record ? uint8_t(p->wins + away_win) : uint8_t(p->away_wins + away_win);
  }
}

pes::competition::SortReport sort_regulation_standings(const World& w, int reg, std::vector<pes::competition::StandingsRow>& rows) {
  return pes::competition::sort_standings(rows, regulation_criteria(w, reg), head_to_head_matches(w, reg));
}

}  // namespace pes::ml

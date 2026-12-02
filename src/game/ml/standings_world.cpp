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

pes::competition::SortReport sort_regulation_standings(const World& w, int reg, std::vector<pes::competition::StandingsRow>& rows) {
  return pes::competition::sort_standings(rows, regulation_criteria(w, reg), head_to_head_matches(w, reg));
}

}  // namespace pes::ml

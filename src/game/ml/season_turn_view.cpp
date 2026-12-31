#include "ml/season_turn_view.h"

#include <algorithm>

#include "ml/regulation_queries.h"

namespace pes::ml::view {
namespace {

int league_above(const World& w, int league) {
  for (const auto& [id, _] : w.regs) if (const World::RegWords* r = reg_of(w, id); r && r->below == league) return id;
  return -1;
}

}  // namespace

std::optional<DivisionExchange> division_exchange(const World& w, const CompetitionTables& t, uint32_t club) {
  constexpr size_t kPlaces = 4;   // a side of the page
  const int league = first_league_regulation(w, club);
  const World::RegWords* own = reg_of(w, league);
  if (!own) return std::nullopt;
  const int above = league_above(w, league);
  const bool has_below = reg_of(w, own->below) != nullptr;
  if (above < 0 && !has_below) return std::nullopt;
  if (w.job.took_over)
    if (const World::RegWords* left = reg_of(w, first_league_regulation(w, w.job.club_left)))
      for (const auto& [id, _] : w.regs)
        if (const World::RegWords* r = reg_of(w, id); r && r->kind == left->kind && !regulation_complete(w, id)) return std::nullopt;
  DivisionExchange out{above >= 0 ? above : league, has_below ? own->below : league, {}, {}};
  const auto places = [&](int reg, bool down) { const auto* row = t.kickoff.find(reg); return !row ? size_t(0) : std::min(size_t(std::max(down ? row->relegated : row->promoted, 0)), kPlaces); };
  const auto upper = reg_table(w, out.upper);
  for (size_t i = upper.size() - std::min(upper.size(), places(out.upper, true)); i < upper.size(); ++i) out.down.push_back(upper[i].team);
  for (const auto& row : reg_table(w, out.lower))
    if (out.up.size() < places(out.lower, false) && is_promoted(w, t, out.lower, row.team)) out.up.push_back(row.team);
  return out;
}

SeasonTurn season_turn(const World& w, const CompetitionTables& t, uint32_t club) {
  SeasonTurn out{division_exchange(w, t, club), season_years(w, t, club, date_from_day_number(day_number(w.date) + 1))};
  const int league = first_league_regulation(w, club);
  const World::RegWords* own = reg_of(w, league);
  if (!own) return out;
  out.outlook = league_outlook(w, t, league, club);
  if (out.outlook == Outlook::relegated && reserve_pair(w, club)) out.outlook = Outlook::none;
  if (out.outlook != Outlook::none) out.league = out.outlook == Outlook::promoted ? league_above(w, league) : own->below;
  return out;
}

}  // namespace pes::ml::view

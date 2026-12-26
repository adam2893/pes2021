#pragma once
// The award tables a capture does not hold, by the port's season_awards on the capture's own matches: every competition finished by `until`, each as on
// the day of its last match.
#include "ml/awards.h"
#include "ml/ml_day.h"

namespace pes::test {

inline void make_awards(pes::ml::World& w, const pes::ml::CompetitionTables& t, uint32_t until) {
  const uint32_t today = w.date;
  for (const auto& [reg, n] : w.regs) {
    if (!pes::ml::gives_awards(t, reg) || !pes::ml::regulation_complete(w, reg)) continue;
    uint32_t last = 0;  // none for the whole of a split season, whose matches belong to its parts
    for (const auto& m : w.matches) if (m.reg == reg && (last == 0 || pes::ml::date_before(last, m.date))) last = m.date;
    if (last != 0 && pes::ml::date_before(until, last)) continue;
    w.date = last != 0 ? last : until;
    w.awards[reg] = pes::ml::season_awards(w, t, reg);
  }
  w.date = today;
}

}  // namespace pes::test

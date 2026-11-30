#include "ml/contract_offer.h"

#include "ml/date.h"
#include "ml/regulation_queries.h"

namespace pes::ml {

std::optional<uint32_t> contract_offer_end(const World& w, const MlTables& t, uint32_t player, uint32_t buyer, uint32_t today,
                                           pes::competition::Xorshift128& rng) {
  // shortcut: no manager's club (a world without one) counts as the same answer, as the K9 pass did; the game always has one in ML
  const bool same = w.manager_club == 0xFFFFFFFFu || icc_eligible(w, t, w.manager_club) == icc_eligible(w, t, buyer);
  const auto it = w.event_first.find(same ? 5 : 8);
  if (it == w.event_first.end() || w.season_month < 1 || w.season_month > 12) return std::nullopt;
  const uint32_t ev = it->second;
  const int y0 = date_year(today) - (date_month(today) < w.season_month ? 1 : 0);  // Calendar_SeasonStartOf (0x141576360)'s year
  uint32_t d = make_date(y0, date_month(ev), date_day(ev));
  if (date_before(d, today)) d = make_date(y0 + 1, date_month(ev), date_day(ev));
  const int a = w.players[player].age & 0xFF;  // the record's age (dev.f[0x2D] mirrors it at creation but is not reset with a regen)
  const auto [lo, hi] = kContractYears[a > 0x17 ? (a > 0x1D ? 2 : 1) : 0];
  const int r = int(rng.below(uint32_t(uint8_t(hi - lo) + 1)));
  return make_date(date_year(d) + lo + r, date_month(d), date_day(d));
}

}  // namespace pes::ml

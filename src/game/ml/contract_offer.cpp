#include "ml/contract_offer.h"
#include "ml/calendar.h"

#include <algorithm>
#include <array>

#include "ml/date.h"
#include "ml/finance.h"
#include "ml/career_values.h"
#include "team/rating.h"
#include "ml/regulation_queries.h"

namespace pes::ml {

std::optional<uint32_t> season_event_date(const World& w, int event, uint32_t today) {
  const std::optional<uint32_t> ev = calendar_event_date(w, event);  // Date_FromMonthDay
  if (!ev || w.season_month < 1 || w.season_month > 12) return std::nullopt;
  const int y0 = date_year(today) - (date_month(today) < w.season_month ? 1 : 0);  // Calendar_SeasonStartOf (0x141576360)'s year
  return make_date(y0, date_month(*ev), date_day(*ev));
}

int32_t setup_player_wage(const World& w, const MlTables& t, uint32_t player, uint32_t buyer) {
  const Player& pl = w.players[player];
  WageInput in;
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[player].f.begin(), g.size(), g.begin());
  in.rating = pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF;  // code 0xD, condition 2
  in.f13c = pl.f13c;
  in.f30 = w.dev[player].f[0x30];
  in.f149 = pl.f149;
  if (const Team* tm = w.team_of(buyer)) {
    in.team_valid = true;
    const auto rb = w.club_rank_byte.find(tm->handle);
    in.rank_byte = rb == w.club_rank_byte.end() ? 0 : rb->second;
    in.tier = tm->tier;
  }
  return creation_wage(pl.stored_wage, in);
}

std::optional<uint32_t> contract_offer_end(const World& w, const MlTables& t, uint32_t player, uint32_t buyer, uint32_t today,
                                           pes::competition::Xorshift128& rng) {
  // shortcut: no manager's club (a world without one) counts as the same answer, as the K9 pass did; the game always has one in ML
  const bool same = w.manager_club == 0xFFFFFFFFu || icc_eligible(w, t, w.manager_club) == icc_eligible(w, t, buyer);
  const std::optional<uint32_t> anchor = season_event_date(w, same ? 5 : 8, today);
  if (!anchor) return std::nullopt;
  uint32_t d = *anchor;
  if (date_before(d, today)) d = make_date(date_year(d) + 1, date_month(d), date_day(d));
  const int a = w.players[player].age & 0xFF;  // the record's age (dev.f[0x2D] mirrors it at creation but is not reset with a regen)
  const auto [lo, hi] = kContractYears[a > 0x17 ? (a > 0x1D ? 2 : 1) : 0];
  const int r = int(rng.below(uint32_t(uint8_t(hi - lo) + 1)));
  return make_date(date_year(d) + lo + r, date_month(d), date_day(d));
}

}  // namespace pes::ml

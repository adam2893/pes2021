// Transfers and talk about them (process::InfoNewsTransfer 0x1412D9A60, 35 passes). Told: 103, a club has an eye on one of his best ten (0x1412C84C0).
#include <algorithm>
#include <array>

#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "scout/player_search.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

void sought_after(NewsPass& n) {
  constexpr int kBest = 10, kThisWindow = 2;   // the variant that speaks of the open window
  const World& w = n.w;
  const Team& own = *w.user_team();
  std::vector<const PendingEvent*> found;
  for (const uint32_t p : own.roster) {
    if (p >= w.players.size() || n.place_in_squad(own, p) > kBest) continue;
    const auto e = std::find_if(w.player_events.pending.begin(), w.player_events.pending.end(), [&](const PendingEvent& x) { return x.player == p; });
    if (e != w.player_events.pending.end() && !e->matured && date_before(n.last_stop, e->date) && !date_before(w.date, e->date)) found.push_back(&*e);
  }
  if (found.empty()) return;
  const PendingEvent& e = *found[n.rng.below(uint32_t(found.size()))];
  if (e.club0() == pes::competition::kInvalidTeamHandle) return;
  int variant = int(n.rng.below(4));
  if (variant == kThisWindow && !pes::scout::transfer_window_date(w.date)) variant = std::array{0, 1, 3}[n.rng.below(3)];
  const TextValue name{Kind::Player, squad_ref(w, e.player)}, us{Kind::Team, own.handle};
  NewsItem& i = variant ? n.tell(103, variant, {name}, {us, name, {Kind::Team, e.club0()}}) : n.tell(103, 0, {name}, {us, name});
  i.player = e.player;
  i.team = own.handle;
  i.other_team = e.club0();
}

}  // namespace

void news_transfers(NewsPass& n) { sought_after(n); }

}  // namespace pes::ml::detail

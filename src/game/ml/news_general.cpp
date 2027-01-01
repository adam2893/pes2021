// What happens in the manager's club (process::InfoNewsGeneral 0x1412B8AB0). Told: 87 to 89, the day the national teams have named their squads
// (0x1412B6510). Not told yet: 82 to 86 and 172 (rankings), 98 to 100, 212 and 213 (injuries), 125 and 126, 130, 131, 190 and 191 (the captain), 320 and 321.
#include <algorithm>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/national_squads.h"
#include "ml/news.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

const Team* nation_naming(const World& w, uint32_t player) {
  for (const Team& n : w.teams) if (n.national && std::find(n.roster.begin(), n.roster.end(), player) != n.roster.end()) return &n;
  return nullptr;
}

// The competition is told about, and one of his best three who was called up or, now and then, a young one who was not.
// shortcut: in some autumns the original passes over men with a mark of their record the career does not keep (+0x140 bits 27 to 29).
void squads_named(NewsPass& n) {
  constexpr int kNamed = 22, kFriendlies = 56, kBest = 3, kYoung = 25, kGood = 80;
  const World& w = n.w;
  const Team& own = *w.user_team();
  if (!calendar_has_event(w, kNamed, w.date)) return;
  if (const auto reg = call_up_competition(w, w.date); reg && *reg != kFriendlies) {
    NewsItem& i = n.tell(89, 0, {{Kind::Competition, uint64_t(*reg)}}, {{Kind::Competition, uint64_t(*reg)}});
    i.picture = NewsPicture::kCompetition;
    i.reg = *reg;
  }
  std::vector<uint32_t> called, left_out;
  for (const uint32_t p : own.roster) {
    if (p >= w.players.size() || n.place_in_squad(own, p) > kBest) continue;
    const auto country = [&](const Team& x) { return x.national && x.country == w.players[p].f144; };
    if (nation_naming(w, p)) called.push_back(p);
    else if (std::any_of(w.teams.begin(), w.teams.end(), country) && w.players[p].age <= kYoung && rating_of(w, p, n.t.development) >= kGood) left_out.push_back(p);
  }
  const auto one = [&](int story, const std::vector<uint32_t>& men) {
    const uint32_t p = men[n.rng.below(uint32_t(men.size()))];
    const auto variant = n.draw_variant(story);
    if (!variant) return;
    NewsItem& i = n.tell(story, *variant, {}, {{Kind::Player, squad_ref(w, p)}});
    i.player = p;
    i.team = own.handle;
    if (const Team* nation = story == 88 ? nation_naming(w, p) : nullptr) i.team = nation->handle, i.reg = kFriendlies;
  };
  if (!called.empty()) one(88, called);
  if (!left_out.empty() && n.rng.below(100) < 30) one(87, left_out);
}

}  // namespace

void news_general(NewsPass& n) { squads_named(n); }

}  // namespace pes::ml::detail

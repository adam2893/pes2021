// Transfers and talk about them (process::InfoNewsTransfer 0x1412D9A60), the part that looks beyond his own club. Told: 116 (another club's coach goes), 117,
// 118, 129, 179 and 183 (his own post), 122 and 124 (the transfer window), 192 and 244 (the deadline day), 297 to 301 and 341 (the moves of known players,
// World::transfer_news). Not told: 123, which waits for a deadline day with 15 hours: his has 12.
#include <algorithm>

#include "ml/calendar.h"
#include "ml/career_values.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/squad_meter.h"
#include "scout/day_calendar.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;
using Move = World::TransferNews;

constexpr int kWinterEnds = 8, kSummerEnds = 5, kWinterOpens = 6, kSummerOpens = 3;   // calendar events

TextValue named(uint32_t team) { return {Kind::Team, team}; }
bool valid(uint32_t team) { return team != pes::competition::kInvalidTeamHandle; }
bool on(const World& w, int summer, int winter, uint32_t date) { return calendar_has_event(w, summer, date) || calendar_has_event(w, winter, date); }
bool any(const World& w, uint32_t id) { return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id == id; }); }

NewsItem& about(NewsItem& i, uint32_t player, uint32_t team) {
  i.player = player;
  i.team = team;
  return i;
}

// 0x1412CD910, 0x1412CDBE0, 0x1412C6F80, 0x1412CD360.
void his_post(NewsPass& n) {
  const World& w = n.w;
  const TextValue coach{Kind::Coach, 0}, us = named(w.manager_club);
  if (any(w, msg::kManagerJoinedClub)) n.tell(117, 0, {coach}, {coach}).team = w.manager_club;
  for (const World::Message& m : w.messages)
    if (m.id == msg::kManagerJoinedNation) { n.tell(118, 0, {coach}, {coach, named(m.team), coach}).team = m.team; break; }
  if (w.date == w.season_start) n.tell(129, 0, {coach}, {us, coach}).team = w.manager_club;
  if (any(w, msg::kDismissed)) {
    NewsItem& i = n.tell(183, 0, {us, coach}, {us, coach});
    i.quote.values = {us};
    i.team = w.manager_club;
  }
  else if (w.job.dismissed) n.tell(179, 0, {}, {us, coach}).team = w.manager_club;
}

// 0x1412C72A0: of the coaches who have left, the one of the best placed club who has found another one.
void coach_goes(NewsPass& n) {
  const World& w = n.w;
  std::vector<const World::Message*> left;
  for (const World::Message& m : w.messages) if (m.id == msg::kCoachChanged && valid(m.team)) left.push_back(&m);
  const auto place = [&](const World::Message* m) { const int r = view::club_rank(w, m->team); return r > 0 ? r : int(w.teams.size()) + 1; };
  std::stable_sort(left.begin(), left.end(), [&](const auto* a, const auto* b) { return place(a) < place(b); });
  for (const World::Message* m : left) {
    if (m->w20 == w.user_team()->coach) continue;
    const auto now = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& t) { return !t.national && t.coach == m->w20; });
    if (now == w.teams.end() || now->handle == m->team) continue;
    const TextValue coach{Kind::Coach, m->w24};
    n.tell(116, 0, {coach}, {named(m->team), coach, named(now->handle)}).team = m->team;
    return;
  }
}

// 0x1412D69D0 and 0x1412D83B0.
void window_days(NewsPass& n) {
  constexpr int kStar = 6;
  const World& w = n.w;
  if (on(w, kSummerOpens, kWinterOpens, w.date)) n.tell(122, 0, {}, {}).team = w.manager_club;
  if (any(w, msg::kWindowLastDay)) n.tell(124, 0, {}, {}).team = w.manager_club;
  if (!on(w, kSummerEnds, kWinterEnds, w.date)) return;
  std::optional<uint32_t> best;
  for (const Note& x : notes_of(w, {msg::kBigTransfer}))
    if (valid(w.players[x.player].team0) && valid(w.players[x.player].loan_owner) && (!best || w.dev[x.player].f[0x30] > w.dev[*best].f[0x30])) best = x.player;
  if (!best || w.dev[*best].f[0x30] < kStar) return;
  const TextValue name = name_of(w, *best), to = named(w.players[*best].team0), from = named(w.players[*best].loan_owner);
  const int story = w.dev[*best].f[0x30] > kStar ? 244 : 192;
  const auto variant = n.draw_variant(story);
  if (!variant) return;
  NewsItem& i = story == 244 ? n.tell(244, *variant, {}, {name, to, name})
      : *variant >= 4        ? n.tell(192, *variant, {}, {to, from, name, name})
      : *variant >= 1        ? n.tell(192, *variant, {to, name}, {from, name, to, name})
                             : n.tell(192, 0, {to, name}, {to, from, name, name});
  about(i, *best, w.players[*best].team0);
}

// The days of a transfer window and the 30 after it, counted in the year of today; nothing outside.
std::optional<uint32_t> window_start(const World& w) {
  constexpr int kAfter = 30;
  std::vector<std::string> issues;
  const bool winter = pes::scout::DayCalendar(w, false, issues).started(kWinterOpens, w.date);
  const auto opens = calendar_event_date(w, winter ? kWinterOpens : kSummerOpens), ends = calendar_event_date(w, winter ? kWinterEnds : kSummerEnds);
  if (!opens || !ends) return std::nullopt;
  const auto this_year = [&](uint32_t d) { return make_date(date_year(w.date), date_month(d), date_day(d)); };
  const uint32_t from = this_year(*opens);
  if (date_before(w.date, from) || day_number(w.date) > day_number(this_year(*ends)) + kAfter) return std::nullopt;
  return from;
}

struct Market {
  NewsPass& n;
  const World& w;

  // The better known player first, of two alike the better one.
  const Move* top(const std::vector<const Move*>& v) const {
    const auto value = [&](const Move* m) { return std::pair(std::min(int(w.dev[m->player].f[0x30]), 7), rating_of(w, m->player, n.t.development)); };
    const auto at = std::max_element(v.begin(), v.end(), [&](const Move* a, const Move* b) { return value(a) < value(b); });
    return at == v.end() ? nullptr : *at;
  }

  // 0x1412D6EC0: the biggest move, the stop after the deadline day.
  void biggest() {
    constexpr int kStar = 6;
    if (w.deadline_hours != 0 || is_invalid_date(n.last_stop) || n.last_stop == w.date || !on(w, kSummerEnds, kWinterEnds, n.last_stop)) return;
    std::vector<const Move*> v;
    for (const Move& m : w.transfer_news) if (valid(m.from) && valid(m.to) && w.dev[m.player].f[0x30] >= kStar) v.push_back(&m);
    if (const Move* m = top(v)) if (const auto variant = n.draw_variant(297))
      about(n.tell(297, *variant, {}, {name_of(w, m->player), named(m->from), named(m->to)}), m->player, m->to);
  }

  // 0x1412D7500: the league's top move of this window, each once.
  void top_of_league() {
    const auto from = window_start(w);
    if (!from) return;
    const int league = first_league_regulation(w, w.manager_club);
    const auto there = [&](uint32_t team) { return valid(team) && lists_team(w, league, team); };
    const auto told = [&](uint32_t p) { return w.date != *from && std::find(w.news_moves.begin(), w.news_moves.end(), p) != w.news_moves.end(); };
    std::vector<const Move*> v;
    for (const Move& m : w.transfer_news)
      if (!m.loan && !date_before(m.date, *from) && valid(m.from) && (there(m.from) || there(m.to)) && m.fee != 0 && !told(m.player) && w.players[m.player].team0 == m.to) v.push_back(&m);
    if (const Move* m = top(v)) if (const auto variant = n.draw_variant(kTopMove)) {
      const TextValue name{Kind::Competition, uint64_t(league)};
      NewsItem& i = n.tell(kTopMove, *variant, {name}, {name, named(m->to), name_of(w, m->player), named(m->from), {Kind::Money, uint64_t(m->fee)}});
      about(i, m->player, m->to);
    }
  }

  // 0x1412C9E80 (one who has cost much more than all the others are worth and was poor in his first match) and 0x1412CAA70 (two who have played three).
  void newcomers() {
    constexpr int kGoodMark = 60;       // 6.0
    constexpr float kMuchMore = 1.15f;
    const Team& own = *w.user_team();
    const auto from = window_start(w);
    if (!from) return;
    std::vector<uint32_t> bought;
    int32_t dearest = 0;
    for (const uint32_t p : own.roster) {
      if (p >= w.players.size()) continue;
      const Player& x = w.players[p];
      const bool is_new = !date_before(x.joined, *from) && date_before(w.season_start, x.joined) && !is_invalid_date(x.joined);
      if (!is_new) dearest = std::max(dearest, record_value(w, n.t.development.rating, p));
      else if (x.loan_owner != own.handle) bought.push_back(p);
    }
    // One without a line of his own is taken for the first of the table, as in the original.
    const auto use = [&](uint32_t p) -> const World::SquadUse* {
      const auto at = std::ranges::find(w.squad_use, p, &World::SquadUse::player);
      return at != w.squad_use.end() ? &*at : w.squad_use.empty() ? nullptr : &w.squad_use.front();
    };
    for (const uint32_t p : bought) {
      if (!valid(w.players[p].loan_owner)) continue;
      const auto m = std::ranges::find(w.transfer_news, p, &Move::player);
      const World::SquadUse* u = use(p);
      if (m == w.transfer_news.end() || float(m->fee) < float(dearest) * kMuchMore || !u || u->rated[0] != 1) continue;
      const auto last = his_last_match(w);
      if (!last) break;
      for (const auto& side : last->m.result) for (const auto& e : side)
        if (e.ref == record_ref(w, p) && e.rating < kGoodMark) if (const auto variant = n.draw_variant(299))
          about(n.tell(299, *variant, {name_of(w, p)}, {named(m->from), named(m->to), {Kind::Money, uint64_t(m->fee)}, name_of(w, p)}), p, w.players[p].team0);
      break;
    }
    std::optional<uint32_t> poor, good;
    for (const uint32_t p : bought)
      if (const World::SquadUse* u = use(p); u && u->rated[0] == 3) (u->marks[0] >= 3 * kGoodMark ? good : poor) = p;
    const TextValue us = named(own.handle);
    if (poor) if (const auto variant = n.draw_variant(300)) about(n.tell(300, *variant, {name_of(w, *poor)}, {us, name_of(w, *poor)}), *poor, own.handle);
    if (good) if (const auto variant = n.draw_variant(301)) about(n.tell(301, *variant, {name_of(w, *good)}, {name_of(w, *good), us}), *good, own.handle);
  }

  // 0x1412D5800: a club's icon has gone since the last stop; one of his own club's first.
  void icon_goes() {
    if (is_invalid_date(n.last_stop)) return;
    std::vector<const Move*> v;
    for (const Move& m : w.transfer_news)
      if (!m.loan && date_before(n.last_stop, m.date) && valid(m.from) && is_club_icon(n.t.development, m.from, w.players[m.player].id30)) v.push_back(&m);
    const auto his = [&](const Move* m) { return m->from == w.manager_club || m->to == w.manager_club; };
    if (std::any_of(v.begin(), v.end(), his)) std::erase_if(v, [&](const Move* m) { return !his(m); });
    const Move* m = top(v);
    if (!m) return;
    if (const auto variant = n.draw_variant(341)) {
      NewsItem& i = n.tell(341, *variant, {named(m->from), name_of(w, m->player)}, {named(m->from), name_of(w, m->player), named(m->to)});
      i.quote.values = {named(m->from), named(m->to)};
      about(i, m->player, m->to);
    }
  }
};

}  // namespace

void news_market(NewsPass& n) {
  window_days(n);
  Market m{n, n.w};
  m.biggest();
  m.top_of_league();
  m.newcomers();
  m.icon_goes();
  his_post(n);
  coach_goes(n);
}

}  // namespace pes::ml::detail

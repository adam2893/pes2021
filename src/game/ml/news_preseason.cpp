// The stories about the pre-season tournament (0x14127F970, a pass of process::InfoNewsAfterMatch). After his last match of its three rounds: the man out of
// form 259 and the coach in danger 260; otherwise about the latest round played without him since the last stop: the teenager 256, the scorer 257, the man in form 258.
#include <algorithm>

#include "competition/club_ranking.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/standings_world.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;
constexpr int kTournament = 32;  // the kind of competition
constexpr int kLastRound = 2;
constexpr uint32_t kNobody = pes::competition::kInvalidTeamHandle;

bool is_tournament(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  return r && r->period() == kTournament;
}
bool is_over(const Match& m) { return m.played || m.recorded; }

// His mark x 10 over the matches of the competition he has one for, 0 without any (0x14158A380).
int average_mark(const World& w, int reg, uint32_t player) {
  int sum = 0, matches = 0;
  for (const Match& m : w.matches) {
    if (m.reg != reg) continue;
    for (const auto& side : m.result) {
      const auto e = std::find_if(side.begin(), side.end(), [&](const Match::ResultEntry& x) { return view::player_of(x.ref) == player; });
      if (e == side.end()) continue;
      if (e->rating != 0) sum += e->rating, ++matches;
      break;
    }
  }
  return matches ? int(float(sum) / float(matches) + 0.5f) : 0;
}

struct Man {
  uint32_t player = 0, team = kNobody, opponent = kNobody;
  int goals = 0, mark = 0, rating = 0;
  bool his = false;  // of the team he manages
};
// Everybody named for the competition's matches of this round.
std::vector<Man> men_of(const NewsPass& n, int reg, int round) {
  std::vector<Man> out;
  for (const Match& m : n.w.matches) {
    if (m.reg != reg || m.round != round) continue;
    for (size_t side = 0; side < 2; ++side) {
      const uint32_t team = side == 0 ? m.home : m.away;
      for (const Match::ResultEntry& e : m.result[side])
        if (const auto p = view::player_of(e.ref); p && *p < n.w.players.size())
          out.push_back({*p, team, side == 0 ? m.away : m.home, e.goals, average_mark(n.w, reg, *p), rating_of(n.w, *p, n.t.development),
                         team == n.w.manager_club || team == n.w.national_job});
    }
  }
  return out;
}

void after_his(NewsPass& n, const HisMatch& last) {
  const World& w = n.w;
  const int reg = last.m.reg;
  const TextValue competition{Kind::Competition, uint64_t(reg)}, coach{Kind::Coach, 0};
  const Team* team = w.team_of(last.own);
  if (!team) return;
  const auto about = [&](NewsItem& i) { i.team = last.own; i.reg = reg; };
  // The five weakest of his squad, the weakest first: the first with a mark below 5.5.
  constexpr size_t kLooksAt = 5;
  constexpr int kPoor = 54;
  std::vector<Man> squad;
  for (const uint32_t p : team->roster)
    if (w.dev[p].f[0] != 0) squad.push_back({.player = p, .mark = average_mark(w, reg, p), .rating = rating_of(w, p, n.t.development)});
  pes::competition::msvc_sort(squad, [](const Man& a, const Man& b) { return a.rating == b.rating ? a.mark < b.mark : a.rating > b.rating; });
  const auto end = squad.rbegin() + ptrdiff_t(std::min(kLooksAt, squad.size()));
  const auto poor = std::find_if(squad.rbegin(), end, [](const Man& x) { return x.mark >= 1 && x.mark <= kPoor; });
  if (poor != end)
    if (const auto variant = n.draw_variant(259)) {
      const TextValue name = name_of(w, poor->player);
      NewsItem& i = n.tell(259, *variant, {name}, {name, competition});
      about(i);
      i.player = poor->player;
    }
  constexpr int kEnoughPoints = 3;
  for (const auto& row : reg_table(w, reg))
    if (row.team == last.own && row.points < kEnoughPoints)
      if (const auto variant = n.draw_variant(260)) about(n.tell(260, *variant, {coach, competition}, {competition, coach}));
}

void after_others(NewsPass& n, int reg, int round) {
  const World& w = n.w;
  const auto tell = [&](int story, const Man& x, TextValue first) {
    const auto variant = n.draw_variant(story);
    if (!variant) return;
    const TextValue name = name_of(w, x.player);
    NewsItem& i = n.tell(story, *variant, {name}, {first, name});
    i.player = x.player;
    i.team = x.team;
    i.reg = reg;
  };
  std::vector<Man> now = men_of(n, reg, round);
  if (round == 0) {
    constexpr int kTeenager = 19;
    std::erase_if(now, [&](const Man& x) { return x.goals == 0 || w.players[x.player].age > kTeenager; });
    pes::competition::msvc_sort(now, [](const Man& a, const Man& b) { return a.goals == b.goals ? !a.his || a.rating < b.rating : a.goals < b.goals; });
    if (!now.empty()) tell(256, now.back(), TextValue{Kind::Team, now.back().opponent});
    return;
  }
  // Those of the first round who are there again.
  std::vector<Man> scorers, others;
  for (const Man& before : men_of(n, reg, 0))
    for (const Man& x : now) if (x.player == before.player) (x.goals != 0 && before.goals != 0 ? scorers : others).push_back(x);
  pes::competition::msvc_sort(scorers, [](const Man& a, const Man& b) { return a.his != b.his ? !a.his : a.rating < b.rating; });
  pes::competition::msvc_sort(others, [](const Man& a, const Man& b) { return a.mark == b.mark ? a.rating < b.rating : a.mark < b.mark; });
  if (!scorers.empty()) tell(257, scorers.back(), TextValue{Kind::Team, scorers.back().team});
  if (!others.empty()) tell(258, others.back(), TextValue{Kind::Competition, uint64_t(reg)});
}

}  // namespace

void news_preseason(NewsPass& n) {
  const World& w = n.w;
  if (!has_date(n.last_stop)) return;
  if (const auto last = his_last_match(w); last && is_tournament(w, last->m.reg) && last->m.round == kLastRound && !date_before(last->m.date, n.last_stop))
    return after_his(n, *last);
  // The latest day with a match since the last stop, yesterday at the latest; its first match of these rounds decides.
  const auto since = [&](const Match& m) { return date_before(m.date, w.date) && !date_before(m.date, n.last_stop); };
  std::vector<const Match*> played;
  for (const Match& m : w.matches) if (since(m) && is_over(m)) played.push_back(&m);
  std::stable_sort(played.begin(), played.end(), [](const Match* a, const Match* b) { return date_before(b->date, a->date); });
  for (const Match* m : played) {
    if (!is_tournament(w, m->reg) || m->round == kLastRound) return;
    if (m->round == 0 || m->round == 1) return after_others(n, m->reg, m->round);
  }
}

}  // namespace pes::ml::detail

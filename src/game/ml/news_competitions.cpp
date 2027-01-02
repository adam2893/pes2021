// The stories of competitions (process::InfoNewsCompe 0x1412AFE50), first half; the second is news_titles.cpp. Told: 0 to 8, 180, 181, 188 and 189 (a competition begins, 0x14129E300), 78 to 81, 295
// and 296 (draws and the group of death, 0x1412AA680), 302 and 303 (a group stage, 0x14129D450), 322 to 333 (half of the league is over, 0x1412AD730).
#include <algorithm>
#include <cstdlib>
#include <tuple>

#include "competition/continental_draw.h"
#include "ml/calendar.h"
#include "ml/career_values.h"
#include "ml/career_view.h"
#include "ml/ml_day_internal.h"
#include "ml/money_view.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;

TextValue named(uint32_t team) { return {Kind::Team, team}; }
TextValue competition(int reg) { return {Kind::Competition, uint64_t(reg)}; }

std::vector<uint32_t> teams_of(const World& w, int reg) {
  const auto l = w.reg_teams.find(reg);
  return l == w.reg_teams.end() ? std::vector<uint32_t>{} : l->second;
}
std::vector<uint32_t> by_rank(const World& w, int reg) {
  std::vector<uint32_t> l = teams_of(w, reg);
  pes::competition::sort_by_club_rank(l, [&](uint32_t h) { const int r = view::club_rank(w, h); return r == 0 ? 0xFFFFFFFFu : uint32_t(r); });
  return l;
}
std::vector<const Match*> matches_on(const World& w, uint32_t date) {
  const auto days = matches_by_day(w);
  const size_t row = size_t(calendar_row(date));
  return row < days.size() ? days[row] : std::vector<const Match*>{};
}

// The draws of the two continental cups, and how even the groups of the champions are.
void draws(NewsPass& n) {
  const World& w = n.w;
  struct Draw { int event, reg, story; };
  constexpr int kGroupsDrawn = 33, kGroupStage = 3, kAsianGroupsDrawn = 61, kAsianGroupStage = 9;
  static constexpr Draw kDraws[] = {{kGroupsDrawn, 4, 78}, {34, 4, 79}, {35, 6, 79}, {36, 4, 80}, {37, 6, 80}, {38, 4, 81}, {39, 6, 81}, {40, 16, 80}};
  for (const Draw& d : kDraws) {
    if (!calendar_has_event(w, d.event, w.date) || !lists_team(w, d.event == kGroupsDrawn ? kGroupStage : d.reg, w.manager_club)) continue;
    n.tell(d.story, 0, {}, {competition(d.reg)}).reg = d.reg;
  }

  if (!has_date(n.last_stop)) return;
  bool europe = false, asia = false;
  for (int day = day_number(w.date); day >= day_number(n.last_stop) && !(europe && asia); --day) {
    europe |= calendar_has_event(w, kGroupsDrawn, date_from_day_number(day));
    asia |= calendar_has_event(w, kAsianGroupsDrawn, date_from_day_number(day));
  }
  for (const int stage : {europe ? kGroupStage : -1, asia ? kAsianGroupStage : -1}) {
    if (stage < 0) continue;
    struct Group { int reg; bool of_death; int apart; };   // how far its teams' ratings lie apart
    std::optional<Group> best;
    for (const int reg : regulation_children(w, stage)) {
      constexpr int kTopTen = 9, kTopThirty = 8;   // the strength of a place in the clubs' ranking
      int top = 0, next = 0, apart = 0;
      const std::vector<uint32_t> teams = teams_of(w, reg);
      for (const uint32_t a : teams) {
        const int strength = club_rank_byte(uint32_t(view::club_rank(w, a)));
        top += strength >= kTopTen;
        next += strength == kTopThirty;
        for (const uint32_t b : teams)
          if (const Team *x = w.team_of(a), *y = w.team_of(b); x && y && x != y) apart += std::abs(team_rating_value(w, n.t.development, *x) - team_rating_value(w, n.t.development, *y));
      }
      const Group g{reg, top > 2 || (top == 2 && next >= 1), apart};
      if (!best || std::tuple(!g.of_death, g.apart) < std::tuple(!best->of_death, best->apart)) best = g;
    }
    if (!best) continue;
    const TextValue group{Kind::Group, uint64_t(best->reg)}, whole = competition(stage);
    if (!best->of_death) {
      if (const auto variant = n.draw_variant(296)) n.tell(296, *variant, {whole}, {whole, group}).reg = best->reg;
      return;
    }
    std::optional<uint32_t> star;
    uint32_t his_team = kNoTeam;
    int rating = 0;
    for (const uint32_t h : teams_of(w, best->reg))
      if (const Team* t = w.team_of(h)) for (const uint32_t p : t->roster) {
        if (p >= w.players.size()) continue;
        if (const int r = rating_of(w, p, n.t.development); !star || r >= rating) star = p, his_team = h, rating = r;
      }
    if (!star) continue;
    if (const auto variant = n.draw_variant(295)) {
      NewsItem& i = n.tell(295, *variant, {whole, name_of(w, *star)}, {group, name_of(w, *star)});
      i.reg = best->reg;
      i.team = his_team;
      i.player = *star;
    }
    return;
  }
}

// His first match of a competition is today.
void begins(NewsPass& n) {
  const World& w = n.w;
  constexpr int kQualifying = 2, kPlayoffs = 8, kClubWorldCup = 1, kClubWorldCupSemi = 46;
  const Match* today = nullptr;
  for (const Match& m : w.matches)
    if (m.date == w.date && !m.played && !m.recorded && (m.home == w.manager_club || m.away == w.manager_club || m.home == w.national_job || m.away == w.national_job)) { today = &m; break; }
  if (!today || regulation_parent_or_self(w, today->reg) == kQualifying) return;
  if (today->round != 0 && today->round != kClubWorldCupSemi && filed_rounds(w, today->reg) != 1) return;
  if (const int before = previous_stage(w, today->reg); before >= 0) {
    const int whole = regulation_parent_or_self(w, before);
    // Who came through the play-offs has been told already.
    if (whole != kQualifying && (whole != kPlayoffs || w.manager_club == kNoTeam || lists_team(w, kPlayoffs, w.manager_club))) return;
  }
  const uint32_t own = today->home == w.manager_club || today->home == w.national_job ? today->home : today->away, opponent = today->home == own ? today->away : today->home;
  const TextValue name = competition(today->reg);
  const bool speaks = date_year(w.date) & 1;
  const auto plain = [&](int story) { n.tell(story, 0, {name}, {name}).reg = today->reg; };
  const auto of_league = [&](int story, int with_coach) {
    if (speaks) n.tell(with_coach, 0, {}, {name, named(own), {Kind::Coach, 0}}).reg = today->reg;
    else plain(story);
  };
  using enum CompetitionClass;
  switch (competition_class(w, today->reg)) {
    case league: case opening: case closing: of_league(0, 188); break;
    case second_division: of_league(1, 189); break;
    case cup: plain(2); break;
    case super_cup: plain(3); break;
    case promotion: plain(4); break;
    case continental_cup: plain(5); break;
    case continental_super_cup: plain(6); break;
    case nations_cup: plain(7); break;
    case nations_qualifiers: plain(8); break;
    case champions_cup: {
      constexpr uint32_t kNorthAmerica = 6684972, kSouthAmerica = 6684825, kAsia = 6684944;
      n.tell(180, 0, {name}, {{Kind::Text, today->reg == 106 ? kSouthAmerica : today->reg == 107 ? kAsia : kNorthAmerica}}).reg = today->reg;
      break;
    }
    case world_selection: {
      const auto pick = [&](uint32_t team) { const auto p = n.speaker(team, 3); return p ? p : n.best_man(team); };
      const auto man = pick(own), other = pick(opponent);
      if (!man || !other) break;
      NewsItem& i = n.tell(181, 0, {name}, {reg_of(w, kClubWorldCup) ? competition(kClubWorldCup) : TextValue{}});
      i.reg = today->reg;
      i.team = own, i.other_team = opponent, i.player = *man, i.other_player = *other;
      constexpr int kHomeFirst = 14;
      if (i.picture == kHomeFirst && today->home != own) std::swap(i.team, i.other_team), std::swap(i.player, i.other_player);
      break;
    }
    default: break;
  }
}

// The last day his league played was the last one of its first half.
void half_of_league(NewsPass& n) {
  const World& w = n.w;
  constexpr int kWhole = 1, kHalves = 6, kDivided = 11, kOpening = 7, kBeforeSplit = 12, kOwnMatch = 1;
  int league = first_league_regulation(w, w.manager_club);
  const World::RegWords* r = reg_of(w, league);
  if (!r || !has_date(n.last_stop)) return;
  int period = period_of(*r);
  if (period == kHalves || period == kDivided) {
    const int first = period == kHalves ? kOpening : kBeforeSplit;
    const auto part = std::find_if(w.regs.begin(), w.regs.end(), [&](const auto& x) { const auto* o = reg_of(w, x.first); return o && o->kind == r->kind && period_of(*o) == first; });
    if (part == w.regs.end()) return;
    league = part->first;
    period = first;
  } else if (period != kWhole) return;
  const int rounds = filed_rounds(w, league);
  if (rounds == 0) return;
  const int last = period == kWhole ? (rounds + 1) / 2 - 1 : rounds - 1;

  if (calendar_has_event(w, kOwnMatch, w.date)) return;
  const Match* latest = nullptr;
  for (int day = day_number(w.date); !latest; ) {
    if (day < day_number(n.last_stop)) return;
    const uint32_t date = date_from_day_number(--day);
    const auto played = matches_on(w, date);
    const auto m = std::find_if(played.begin(), played.end(), [&](const Match* x) { return x->reg == league; });
    if (m != played.end()) latest = *m;
    else if (calendar_has_event(w, kOwnMatch, date)) return;
  }
  if (latest->round != last) return;

  const std::vector<uint32_t> ranked = by_rank(w, league);
  const int rank = 1 + int(std::find(ranked.begin(), ranked.end(), w.manager_club) - ranked.begin());
  const view::TableView table = view::table_view(w, league);
  const auto row = std::find_if(table.rows.begin(), table.rows.end(), [&](const auto& x) { return x.team == w.manager_club; });
  if (row == table.rows.end()) return;
  const auto at = [&](int place) { const auto x = std::find_if(table.rows.begin(), table.rows.end(), [&](const auto& y) { return y.place == place; }); return x == table.rows.end() ? kNoTeam : x->team; };
  const int place = row->place;
  const auto man = n.best_man(w.manager_club);
  const TextValue us = named(w.manager_club), name = competition(league), leader = named(at(1)), second = named(at(2)), coach{Kind::Coach, 0};
  const TextValue spot{Kind::Text, view::place_text(w, n.t, league, competition_place(w, league, w.manager_club))};
  const auto tell = [&](int story, std::vector<TextValue> title, std::vector<TextValue> body, uint32_t other = kNoTeam) {
    const auto variant = n.draw_variant(story);
    if (!variant) return;
    NewsItem& i = n.tell(story, *variant, std::move(title), std::move(body));
    i.reg = league;
    i.team = w.manager_club;
    i.other_team = other;
    if (man) i.player = *man;
  };
  const TextValue star = man ? name_of(w, *man) : TextValue{};
  constexpr int kFavourites = 4;
  if (period == kWhole) {
    if (place == 1) {
      if (rank <= kFavourites) tell(322, {name, us}, {us, second}, at(2));
      else if (rank <= 2 * kFavourites) tell(323, {us}, {name, us, second}, at(2));
      else tell(324, {us}, {us, name});
    } else if (place >= 2 && place <= 4 && rank == 1) tell(325, {us, leader}, {us, spot, leader}, at(1));
    else if (place >= 2 && place <= 4 && rank <= 4) tell(326, {star}, {us, spot, star});
    else if (rank > kFavourites) {
      if (place < rank) tell(327, {us, star}, {us, spot, star});
      else if (place <= rank + 3) tell(328, {leader, second}, {name, leader, second, us, spot});
      else tell(329, {us, spot}, {name, us, spot});
    }
    return;
  }
  if (at(1) == w.manager_club) {
    if (rank <= kFavourites) tell(330, {us, name}, {name, us});
    else tell(331, {us, name}, {name, coach, us});
    return;
  }
  const int next = second_stage(w, league);
  const bool well = next == 0xFFFF ? place >= 2 && place <= 4 : lists_team(w, next, w.manager_club);
  if (rank <= kFavourites && well) tell(332, {name, us}, {name, us, spot});
  else if (rank > place) tell(333, {us}, {name, us, spot});
}

// A day of a continental group stage: the best match of the first round, and the favourite who may win all of the first three.
void group_stage_day(NewsPass& n) {
  const World& w = n.w;
  const auto stage = [&]() -> int { for (const int s : {3, 5, 9, 15}) if (lists_team(w, s, w.manager_club)) return s; return -1; }();
  if (stage < 0) return;
  const std::vector<const Match*> today = matches_on(w, w.date);
  constexpr int kFirst = 0, kThird = 2;
  const auto m = std::find_if(today.begin(), today.end(), [&](const Match* x) { return regulation_parent_or_self(w, x->reg) == stage && (x->round == kFirst || x->round == kThird); });
  if (m == today.end()) return;
  const TextValue name = competition(stage);
  const auto tell = [&](int story, uint32_t a, uint32_t b) {
    const auto variant = n.draw_variant(story);
    if (!variant || a == kNoTeam || b == kNoTeam) return;
    NewsItem& i = n.tell(story, *variant, {name}, {named(a), named(b)});
    i.reg = stage;
    i.team = a;
    i.other_team = b;
  };
  uint32_t team = kNoTeam, opponent = kNoTeam;
  if ((*m)->round == kFirst) {
    constexpr int kEven = 3;
    std::vector<uint32_t> best = by_rank(w, stage);
    best.resize(std::min(best.size(), size_t(3)));
    const auto one_of_them = [&](uint32_t h) { return std::find(best.begin(), best.end(), h) != best.end(); };
    int closest = kEven + 1;
    for (const int group : regulation_children(w, stage))
      for (const Match* x : today) {
        if (x->reg != group || (!one_of_them(x->home) && !one_of_them(x->away))) continue;
        const Team *a = w.team_of(x->home), *b = w.team_of(x->away);
        if (!a || !b) continue;
        if (const int apart = std::abs(team_rating_value(w, n.t.development, *a) - team_rating_value(w, n.t.development, *b)); apart < closest) closest = apart, team = x->home, opponent = x->away;
      }
    tell(302, team, opponent);
    return;
  }
  constexpr int kTwoWins = 6;
  int strongest = 0;
  for (const int group : regulation_children(w, stage)) {
    std::tuple<int, int> first{-1, 0};
    uint32_t leader = kNoTeam;
    const view::TableView table = view::table_view(w, group);
    for (const uint32_t h : teams_of(w, group)) {
      const auto row = std::find_if(table.rows.begin(), table.rows.end(), [&](const auto& x) { return x.team == h; });
      const std::tuple<int, int> one{row == table.rows.end() ? 0 : row->points, club_rank_byte(uint32_t(view::club_rank(w, h)))};
      if (one >= first) first = one, leader = h;
    }
    if (std::get<0>(first) < kTwoWins || std::get<1>(first) <= strongest) continue;
    strongest = std::get<1>(first);
    team = leader;
    // When its group does not play today the opponent of the group before stays, as in the original.
    for (const Match* x : today) if (x->reg == group && (x->home == team || x->away == team)) opponent = x->home == team ? x->away : x->home;
  }
  tell(303, team, opponent);
}

}  // namespace

void news_competitions(NewsPass& n) {
  draws(n);
  begins(n);
  half_of_league(n);
  group_stage_day(n);
}

}  // namespace pes::ml::detail

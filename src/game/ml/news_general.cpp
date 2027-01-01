// What happens in the manager's club (process::InfoNewsGeneral 0x1412B8AB0). Told: 82 to 85 and 172 (the club ranking, 0x1412B7EF0), 86 (the national one,
// 0x1412B84C0), 87 to 89 (the national squads are named, 0x1412B6510), 94 to 97 (players of the year, 0x1412B2670), 98, 99, 212 and 213 (injuries,
// 0x1412B5B60), 100 (back from one, 0x1412B5640), 125 and 126 (his men speak, 0x1412B4660), 130 (a derby comes after today's match, 0x1412B5010), 320 and 321
// (the nominees of the World's player of the year, 0x1412B3150). Not told yet: 131 (a newcomer's first matches, 0x1412B7110):
// it goes by how well he knows the club's tactics, which the career does not hold (docs/s1b-obligations.md, UI-P26). 190 and 191 belong to Become a Legend.
#include <algorithm>
#include <array>
#include <map>
#include <utility>

#include "competition/derby.h"
#include "ml/award_view.h"
#include "ml/awards.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/national_squads.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"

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
    NewsItem& i = n.tell(story, *variant, {}, {name_of(w, p)});
    i.player = p;
    i.team = own.handle;
    if (const Team* nation = story == 88 ? nation_naming(w, p) : nullptr) i.team = nation->handle, i.reg = kFriendlies;
  };
  if (!called.empty()) one(88, called);
  if (!left_out.empty() && n.rng.below(100) < 30) one(87, left_out);
}

const World::Message* message_of(const World& w, uint32_t id) {
  const auto m = std::find_if(w.messages.begin(), w.messages.end(), [&](const World::Message& x) { return x.id == id; });
  return m == w.messages.end() ? nullptr : &*m;
}

void rankings(NewsPass& n) {
  const World& w = n.w;
  const TextValue us{Kind::Team, w.manager_club};
  if (message_of(w, msg::kClubRanking)) {
    const auto at = std::find(w.club_ranking.begin(), w.club_ranking.end(), w.manager_club);
    const int now = at == w.club_ranking.end() ? 0 : int(at - w.club_ranking.begin()) + 1, before = w.user_club_old_rank;
    const int story = now == 1 ? (before == 1 ? 85 : 84) : now == before ? 172 : now < before ? 82 : 83;
    std::vector<TextValue> title, body{us};
    if (story == 85) title = {us};
    if (story == 84 && w.club_ranking.size() > 1) body.push_back({Kind::Team, w.club_ranking[1]});
    if (story == 82) body.push_back({Kind::Number, uint64_t(now)});
    n.tell(story, 0, std::move(title), std::move(body)).team = w.manager_club;
  }
  if (message_of(w, msg::kReviewDone)) {
    const auto first = std::find_if(w.nation_ranking.begin(), w.nation_ranking.end(), [](const auto& r) { return r.second == 1; });
    if (first != w.nation_ranking.end()) n.tell(86, 0, {}, {{Kind::Team, first->first}}).team = first->first;
  }
}

// The player the day's messages of these kinds speak of: the first one, or the last one of class 6 or more.
const World::Message* most_wanted(const World& w, uint32_t from, uint32_t to) {
  constexpr int kStar = 6;
  const World::Message* out = nullptr;
  for (const World::Message& m : w.messages) {
    const uint32_t p = uint32_t(m.a & 0xFFFF);
    if (m.id < from || m.id > to || m.a >> 32 == 0 || p >= w.players.size()) continue;
    if (!out || player_class(w, p) >= kStar) out = &m;
  }
  return out;
}

bool has_message(const World& w, uint64_t player, uint32_t from, uint32_t to) {
  return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id >= from && m.id <= to && m.a == player; });
}

void injuries(NewsPass& n) {
  const World& w = n.w;
  // What an injury is called (0x140EA66B0, its table at 0x1427D3770).
  static constexpr std::array<std::pair<int, uint32_t>, 7> kNames{{{2, 1639038}, {4, 1639039}, {6, 1639103}, {5, 1639041}, {7, 1639042}, {8, 1639104}, {9, 1639105}}};
  const World::Message* m = most_wanted(w, msg::kInjuryMatch, msg::kInjuryUser);
  if (!m || has_message(w, m->a, msg::kInjuryHealed, msg::kInjuryHealed)) return;
  const uint32_t p = uint32_t(m->a & 0xFFFF), team = m->team != pes::competition::kInvalidTeamHandle ? m->team : w.players[p].team0;
  if (team == pes::competition::kInvalidTeamHandle) return;
  const auto name = std::find_if(kNames.begin(), kNames.end(), [&](const auto& x) { return x.first == m->w28; });
  const bool in_match = m->w30 != 0xFFFF;
  const Match* over = nullptr;
  if (in_match) for (const Match& x : w.matches) if (x.record == w.job.last_match && w.job.last_match != 0xFFFF) { over = &x; break; }
  if (name == kNames.end() || (in_match && !over)) return;
  const bool home = over && (over->home == w.manager_club || over->home == w.national_job);
  const uint32_t opponent = !over ? pes::competition::kInvalidTeamHandle : home ? over->away : over->home;
  const TextValue who = name_of(w, p), them{Kind::Team, opponent}, what{Kind::Text, name->second}, how_long{Kind::DaysOut, uint64_t(w.players[p].days_out)};
  const auto tell = [&]() -> NewsItem& {
    switch (m->id) {
      case msg::kInjuryMatch: return n.tell(98, 0, {who}, {who, them, what, how_long});
      case msg::kInjuryMatchSecond: return n.tell(213, 0, {who}, {them, who, what, how_long});
      case msg::kInjuryMatchLight: return n.tell(212, 0, {who}, {who, them, what, how_long});
      default: return n.tell(99, 0, {who}, {who, what, how_long});
    }
  };
  NewsItem& i = tell();
  i.player = p;
  i.team = team;
  i.other_team = opponent;
  if (in_match) i.reg = m->w30;
}

void back_from_injury(NewsPass& n) {
  const World& w = n.w;
  const World::Message* m = most_wanted(w, msg::kInjuryHealed, msg::kInjuryHealed);
  if (!m || has_message(w, m->a, msg::kInjury, msg::kInjuryUser)) return;
  const uint32_t p = uint32_t(m->a & 0xFFFF), team = w.players[p].team0;
  if (team == pes::competition::kInvalidTeamHandle) return;
  if (const auto variant = n.draw_variant(100)) {
    NewsItem& i = n.tell(100, *variant, {}, {{Kind::Team, team}, name_of(w, p)});
    i.player = p;
    i.team = team;
  }
}

// Who wins one of the four awards speaks on the day it is given, whatever his club.
void players_of_year(NewsPass& n) {
  using Of = World::PlayerOfYear::Kind;
  struct Award { int event, story; Of kind; };
  static constexpr Award kAwards[] = {{27, 94, Of::World}, {28, 95, Of::Uefa}, {29, 97, Of::Conmebol}, {30, 96, Of::Afc}};
  const World& w = n.w;
  const auto a = std::find_if(std::begin(kAwards), std::end(kAwards), [&](const Award& x) { return calendar_has_event(w, x.event, w.date); });
  if (a == std::end(kAwards)) return;
  const World::PlayerOfYear::Place& best = w.players_of_year[size_t(a->kind)].published[0];
  if (!best.valid() || best.player >= w.players.size() || w.players[best.player].team0 == pes::competition::kInvalidTeamHandle) return;
  if (const auto variant = n.draw_variant(a->story)) {
    NewsItem& i = n.tell(a->story, *variant, {}, {name_of(w, best.player)});
    i.player = best.player;
    i.team = w.players[best.player].team0;
  }
}

// The World's nominees were named since the last stop: the club with the most of them when it has five, else the three best rated.
void nominees(NewsPass& n) {
  constexpr int kGiven = 27, kDecided = 42, kNamed = 41;
  constexpr size_t kMany = 5;
  const World& w = n.w;
  if (!has_date(n.last_stop)) return;
  const int today = day_number(w.date), from = day_number(n.last_stop) - 1;
  int day = today - 1;
  for (; day >= from && !calendar_has_event(w, kNamed, date_from_day_number(day)); --day)
    if (calendar_has_event(w, kGiven, date_from_day_number(day)) || calendar_has_event(w, kDecided, date_from_day_number(day))) return;
  if (day < from) return;
  struct Nominee { uint32_t player; int rating; };
  const auto best_first = [](std::vector<Nominee>& v) { std::stable_sort(v.begin(), v.end(), [](const Nominee& a, const Nominee& b) { return a.rating > b.rating; }); };
  std::vector<Nominee> all;
  std::map<uint32_t, std::vector<Nominee>> of_team;
  for (const World::PlayerOfYear::Candidate& c : w.players_of_year[size_t(World::PlayerOfYear::Kind::World)].noted) {
    if (c.player >= w.players.size()) continue;
    all.push_back({c.player, offer_rating13(w, n.t.development, c.player)});
    of_team[w.players[c.player].team0].push_back(all.back());
  }
  std::pair<size_t, int> most{0, 0};
  uint32_t team = pes::competition::kInvalidTeamHandle;
  for (const auto& [handle, men] : of_team) {
    const Team* tm = w.team_of(handle);
    const std::pair<size_t, int> here{men.size(), tm ? team_rating_value(w, n.t.development, *tm) : 0};
    if (here > most) most = here, team = handle;
  }
  if (most.first >= kMany) {
    std::vector<Nominee>& men = of_team[team];
    best_first(men);
    const TextValue club{Kind::Team, team}, count{Kind::Number, most.first};
    if (const auto variant = n.draw_variant(320)) {
      NewsItem& i = n.tell(320, *variant, {club, count}, {name_of(w, men[0].player), name_of(w, men[1].player), club, count});
      i.player = men[0].player;
      i.team = team;
    }
    return;
  }
  const auto given = calendar_event_date(w, kGiven);
  if (all.size() < 3 || !given) return;
  best_first(all);
  if (const auto variant = n.draw_variant(321)) {
    const TextValue first = name_of(w, all[0].player), club{Kind::Team, w.players[all[2].player].team0};
    NewsItem& i = n.tell(321, *variant, {first}, {first, name_of(w, all[1].player), club, name_of(w, all[2].player), {Kind::Date, *given}});
    i.player = all[0].player;
    i.team = w.players[all[0].player].team0;
  }
}

const Match* his_match_today(const World& w) {
  for (const Match& m : w.matches)
    if (m.date == w.date && !m.played && !m.recorded && (m.home == w.manager_club || m.away == w.manager_club || m.home == w.national_job || m.away == w.national_job)) return &m;
  return nullptr;
}

// One of his three best speaks: about the club, and at a press conference. On the day of a club match only who starts it does.
void his_men_speak(NewsPass& n) {
  constexpr size_t kBest = 3, kStarters = 11;
  const World& w = n.w;
  const Team& own = *w.user_team();
  if (own.coach == kNoCoach) return;
  const Match* today = his_match_today(w);
  const bool club_match = today && (today->home == own.handle || today->away == own.handle);
  const auto starts = [&](size_t place) { return std::find(own.slots.begin(), own.slots.begin() + kStarters, place) != own.slots.begin() + kStarters; };
  std::vector<std::pair<int, uint32_t>> men;
  for (size_t k = 0; k < own.roster.size(); ++k) {
    const uint32_t p = own.roster[k];
    if (p >= w.players.size() || w.players[p].days_out != 0 || ends_career(w.players[p]) || queued_deal_of(w.deals, p) || (club_match && !starts(k))) continue;
    men.emplace_back(rating_of(w, p, n.t.development), p);
  }
  if (men.empty()) return;
  std::stable_sort(men.begin(), men.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  const uint32_t p = men[men.size() >= kBest ? n.rng.below(kBest) : 0].second;
  for (const int story : {125, 126}) {
    const auto variant = n.draw_variant(story);
    if (!variant) continue;
    std::vector<TextValue> body{name_of(w, p)};
    if (story == 125) body.push_back({Kind::Team, own.handle});
    NewsItem& i = n.tell(story, *variant, {}, std::move(body));
    i.player = p;
    i.team = own.handle;
  }
}

// Today's match in a league is no derby, but the one after it is.
void derby_ahead(NewsPass& n) {
  const World& w = n.w;
  const Match* today = his_match_today(w);
  if (!today || !view::is_plain_league(w, today->reg)) return;
  const auto& derbies = n.t.competitions.derbies;
  const bool home = today->home == w.manager_club || today->home == w.national_job;
  const uint32_t own = home ? today->home : today->away, opponent = home ? today->away : today->home;
  if (pes::competition::get_relation(derbies, own, opponent) || is_rival(w, own, opponent)) return;
  const Match* next = nullptr;
  for (const Match& m : w.matches)
    if ((m.home == own || m.away == own) && date_before(w.date, m.date) && (!next || date_before(m.date, next->date))) next = &m;
  if (!next) return;
  const uint32_t rival = next->home == own ? next->away : next->home;
  const auto relation = pes::competition::get_relation(derbies, own, rival);
  if (!relation || relation->kind != 0) return;
  const auto man = n.speaker(own, 11);
  const auto variant = n.draw_variant(130);
  if (!man || !variant) return;
  const TextValue them{Kind::Team, rival};
  NewsItem& i = n.tell(130, *variant, {}, *variant == 2 ? std::vector{name_of(w, *man)} : std::vector{name_of(w, *man), them});
  i.quote.values = {them};
  i.player = *man;
  i.team = own;
  i.reg = today->reg;
}

}  // namespace

void news_general(NewsPass& n) {
  if (n.w.job.dismissed) return;
  rankings(n);
  players_of_year(n);
  nominees(n);
  squads_named(n);
  injuries(n);
  back_from_injury(n);
  his_men_speak(n);
  derby_ahead(n);
}

}  // namespace pes::ml::detail

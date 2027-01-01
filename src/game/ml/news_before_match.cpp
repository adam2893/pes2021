// The stories of a match day, before the match (process::InfoNewsBeforeMatch). Told: 9 and 10 (a stronger opponent), 11 and 12 (an opponent on a run), 13 to 16
// (derbies and rivals), 17 to 30 (rounds of a knockout, 0x141292D10), 32 and 33, 161 (a newcomer may play, 0x1412912F0), 162 (the league's top scorer,
// 0x141292260). Not told yet: 31 (the second leg: it goes by a value of the prepared match that is not read, 0x141298770), 101 and 102 (suspensions: the
// career holds no cards before the match engine brings them, 0x141298DA0).
#include <algorithm>

#include "competition/derby.h"
#include "ml/award_view.h"
#include "ml/awards.h"
#include "ml/career_view.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/ranking_view.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

constexpr int kFriendly = 103, kPractice = 58;   // competitions without stories

// 0x1412911F0: ten points stronger, or one of the ten best clubs or nations.
bool is_favourite(const World& w, const MlTables& t, uint32_t own, uint32_t opponent) {
  constexpr int kMargin = 10, kTop = 10;
  const auto team = [&](uint32_t h) { return std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == h; }); };
  const auto a = team(own), b = team(opponent);
  if (a == w.teams.end() || b == w.teams.end()) return false;
  if (team_rating_value(w, t.development, *a) + kMargin <= team_rating_value(w, t.development, *b)) return true;
  for (const auto& r : b->national ? view::nation_ranking(w) : view::club_ranking(w)) if (r.team == opponent) return r.place <= kTop;
  return false;
}

// 0x141275690: how many matches of this competition the team has won in a row this season.
int wins_in_a_row(const World& w, int reg, uint32_t team) {
  const std::vector<int> r = results_of(w, reg, team);
  return int(std::find_if(r.begin(), r.end(), [](int o) { return o != 0; }) - r.begin());
}

// What kind of competition a story speaks of (0x1412738D0); only the kinds asked for here have names.
enum CompetitionClass { kCup = 9, kSuperCup = 10, kContinentalCup = 12, kContinentalSuperCup = 13, kNationsCup = 17, kNationsFriendly = 19, kOtherClass = 99 };
int class_of(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  if (!r) return kOtherClass;
  if (r->w230 != 0) {
    if (r->w230 != 1) return kOtherClass;
    if (r->kind == 27 || (r->kind >= 33 && r->kind <= 36)) return kNationsCup;
    return r->kind == 45 ? kNationsFriendly : kOtherClass;
  }
  const int period = period_of(*r);
  if ((period >= 7 && period <= 10) || (period >= 12 && period <= 14) || r->division() == 2 || period == 1) return kOtherClass;
  if (is_cup(w, reg)) return kCup;
  if (is_super_cup(w, reg)) return kSuperCup;
  constexpr int kPromotion = 4;
  if (period == kPromotion) return kOtherClass;
  for (const int k : {1, 2, 3, 5, 6, 8, 44, 92}) if (r->kind == k) return kContinentalCup;
  return r->kind == 4 || r->kind == 7 ? kContinentalSuperCup : kOtherClass;
}

struct Ahead {
  NewsPass& n;
  const Match& m;
  uint32_t own, opponent;
  TextValue us, them, competition;
  TextValue coach{Kind::Coach, 0};
};

// Quarter-finals, semi-finals and finals, and the second legs of super cups.
void knockout(const Ahead& a) {
  constexpr int kQuarter = 51, kSemi = 52, kFinal = 53, kClubWorldCup = 1, kClubWorldCupSemi = 46;
  constexpr int kSecondLeg = 1;
  constexpr int kWithCoach = 14;   // a picture that shows the home side's man first
  NewsPass& n = a.n;
  const World& w = n.w;
  const World::RegWords* r = reg_of(w, a.m.reg);
  const int whole = regulation_parent_or_self(w, a.m.reg), round = a.m.round, kind = class_of(w, a.m.reg);
  if (whole == 2 || whole == 8 || !r || (r->type != 3 && a.m.reg != 56)) return;
  const bool second = a.m.rules.leg == kSecondLeg;
  // place 0: one of the `best`; else the man at that place of each side.
  const auto tell = [&](int story, std::optional<int> variant, uint32_t best, uint32_t place = 0) {
    if (!variant) return;
    const auto man = place ? n.speaker_at(a.own, place) : n.speaker(a.own, best), other = place ? n.speaker_at(a.opponent, place) : n.speaker(a.opponent, best);
    const int v = *variant;
    std::vector<TextValue> title, body;
    const std::vector<TextValue> pairing{a.competition, a.us, a.them};
    switch (story) {
      case 17: body = pairing; break;
      case 18: if (v == 0) title = {a.us}, body = pairing; if (v == 1) title = {a.coach}, body = {a.competition, a.us, a.coach}; break;
      case 19: if (v == 0) title = {a.competition}, body = {a.us, a.competition, a.them}; if (v == 4) body = {a.them, a.coach}; break;
      case 20: if (v == 0) body = {a.us, a.competition}; break;
      case 21: case 23: title = {a.us}; body = pairing; break;
      case 22: if (v < 2) title = {a.competition}; if (v == 0) body = pairing; if (v == 1) body = {a.competition, a.coach}; break;
      case 24: if (v == 0) body = pairing; if (v == 1) title = {a.us}, body = {a.competition, a.coach}; break;   // the original puts the club where its text wants the competition
      case 25: case 26: if (v == 3) body = {a.competition, a.coach}; break;
    }
    const bool speaks = body.empty();
    if (speaks) {
      if (!man) return;
      body = {a.us, name_of(w, *man), a.them};
    }
    const bool second_picture = v == 0 && (story == 19 || story == 20 || (story >= 21 && story <= 24)) && n.rng.below(100) % 2 == 1;
    NewsItem& i = n.tell(story, v, std::move(title), std::move(body), second_picture ? 1 : 0);
    i.team = a.own;
    i.other_team = a.opponent;
    i.reg = a.m.reg;
    if (man) i.player = *man;
    if (other) i.other_player = *other;
    if (i.picture == kWithCoach && a.m.home != a.own) std::swap(i.team, i.other_team), std::swap(i.player, i.other_player);
  };
  switch (kind) {
    case kCup:
      if (round == kSemi) { if (second) tell(18, n.draw_variant(18), 8); else tell(17, 0, 8); }
      if (round == kFinal) { const int s = second ? 20 : 19; tell(s, n.draw_variant(s), 3); }
      break;
    case kSuperCup: case kContinentalSuperCup: {
      if (!second) break;
      const auto first = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return legs_of_one_tie(x, a.m); });
      if (first == w.matches.end()) break;
      const int ours = first->home == a.own ? first->goals.home : first->goals.away, theirs = first->home == a.own ? first->goals.away : first->goals.home;
      const int s = ours < theirs ? 27 : ours > theirs ? 28 : 29;
      tell(s, n.draw_variant(s), 3);
      break;
    }
    case kContinentalCup: case kNationsCup:
      if (round == kQuarter) { if (second) tell(22, n.draw_variant(22), 8); else tell(21, 0, 8); }
      if (round == kSemi || (a.m.reg == kClubWorldCup && round == kClubWorldCupSemi)) {
        if (second) tell(24, n.draw_variant(24), 0, 3);
        else if (a.m.reg != kClubWorldCup) tell(23, 0, 0, 2);
      }
      if (round == kFinal) {
        if (second) tell(26, n.draw_variant(26), 0, 2 + n.rng.below(100) % 2);
        else tell(25, n.draw_variant(25), 0, 1);
      }
      break;
    case kNationsFriendly: tell(30, n.draw_variant(30), 3); break;
  }
}

// Of a match without another story of its own: a newcomer who may play for the first time, and the league's top scorer.
void men_to_watch(const Ahead& a) {
  constexpr size_t kStarters = 11;
  NewsPass& n = a.n;
  const World& w = n.w;
  const int kind = class_of(w, a.m.reg);
  if (kind != kOtherClass) return;
  const Team* own = w.team_of(a.own);
  if (!own) return;
  std::vector<uint32_t> start;
  for (size_t k = 0; k < own->roster.size(); ++k)
    if (std::find(own->slots.begin(), own->slots.begin() + kStarters, k) != own->slots.begin() + kStarters && own->roster[k] < w.players.size() && w.players[own->roster[k]].days_out == 0) start.push_back(own->roster[k]);
  const auto tell = [&](int story, uint32_t man) {
    NewsItem& i = n.tell(story, int(n.rng.below(4)), {}, {name_of(w, man)});
    i.player = man;
    i.team = a.own;
    i.reg = a.m.reg;
  };
  if (a.own == w.manager_club) {
    // In the first season who is there from the beginning is no newcomer.
    constexpr int kFirstSeason = 2020;
    const uint32_t from = date_year(w.season_start) == kFirstSeason ? date_from_day_number(day_number(w.season_start) + 1) : w.season_start;
    std::vector<uint32_t> newcomers;
    for (const uint32_t p : start) {
      const auto use = std::find_if(w.squad_use.begin(), w.squad_use.end(), [&](const World::SquadUse& u) { return u.player == p; });
      const bool used = use != w.squad_use.end() && use->matches[0] + use->matches[1] != 0;
      if (has_date(w.players[p].joined) && !date_before(w.players[p].joined, from) && !used) newcomers.push_back(p);
    }
    if (!newcomers.empty()) tell(161, newcomers[n.rng.below(uint32_t(newcomers.size()))]);
  }

  const World::RegWords* r = reg_of(w, a.m.reg);
  if (!r) return;
  // A league of two halves counts in its halves, one that is divided late after its division only, any other from the middle of its rounds.
  constexpr int kOpening = 7, kClosing = 8, kOpeningGroups = 16, kClosingGroups = 17, kWhole = 6, kBeforeSplit = 12, kAfterSplit = 11;
  const int period = period_of(*r);
  const auto of_kind = [&](auto&& wanted) { return std::any_of(w.reg_words.begin(), w.reg_words.end(), [&](const auto& x) { return x.second.kind == r->kind && wanted(x.second); }); };
  if (of_kind([](const World::RegWords& x) { return period_of(x) >= kWhole && period_of(x) <= kClosing; })) {
    if (period != kOpening && period != kClosing && period != kOpeningGroups && period != kClosingGroups) return;
  } else if (!view::is_plain_league(w, a.m.reg) || r->w76 != -1) return;
  int table = a.m.reg;
  if (of_kind([](const World::RegWords& x) { return period_of(x) >= 11 && period_of(x) <= 15; })) {
    if (period == kBeforeSplit) return;
    table = country_regulation(w, a.m.reg, kAfterSplit);
  } else if (a.m.round < (int(r->w300 >> 19 & 0x3F) + 1) / 2) return;
  const std::vector<ScorerRow> scorers = scorer_table(w, table, false);
  if (!scorers.empty() && std::find(start.begin(), start.end(), scorers.front().player) != start.end()) tell(162, scorers.front().player);
}

}  // namespace

void news_before_match(NewsPass& n) {
  const World& w = n.w;
  const Match* today = nullptr;
  for (const Match& m : w.matches)
    if (m.date == w.date && !m.played && !m.recorded && (m.home == w.manager_club || m.away == w.manager_club || m.home == w.national_job || m.away == w.national_job)) { today = &m; break; }
  if (!today || today->reg == kFriendly || today->reg == kPractice) return;
  const uint32_t own = today->home == w.manager_club || today->home == w.national_job ? today->home : today->away, opponent = today->home == own ? today->away : today->home;
  const TextValue us{Kind::Team, own}, them{Kind::Team, opponent}, coach{Kind::Coach, 0};
  const auto name = [&](uint32_t player) { return name_of(w, player); };
  // `man` is who speaks or is spoken of; his picture stands beside the story.
  const auto about = [&](NewsItem& i, std::optional<uint32_t> man) {
    i.team = own;
    i.other_team = opponent;
    i.reg = today->reg;
    if (man) i.player = *man;
  };

  if (is_favourite(w, n.t, own, opponent)) {
    NewsItem& i = n.tell(9, 0, {them}, {them, coach});
    i.quote.values = {them};
    about(i, {});
    if (const auto man = n.speaker(own, 8)) {
      const int variant = int(n.rng.below(4));
      about(n.tell(10, variant, {}, {them, name(*man)}), man);
    }
  }
  if (view::is_plain_league(w, today->reg)) {
    constexpr int kRun = 3, kStar = 4;
    if (const int run = wins_in_a_row(w, today->reg, opponent); run >= kRun) {
      const TextValue matches{Kind::Number, uint64_t(run)};
      if (const auto man = n.speaker(own, 8)) about(n.tell(11, 0, {them}, {matches, them, us, name(*man)}), man);
      if (const auto man = n.speaker(opponent, 8); man && w.dev[*man].f[0] > kStar) about(n.tell(12, 0, {}, {us, matches, them, name(*man)}), man);
    }
  }
  const auto relation = pes::competition::get_relation(n.t.competitions.derbies, own, opponent);
  const bool derby = relation && relation->kind == 0, rivalry = (relation && relation->kind == 1) || is_rival(w, own, opponent);
  if (derby || rivalry) {
    const auto man = n.speaker(own, 3);
    const auto rival = n.speaker(opponent, 3);
    const auto both = [&](NewsItem& i) { about(i, man); if (rival) i.other_player = *rival; };
    if (derby) {
      both(n.tell(13, 0, {}, {us, them}));
      if (n.rng.below(100) < 50) about(n.tell(14, 0, {us}, {them, coach}), {});
      else both(n.tell(14, 1, {us}, {them, coach}));
    }
    if (rivalry) {
      if (const auto variant = n.draw_variant(15)) {
        if (*variant == 1) {
          NewsItem& i = n.tell(15, 1, {them}, {coach, them});
          i.quote.values = {them};
          about(i, {});
        }
        else both(n.tell(15, *variant, {}, {us, them}));
      }
      if (man) if (const auto variant = n.draw_variant(16)) both(n.tell(16, *variant, {}, {us, name(*man), them}));
    }
  }
  const Ahead ahead{n, *today, own, opponent, us, them, {Kind::Competition, uint64_t(today->reg)}};
  knockout(ahead);
  if (n.rng.below(100) < 20) about(n.tell(32, 0, {them}, {us, coach, them}), {});
  if (const auto variant = n.draw_variant(33))
    if (const auto man = n.speaker(own, 11)) about(n.tell(33, *variant, {them}, {us, name(*man), them}), man);
  if (!derby && !rivalry && !is_favourite(w, n.t, own, opponent)) men_to_watch(ahead);
}

}  // namespace pes::ml::detail

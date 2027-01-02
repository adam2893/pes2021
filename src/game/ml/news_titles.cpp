// What his club or nation has won and lost in a competition (process::InfoNewsCompe 0x1412AFE50, second half). Told: 159 and 195 (trebles, 0x1412AB6B0),
// 241 to 243 (a title won on the last day, 0x1412A96F0), 155, 156, 158, 196, 197, 200, 201 (a title decided before it, 0x1412A7D80), 157 (through the group,
// 0x14129C8A0), 173, 177, 178, 185, 186 (the yearly exhibition competitions, 0x14129F5C0), 53 to 77, 160, 163, 184, 198, 199, 202 to 205, 207, 208, 210, 211
// (the end of a competition, 0x1412A1630).
#include <algorithm>

#include "ml/calendar.h"
#include "ml/creation_entrants.h"
#include "ml/exhibition_sides.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/title_race.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

enum Outcome { kWon = 0, kLost = 1, kDrawn = 2, kNotPlayed = 3 };
constexpr int kNoRegulation = 0xFFFF, kGroupStages[] = {3, 5, 9, 15};
constexpr int kLeague = 1, kDivided = 11, kBeforeSplit = 12, kChampionshipGroup = 13, kMiddleGroup = 14, kLastGroup = 15;   // periods

TextValue named(uint32_t team) { return {Kind::Team, team}; }
TextValue number(int v) { return {Kind::Number, uint64_t(v)}; }
bool is_split(int period) { return period >= kBeforeSplit && period <= kLastGroup; }

// A competition's name; the stages of a divided league go by the name of the whole (0x1414CECD0).
TextValue whole_name(const World& w, int reg) {
  const World::RegWords* r = reg_of(w, reg);
  const int whole = r && is_split(r->period()) ? country_regulation(w, reg, kDivided) : kNoRegulation;
  return {Kind::Competition, uint64_t(whole == kNoRegulation ? reg : whole)};
}

// His place in a league or group, 0 when he is not in it.
int place_in(const World& w, int reg, uint32_t team) {
  const auto table = reg_table(w, reg);
  const auto row = std::find_if(table.begin(), table.end(), [&](const auto& x) { return x.team == team; });
  return row == table.end() ? 0 : int(row - table.begin()) + 1;
}

struct Story {
  NewsPass& n;
  const World& w;
  int reg;
  uint32_t own, opponent;
  NewsPass::Men men;
  TextValue name, us = named(own), coach{Kind::Coach, 0}, star;

  Story(NewsPass& pass, int of, uint32_t team, uint32_t against, NewsPass::Men both)
      : n(pass), w(pass.w), reg(of), own(team), opponent(against), men(both), name(whole_name(pass.w, of)), star(name_of(pass.w, both.speaks)) {}

  NewsItem& tell(int story, int variant, std::vector<TextValue> title, std::vector<TextValue> body) const {
    NewsItem& i = n.tell(story, variant, std::move(title), std::move(body));
    i.reg = reg;
    i.team = i.other_team = own;
    i.player = men.speaks;
    i.other_player = men.other;
    return i;
  }
  // The same with a variant by chance; null when this mode tells none.
  NewsItem* drawn(int story, std::vector<TextValue> title, std::vector<TextValue> body) const {
    const auto variant = n.draw_variant(story);
    return variant ? &tell(story, *variant, std::move(title), std::move(body)) : nullptr;
  }
};

// The league, the national cup and the continental cup of one season; told at every stop while the next season has not replaced them.
void trebles(NewsPass& n) {
  constexpr int kWinterCup = 25, kSummerCup = 45, kOpening = 7, kClosing = 8, kOpeningTitle = 9, kClosingTitle = 10;
  const World& w = n.w;
  const uint32_t club = w.manager_club;
  if (!w.team_of(club)) return;
  if (creation_detail::reg106_eligible(w, n.t.competitions, club) && !calendar_has_event(w, kWinterCup, w.date)) return;
  if (icc_eligible(w, n.t.competitions, club) && !calendar_has_event(w, kSummerCup, w.date)) return;
  const Match* last = last_match_this_year(w, club, w.date);
  if (!last) return;
  const int league = first_league_regulation(w, club);
  const World::RegWords* r = reg_of(w, league);
  if (!r) return;
  const auto his = [&](int reg) { return reg >= 0 && reg != kNoRegulation && reg_of(w, reg) && leader_or_winner(w, reg) == club; };
  const auto of = [&](int period, int other) { const int reg = country_regulation(w, league, period); return reg != kNoRegulation ? reg : country_regulation(w, league, other); };
  // A season in halves has two titles, each by its deciding round when it has one.
  int title = league, second = -1;
  if (r->type == 6) title = country_regulation(w, league, kChampionshipGroup);
  if (r->type == 5) title = of(kOpeningTitle, kOpening), second = of(kClosingTitle, kClosing);
  const int cup = national_cup(w, league), group = confederation_group(w, league), continental = group == 0 ? 4 : group == 1 ? 10 : group == 2 ? 16 : -1;
  if (!regulation_complete(w, league) || !his(title) || cup < 0 || !regulation_complete(w, cup) || !his(cup) || continental < 0 || !regulation_complete(w, continental) || !his(continental)) return;
  const auto men = n.two_men(club, nullptr);
  if (!men) return;
  const Story s{n, last->reg, club, club, *men};
  const auto comp = [](int reg) { return TextValue{Kind::Competition, uint64_t(reg)}; };
  if (his(second)) s.drawn(195, {}, {s.us, comp(title), comp(second), comp(cup), comp(continental), s.star});
  else s.drawn(159, {}, {s.us, comp(r->type == 5 ? title : league), comp(cup), comp(continental), s.star});
}

// The title won in the last round.
void title_on_the_last_day(const HisMatch& h, NewsPass& n) {
  const World& w = n.w;
  const World::RegWords* r = reg_of(w, h.m.reg);
  constexpr int kOpening = 7, kClosing = 8;
  if (!r || r->division() != 1 || h.m.round != filed_rounds(w, h.m.reg) - 1) return;
  const int period = r->period(), story = period == kLeague || period == kChampionshipGroup ? 241 : period == kOpening ? 242 : period == kClosing ? 243 : 0;
  const TitleRace* race = title_race_of(w, h.m.reg);
  if (story == 0 || second_stage(w, h.m.reg) != kNoRegulation || !race || race->club != h.own || race->previous == TitleRace::Won || place_in(w, h.m.reg, h.own) != 1) return;
  if (const auto men = n.two_men(h.own, &h.m)) {
    const Story s{n, h.m.reg, h.own, h.opponent, *men};
    s.drawn(story, {}, {s.name, s.us});
  }
}

// The title won or out of reach while the league goes on, by this match.
void title_before_the_last_day(const HisMatch& h, NewsPass& n) {
  const World& w = n.w;
  constexpr int kOpening = 7, kClosing = 8;
  const World::RegWords* r = reg_of(w, h.m.reg);
  const TitleRace* race = title_race_of(w, h.m.reg);
  if (!r || regulation_complete(w, h.m.reg) || (r->division() != 1 && r->division() != 2) || !race || race->club != h.own) return;
  const auto men = n.two_men(h.own, &h.m);
  if (!men) return;
  const Story s{n, h.m.reg, h.own, h.opponent, *men};
  const auto now = [&](TitleRace::State state) { return race->state == state && race->previous != state; };
  const int period = r->period();
  const bool half = period == kOpening || period == kClosing;
  if (place_in(w, h.m.reg, h.own) == 1) {
    if (!now(TitleRace::Won)) return;
    if (r->division() == 1) {
      if (second_stage(w, h.m.reg) == kNoRegulation && (half || period == kLeague || period == kBeforeSplit || period == kChampionshipGroup))
        s.tell(period == kOpening ? 196 : period == kClosing ? 197 : 155, 0, {s.name}, {s.us});
    } else if (const auto variant = n.draw_variant(156)) {
      s.tell(156, *variant, {}, {s.name, *variant < 2 ? s.coach : s.star});
    }
  } else if (now(TitleRace::Lost) && r->division() == 1 && second_stage(w, h.m.reg) == kNoRegulation) {
    if (half) s.drawn(period == kClosing ? 201 : 200, {s.name}, {s.coach});
    else s.drawn(158, {}, {s.name, s.coach});
  }
}

void through_the_group(const HisMatch& h, NewsPass& n) {
  const int whole = regulation_parent_or_self(n.w, h.m.reg);
  if (std::find(std::begin(kGroupStages), std::end(kGroupStages), whole) == std::end(kGroupStages)) return;
  const TitleRace* race = group_race_of(n.w, h.m.reg);
  if (!race || race->club != h.own || race->state != TitleRace::Won || race->previous == TitleRace::Won) return;
  const auto men = n.two_men(h.own, &h.m);
  const auto variant = n.draw_variant(157);
  if (!men || !variant) return;
  const Story s{n, whole, h.own, h.opponent, *men};
  s.tell(157, *variant, {}, {s.name, *variant < 2 ? s.star : s.coach});
}

// The champions cups of summer and winter, and the match against the selection of the world's best.
void exhibitions(NewsPass& n) {
  constexpr int kSummerAnnounced = 6, kWinterAnnounced = 7, kSelectionAnnounced = 54, kSquadAnnounced = 55, kClubWorldCup = 1, kSummerCups[] = {105, 107}, kWinterCup = 106, kSelectionMatch = 108;
  const World& w = n.w;
  const uint32_t club = w.manager_club;
  if (calendar_has_event(w, kSummerAnnounced, w.date) && (lists_team(w, kSummerCups[0], club) || lists_team(w, kSummerCups[1], club))) {
    const auto size = [&](int reg) { const auto* r = reg_of(w, reg); return r ? r->live_teams() : 0u; };
    n.tell(173, 0, {}, {}).reg = size(kSummerCups[0]) > size(kSummerCups[1]) ? kSummerCups[1] : kSummerCups[0];
  }
  if (calendar_has_event(w, kWinterAnnounced, w.date) && lists_team(w, kWinterCup, club)) n.tell(173, 0, {}, {}).reg = kWinterCup;

  const Team* own = w.team_of(club);
  if (own && calendar_has_event(w, kSelectionAnnounced, w.date) && reg_of(w, kClubWorldCup) && regulation_complete(w, kClubWorldCup) && leader_or_winner(w, kClubWorldCup) == club) {
    NewsItem& i = n.tell(177, 0, {}, {{Kind::Competition, kClubWorldCup}, named(club)});
    i.reg = kSelectionMatch;
    i.team = i.other_team = club;
    if (own->captain < own->roster.size()) i.player = own->roster[own->captain];
  }
  if (calendar_has_event(w, kSquadAnnounced, w.date) && reg_of(w, kSelectionMatch)) {
    const auto side = w.reg_teams.find(kSelectionMatch);
    const auto selection = side == w.reg_teams.end() ? std::vector<uint32_t>::const_iterator{} : std::find_if(side->second.begin(), side->second.end(), [](uint32_t h) { return h >> 14 == kWorldSelection; });
    if (side != w.reg_teams.end() && selection != side->second.end()) {
      const auto man = n.best_man(*selection);
      const auto variant = n.draw_variant(178);
      if (man && variant) {
        uint32_t of = *selection;
        for (const bool national : {true, false})   // his club before his nation
          for (const Team& x : w.teams)
            if (x.handle != *selection && x.national == national && (national || !x.non_club) && std::find(x.roster.begin(), x.roster.end(), *man) != x.roster.end()) of = x.handle;
        NewsItem& i = n.tell(178, *variant, {}, {name_of(w, *man)});
        i.reg = kSelectionMatch;
        i.team = i.other_team = of;
        i.player = *man;
      }
    }
  }
  const auto h = his_last_match(w);
  if (!h || h->m.reg != kSelectionMatch || h->side != 0) return;
  const auto man = n.speaker(h->own, 3, &h->m), other = n.best_man(h->opponent);
  const int outcome = match_record_outcome(h->m, h->side);
  if (!man || !other || (outcome != kWon && outcome != kLost)) return;
  const TextValue us = named(h->own), star = name_of(w, *man);
  NewsItem& i = outcome == kWon ? n.tell(185, 0, {us}, {us, star}) : n.tell(186, 0, {us}, {star});
  i.reg = kSelectionMatch;
  i.team = h->own, i.other_team = h->opponent;
  i.player = *man, i.other_player = *other;
}

// His competition is over with this match, or he is out of it.
struct End {
  const Story& s;
  const HisMatch& h;
  const World::RegWords& r;
  CompetitionClass what;
  int outcome;
  bool semi_final;                          // of a competition with a match for the third place
  std::optional<uint32_t> opponents_man;    // stands beside his defeat

  static constexpr int kRoundOfSixteen = 46, kQuarterFinal = 51, kFinal = 53, kThirdPlace = 54;

  const World& w() const { return s.w; }
  const MlTables& t() const { return s.n.t; }
  TextValue competition(int reg) const { return {Kind::Competition, uint64_t(reg)}; }
  bool last_round() const { return h.m.round == filed_rounds(w(), h.m.reg) - 1; }
  bool won_final() const { return h.m.round == kFinal && outcome == kWon; }
  bool no_next_stage() const { return r.next < 0 || r.next == kNoRegulation; }
  int places_of(int reg) const { const auto* x = reg_of(w(), reg); return x ? int(x->places()) : 0; }

  void beside_opponent(NewsItem* i) const {
    if (!i) return;
    i->other_team = h.opponent;
    if (opponents_man) i->other_player = *opponents_man;
  }
  // "We made it" in front of everybody: the first two of four texts name the man alone.
  void joy(int story) const {
    if (const auto v = s.n.draw_variant(story)) s.tell(story, *v, {}, *v < 2 ? std::vector{s.star} : std::vector{s.us, s.star});
  }

  void tell() const {
    using enum CompetitionClass;
    switch (what) {
      case league: case opening: case closing: case championship_group: case lower_group: if (last_round()) of_league(); break;
      case second_division: if (last_round()) of_second_division(); break;
      case opening_title: case closing_title:
        if (won_final()) s.tell(what == opening_title ? 207 : 210, 0, {s.name}, {s.us, s.name});
        else if (outcome == kLost) s.drawn(what == opening_title ? 208 : 211, {}, {s.name, s.us, s.coach});
        break;
      case before_split: if (last_round()) of_split(); break;
      case cup:
        if (won_final()) s.drawn(62, {}, {s.name, s.us, s.star});
        else if (outcome == kLost && h.m.round >= kQuarterFinal) s.tell(63, 0, {}, {s.us, s.star}).quote.values = {s.name};
        else if (outcome == kLost) s.tell(64, 0, {}, {s.us, s.star});
        break;
      case super_cup:
        if (outcome == kWon) joy(65);
        else if (outcome == kLost) beside_opponent(&s.tell(66, 0, {}, {s.us, s.star}));
        break;
      case promotion:
        if (won_final()) s.drawn(69, {}, {s.name, s.us, s.star});
        else if (outcome == kLost) s.tell(70, 0, {}, {s.us, s.star});
        break;
      case continental_cup:
        if (won_final() && no_next_stage()) s.drawn(71, {}, {s.name, s.us, s.star});
        else if (h.m.round >= kRoundOfSixteen && outcome == kLost && no_next_stage()) beside_opponent(s.drawn(72, {}, {s.us, s.star}));
        else if (last_round() && r.places_through() != 0 && place() > int(r.places_through())) s.drawn(73, {}, {s.us, s.star});
        break;
      case continental_super_cup:
        if (outcome == kWon) joy(67);
        else if (outcome == kLost) s.tell(68, 0, {}, {s.us, s.star});
        break;
      case champions_cup: if (regulation_complete(w(), h.m.reg)) beside_opponent(&s.tell(184, 0, {s.name}, {})); break;
      case nations_cup: of_nations_cup(); break;
      case nations_qualifiers: if (last_round()) of_qualifiers(); break;
      default: break;
    }
  }

  int place() const { return place_in(w(), h.m.reg, h.own); }

  void of_league() const {
    using enum CompetitionClass;
    constexpr int kChampions = 1, kEuropa = 2, kAsia = 3, kAsiaQualifying = 4, kSouthAmerica = 7;       // places in a continental cup (last_place_into)
    const int reg = h.m.reg, mine = place();
    if (mine == 0) return;
    if (const int next = second_stage(w(), reg); next != kNoRegulation) {
      const bool there = mine <= places_of(next);
      if (what == closing) {
        if (there) s.tell(199, 0, {}, {s.name, competition(next)});
        else s.tell(203, 0, {}, {s.us, competition(next), s.coach});
      } else if (there) s.tell(198, 0, {}, {s.us, s.name, competition(next)});
      else s.tell(202, 0, {}, {s.us, competition(next), s.coach});
      return;
    }
    if (mine == 1 && what != lower_group) { s.drawn(53, {}, {s.name, s.us, s.star}); return; }
    // The places of a season in halves are those of the whole season's table.
    const int table = what == closing ? regulation_parent_or_self(w(), reg) : reg, in_table = place_in(w(), table, h.own);
    const auto into = [&](int kind) { return in_table != 0 && in_table <= last_place_into(w(), t().competitions, table, kind); };
    const bool group = what == championship_group || what == lower_group;
    const auto next_year = [&](int story, int cup) {
      const auto variant = s.n.draw_variant(story);
      if (!variant) return;
      NewsItem& i = s.tell(story, *variant, {}, {competition(cup), s.name, s.us, s.star});
      if (story == 54 && *variant == 2) i.quote.values = {competition(cup)};
    };
    const int area = confederation_group(w(), reg);
    if (!group) {
      if (area == 1 && (into(kAsia) || into(kAsiaQualifying))) return next_year(54, 10);
      if (area == 2 && into(kSouthAmerica)) return next_year(54, 16);
      if (area == 0 && into(kChampions)) return next_year(54, 4);
      if (area == 0 && into(kEuropa) && what != opening && what != closing) return next_year(55, 6);
    }
    if (in_relegation_zone(w(), t().competitions, reg, h.own)) s.tell(56, 0, {}, {s.us, s.star});
    else s.drawn(57, {}, {s.name, s.us, s.star});
  }

  void of_second_division() const {
    const int reg = h.m.reg, mine = place(), playoff = promotion_playoff(w(), reg);
    const auto* row = t().competitions.kickoff.find(reg);
    if (mine == 0) return;
    if (mine == 1) s.tell(58, 0, {}, {s.name, s.us});
    else if (playoff != kNoRegulation && lists_team(w(), playoff, h.own)) s.tell(60, 0, {}, {s.us, s.star});
    else if (mine > (row ? row->promoted : 0)) s.drawn(61, {}, {s.us, s.star});
    else {
      // shortcut: the original writes the names of all first divisions of the country one after the other; no country with a second division has two.
      TextValue above;
      for (const auto& [id, x] : w().reg_words) if (x.area() == r.area() && x.division() == 1 && is_league_type(x.period())) { above = competition(id); break; }
      s.tell(59, 0, {}, {s.us, s.star}).quote.values = {s.name, above};
    }
  }

  // The first part of a league that is divided afterwards.
  void of_split() const {
    constexpr int kThreeGroups = 8;   // the country whose league has places left after two groups
    const int reg = h.m.reg, mine = place(), upper = country_regulation(w(), reg, kChampionshipGroup);
    if (mine == 0 || upper == kNoRegulation) return;
    if (mine <= places_of(upper)) { s.tell(204, 0, {}, {s.us, s.name, competition(upper), s.coach}); return; }
    int lower = kNoRegulation;
    for (const auto& [id, x] : w().reg_words)
      if (x.area() == r.area() && (x.period() == kMiddleGroup || x.period() == kLastGroup) && lists_team(w(), id, h.own)) { lower = id; break; }
    const World::RegWords* l = reg_of(w(), lower);
    if (!l || (l->area() == kThreeGroups && l->period() == kMiddleGroup && mine > places_of(upper) + places_of(lower))) return;
    s.tell(205, 0, {}, {s.us, s.name, competition(lower), s.coach});
  }

  void of_nations_cup() const {
    constexpr int kKnockout = 3;
    if (won_final() && no_next_stage()) { s.tell(74, 0, {s.name}, {s.name, s.us}); return; }
    const bool knocked_out = outcome == kLost && !semi_final && r.type == kKnockout;
    const bool left_behind = !no_next_stage() && reg_of(w(), r.next) && r.type != kKnockout && last_round() && w().reg_teams.contains(r.next) &&
                             std::ranges::find(w().reg_teams.at(r.next), h.own) == w().reg_teams.at(r.next).end();
    if (!knocked_out && !left_behind) return;
    const int variant = h.m.round == kFinal || h.m.round == kThirdPlace ? 2 : int(s.n.rng.below(100)) % 2;
    beside_opponent(&s.tell(75, variant, {}, {s.us, s.star}));
  }

  void of_qualifiers() const {
    constexpr int kWorldCupGroups = 34, kWorldCup = 35;
    const auto there = w().next_entrants.find(kWorldCupGroups);
    if (there != w().next_entrants.end() && std::ranges::find(there->second, h.own) != there->second.end()) s.drawn(76, {competition(kWorldCup)}, {s.us, s.star});
    else beside_opponent(&s.tell(77, 0, {}, {s.us, s.star}));
  }
};

void end_of_competition(const HisMatch& h, NewsPass& n) {
  constexpr int kQualifying = 2, kSemiFinal = 52;
  const World& w = n.w;
  const Match& m = h.m;
  const World::RegWords* r = reg_of(w, m.reg);
  int outcome = team_match_outcome(w, int(m.record), h.own).value_or(kNotPlayed);
  if (!r || outcome == kNotPlayed || regulation_parent_or_self(w, m.reg) == kQualifying) return;
  const auto has_round = [&](int round) { return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.reg == m.reg && x.round == round; }); };
  const bool semi_final = r->third_place_match() && (has_round(kSemiFinal) ? m.round == kSemiFinal : m.round == End::kRoundOfSixteen && has_round(End::kRoundOfSixteen));
  const CompetitionClass what = competition_class(w, m.reg);
  // After a defeat only who played it speaks.
  const auto men = n.two_men(h.own, &m, !(what == CompetitionClass::continental_super_cup || semi_final || outcome == kLost));
  if (!men) return;
  const Story s{n, m.reg, h.own, h.opponent, *men};
  if (m.round == End::kThirdPlace) {   // also after a lost one, as in the original
    s.drawn(160, {s.name}, {s.name, s.us, s.star});
    return;
  }
  if (semi_final && outcome == kLost) {
    constexpr uint32_t kEverybody = 11;
    const auto his = n.speaker(h.own, kEverybody, &m), their = n.speaker(h.opponent, kEverybody, &m);
    const auto variant = n.draw_variant(163);
    if (!his || !their || !variant) return;
    NewsItem& i = *variant == 0 ? s.tell(163, 0, {s.us}, {s.name, number(m.goals.home + m.goals.et_home), number(m.goals.away + m.goals.et_away), named(h.opponent), s.us})
                                : s.tell(163, *variant, {s.us}, {s.us, named(h.opponent), name_of(w, *his)});
    i.player = *his, i.other_player = *their, i.other_team = h.opponent;
    return;
  }
  End{s, h, *r, what, outcome, semi_final, n.speaker(h.opponent, 3, &m)}.tell();
}

}  // namespace

void news_titles(NewsPass& n) {
  trebles(n);
  exhibitions(n);
  const auto h = his_last_match(n.w);
  if (!h) return;
  title_on_the_last_day(*h, n);
  title_before_the_last_day(*h, n);
  through_the_group(*h, n);
  end_of_competition(*h, n);
}

}  // namespace pes::ml::detail

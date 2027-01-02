// The preview of the league season, once in a career that begins in 2020: at the first stop after the pre-season tournament (0x14128A0C0, the last pass of
// process::InfoNewsAfterMatch). Stories 263 to 279, by the league, how its clubs stand in the ranking and who plays for his own.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>

#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

// The clubs the original counts as the great ones of these two leagues (0x14127D930, 0x141281660); the story wants them all there.
constexpr int kEngland = 17, kSpain = 19;
constexpr std::array<uint32_t, 6> kGreatEnglish{100, 101, 102, 103, 173, 179};
constexpr std::array<uint32_t, 4> kGreatSpanish{108, 109, 172, 265};

struct Preview {
  NewsPass& n;
  const World& w;
  const Team& club;
  int league;
  std::vector<uint32_t> clubs;
  TextValue us, coach{Kind::Coach, 0}, competition;

  static uint32_t number(uint32_t team) { return team >> 14; }
  static TextValue team(uint32_t t) { return {Kind::Team, t}; }
  int rating(uint32_t p) const { return rating_of(w, p, n.t.development); }
  // Its place among the league's clubs by the ranking of clubs, equal ones sharing it.
  uint32_t place(uint32_t t) const {
    const auto rank = [&](uint32_t x) { const int r = view::club_rank(w, x); return r > 0 ? uint32_t(r) : 0xFFFFFFFFu; };
    return 1 + uint32_t(std::count_if(clubs.begin(), clubs.end(), [&](uint32_t x) { return rank(x) < rank(t); }));
  }
  std::optional<uint32_t> at(uint32_t wanted) const {
    const auto i = std::find_if(clubs.begin(), clubs.end(), [&](uint32_t x) { return place(x) == wanted; });
    return i == clubs.end() ? std::nullopt : std::optional(*i);
  }
  int strength(uint32_t wanted) const {
    const auto t = at(wanted);
    const Team* x = t ? w.team_of(*t) : nullptr;
    return x ? team_rating_value(w, n.t.development, *x) : 0;
  }
  // His men of 85 and more, attackers or goalkeepers and defenders, the best first.
  std::vector<uint32_t> stars(bool attack) const {
    constexpr int kStar = 85;
    std::vector<uint32_t> out;
    for (const uint32_t p : club.roster) {
      const int at = w.dev[p].f[0];
      if ((attack ? at >= 9 : at <= 3) && rating(p) >= kStar) out.push_back(p);
    }
    std::stable_sort(out.begin(), out.end(), [&](uint32_t a, uint32_t b) { return rating(a) > rating(b); });
    return out;
  }
  std::optional<uint32_t> best(bool healthy) const {
    std::optional<uint32_t> out;
    for (const uint32_t p : club.roster)
      if ((!healthy || w.players[p].days_out == 0) && (!out || rating(p) > rating(*out))) out = p;
    return out;
  }
  // 0x14127F0A0: the continental cup a good place leads to.
  TextValue continental() const {
    const int group = confederation_group(w, league);
    return {Kind::Competition, uint64_t(group == 0 ? 4 : group == 2 ? 16 : 10)};
  }
  void tell(int story, std::optional<uint32_t> man, std::vector<TextValue> body) {
    const auto variant = n.draw_variant(story);
    if (!variant || !man) return;
    NewsItem& i = n.tell(story, *variant, {competition}, std::move(body), 1);
    i.player = *man;
    i.team = club.handle;
  }

  void england(uint32_t own) {
    const auto man = best(true);
    if (!man) return;
    if (std::find(kGreatEnglish.begin(), kGreatEnglish.end(), number(club.handle)) == kGreatEnglish.end()) {
      if (own <= 3) tell(266, man, {coach, us, name_of(w, *man), continental()});
      return;
    }
    const auto attack = stars(true), defence = stars(false);
    if (attack.size() >= 3) tell(263, attack[0], {name_of(w, attack[0]), name_of(w, attack[1]), name_of(w, attack[2]), us, coach});
    else if (!defence.empty()) tell(264, defence[0], {coach, us, name_of(w, defence[0])});
    else tell(265, man, {us, coach});
  }
  void spain(uint32_t own) {
    const auto man = best(true);
    if (!man) return;
    const uint32_t me = number(club.handle);
    const auto great = [](uint32_t t) { return std::find(kGreatSpanish.begin(), kGreatSpanish.end(), number(t)) != kGreatSpanish.end(); };
    if (me == kGreatSpanish[0] || me == kGreatSpanish[1]) {
      const uint32_t rival = kGreatSpanish[me == kGreatSpanish[0] ? 1 : 0];
      const auto other = std::find_if(clubs.begin(), clubs.end(), [&](uint32_t t) { return number(t) == rival; });
      if (other != clubs.end()) tell(267, man, {us, team(*other)});
    } else if (great(club.handle)) {
      tell(268, man, {coach, us, name_of(w, *man), continental()});
    } else if (own <= 3) {
      uint32_t first = 0;
      for (const uint32_t t : clubs) if (great(t) && (first == 0 || place(t) < place(first))) first = t;
      tell(269, man, {team(first), continental(), coach});
    }
  }
  void top_division(uint32_t own) {
    const auto man = best(true), star = best(false);
    const auto first = at(1), second = at(2);
    if (std::abs(strength(1) - strength(2)) < 3) {
      if (own <= 2) { if (first && second) tell(272, star, {team(*first), team(*second), coach}); return; }
      if (own <= 4) return tell(273, man, {competition, coach, us});
    } else {
      if (own == 1 && man) return tell(270, man, {coach, us, name_of(w, *man)});
      if (own <= 4) { if (first) tell(271, star, {team(*first), coach, us}); return; }
    }
    const World::RegWords* r = reg_of(w, league);
    const bool drops = r && r->below != -1 && r->below != 0xFFFF;
    tell(drops && uint32_t(clubs.size()) - 5 <= own ? 274 : 275, man, {us, coach});
  }
  void second_division(uint32_t own) {
    const auto man = best(true);
    if (!man) return;
    if (promotion_playoff(w, league) != 0xFFFF) {
      if (own <= 3) return tell(277, man, {us, coach});
      if (own <= 8) return tell(278, man, {coach, us});
    } else if (own <= 4) {
      constexpr int kLeague = 1;
      const int upper = country_regulation(w, league, kLeague);
      if (upper != 0xFFFF) tell(276, man, {us, {Kind::Competition, uint64_t(upper)}, name_of(w, *man), coach});
      return;
    }
    tell(279, man, {us, coach});
  }
};

}  // namespace

void news_preview(NewsPass& n) {
  constexpr int kFirstYear = 2020;
  const World& w = n.w;
  if (date_year(w.date) != kFirstYear || !has_date(n.last_stop)) return;
  const bool summer = icc_eligible(w, n.t.competitions, w.manager_club);
  std::optional<uint32_t> over;
  for (const Match& m : w.matches)
    if ((summer ? m.reg == 105 || m.reg == 107 : m.reg == 106) && date_year(m.date) == kFirstYear && (!over || date_before(*over, m.date))) over = m.date;
  if (!over || !date_before(*over, w.date) || date_before(*over, n.last_stop)) return;
  const int league = first_league_regulation(w, w.manager_club);
  const World::RegWords* r = reg_of(w, league);
  const auto clubs = w.reg_teams.find(league);
  if (!r || clubs == w.reg_teams.end()) return;
  Preview p{n, w, *w.user_team(), league, {}, {Kind::Team, w.manager_club}, {Kind::Coach, 0}, {Kind::Competition, uint64_t(league)}};
  std::copy_if(clubs->second.begin(), clubs->second.end(), std::back_inserter(p.clubs), [](uint32_t t) { return t != pes::competition::kInvalidTeamHandle; });
  const uint32_t own = p.place(w.manager_club);
  const auto all = [&](const auto& great) {
    return std::all_of(great.begin(), great.end(), [&](uint32_t x) { return std::any_of(p.clubs.begin(), p.clubs.end(), [&](uint32_t t) { return Preview::number(t) == x; }); });
  };
  if (league == kEngland) { if (all(kGreatEnglish)) p.england(own); }
  else if (league == kSpain) { if (all(kGreatSpanish)) p.spain(own); }
  else if (r->division() == 1) p.top_division(own);
  else if (r->division() == 2) p.second_division(own);
}

}  // namespace pes::ml::detail

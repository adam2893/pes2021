// The stories of a match day, before the match (process::InfoNewsBeforeMatch). Not told yet: 17 (a semi-final), 31 (the second leg), 101 and 102
// (suspensions), 161 (a debut), 162 (the top scorer).
#include <algorithm>

#include "competition/derby.h"
#include "ml/award_view.h"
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
  std::vector<const Match*> over;
  for (const Match& m : w.matches)
    if (m.reg == reg && (m.home == team || m.away == team) && m.date < w.date && (m.played || m.recorded)) over.push_back(&m);
  std::stable_sort(over.begin(), over.end(), [](const Match* a, const Match* b) { return a->date > b->date; });
  int n = 0;
  for (const Match* m : over) {
    if (!(m->home == team ? m->home_goals > m->away_goals : m->away_goals > m->home_goals)) break;
    ++n;
  }
  return n;
}

}  // namespace

void news_before_match(NewsPass& n) {
  const World& w = n.w;
  const Match* today = nullptr;
  for (const Match& m : w.matches)
    if (m.date == w.date && !m.played && !m.recorded && (m.home == w.manager_club || m.away == w.manager_club)) { today = &m; break; }
  if (!today || today->reg == kFriendly || today->reg == kPractice) return;
  const uint32_t own = w.manager_club, opponent = today->home == own ? today->away : today->home;
  const TextValue us{Kind::Team, own}, them{Kind::Team, opponent}, coach{Kind::Coach, 0};
  const auto name = [&](uint32_t player) { return TextValue{Kind::Player, squad_ref(w, player)}; };
  // `man` is who speaks or is spoken of; his picture stands beside the story.
  const auto about = [&](NewsItem& i, std::optional<uint32_t> man) {
    i.team = own;
    i.other_team = opponent;
    i.reg = today->reg;
    if (man) i.player = *man;
  };

  if (is_favourite(w, n.t, own, opponent)) {
    about(n.tell(9, 0, {them}, {them, coach}), {});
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
        if (*variant == 1) about(n.tell(15, 1, {them}, {coach, them}), {});
        else both(n.tell(15, *variant, {}, {us, them}));
      }
      if (man) if (const auto variant = n.draw_variant(16)) both(n.tell(16, *variant, {}, {us, name(*man), them}));
    }
  }
  if (n.rng.below(100) < 20) about(n.tell(32, 0, {them}, {us, coach, them}), {});
  if (const auto variant = n.draw_variant(33))
    if (const auto man = n.speaker(own, 11)) about(n.tell(33, *variant, {them}, {us, name(*man), them}), man);
}

}  // namespace pes::ml::detail

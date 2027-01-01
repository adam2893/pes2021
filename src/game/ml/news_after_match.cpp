// The stories of his match just over, for the club or the nation (process::InfoNewsAfterMatch). Told: derbies and rivals 34, 35, 42, 43, 48, 49 (0x141284580),
// runs in a league 36, 37, 44, 45, 50, 164 (0x141288240), knockout rounds 38 to 40, 46, 51, 193, 194 (0x141281830), the result 47 and 52 (0x1412838D0).
// Not told yet: 41 (the match's own course, 0x14128FF00), 287 to 290 and 315 to 319: they read a summary only the match engine writes (EditData +0x181C570);
// 222 to 236 and 256 to 262.
#include <algorithm>
#include <array>

#include "competition/derby.h"
#include "ml/award_view.h"
#include "ml/career_texts.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/regulation_queries.h"
#include "ml/scenes.h"
#include "ml/season_build.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

enum Outcome { kWon = 0, kLost = 1, kDrawn = 2, kNotPlayed = 3 };
constexpr int kFirstLeg = 0, kSecondLeg = 1, kSingle = 2;

struct Over {
  NewsPass& n;
  const World& w;
  const Match& m;
  int side;                 // his
  uint32_t own, opponent;
  TextValue us, them, competition, coach{Kind::Coach, 0};

  TextValue name(uint32_t player) const { return name_of(w, player); }
  int goals(int of) const { return of == 0 ? m.goals.home + m.goals.et_home : m.goals.away + m.goals.et_away; }
  bool is_knockout() const { const auto r = w.reg_words.find(m.reg); return r != w.reg_words.end() && r->second.type == 3; }
  void about(NewsItem& i, std::optional<uint32_t> man, std::optional<uint32_t> second = {}) const {
    i.team = own;
    i.other_team = opponent;
    i.reg = m.reg;
    if (man) i.player = *man;
    if (second) i.other_player = *second;
  }
  // Story, a variant by chance, with "<team>'s <player>" in its text; none when nobody of his played long enough.
  void interview(int story, std::vector<TextValue> title, uint32_t best = 11) const {
    const auto variant = n.draw_variant(story);
    if (const auto man = n.speaker(own, best, &m); man && variant) about(n.tell(story, *variant, std::move(title), {us, name(*man)}), man);
  }
};

void derby(const Over& o) {
  constexpr uint32_t kBest = 3;
  const auto relation = pes::competition::get_relation(o.n.t.competitions.derbies, o.own, o.opponent);
  const bool derby = relation && relation->kind == 0, rivalry = (relation && relation->kind == 1) || is_rival(o.w, o.own, o.opponent);
  if (!derby && !rivalry) return;
  int outcome = team_match_outcome(o.w, int(o.m.record), o.own).value_or(kNotPlayed);
  if (outcome == kNotPlayed) outcome = match_record_outcome(o.m, o.side);
  // Two of his men stand beside a win or a defeat, the first one speaks.
  const auto two = [&](int story, TextValue title) {
    const auto variant = o.n.draw_variant(story);
    const auto man = o.n.speaker(o.own, kBest, &o.m);
    if (!variant || !man) return;
    const auto second = o.n.speaker(o.own, kBest, &o.m, *man);
    NewsItem& i = o.n.tell(story, *variant, {title}, {o.us, o.name(*man)});
    if (story == 43 && *variant == 4) i.quote.values = {o.us};
    o.about(i, man, second);
  };
  for (const bool of_derby : {true, false}) {
    if (!(of_derby ? derby : rivalry)) continue;
    if (outcome == kWon) two(of_derby ? 34 : 35, of_derby ? o.us : o.them);
    if (outcome == kLost) two(of_derby ? 42 : 43, o.them);
    if (outcome == kDrawn) o.interview(of_derby ? 48 : 49, {o.us}, kBest);
  }
}

// His matches of the season before this one with one outcome in a row, and how many he has gone without a win with this one.
struct Form { int wins = 0, defeats = 0, without_win = 0; bool dry = false; };
Form form_of(const Over& o) {
  const std::vector<int> r = results_of(o.w, -1, o.own);   // the latest first
  Form f;
  for (size_t i = 1; i < r.size() && r[i] == kWon; ++i) ++f.wins;
  for (size_t i = 1; i < r.size() && r[i] == kLost; ++i) ++f.defeats;
  while (size_t(f.without_win) < r.size() && r[size_t(f.without_win)] != kWon) ++f.without_win;
  f.dry = f.without_win >= 3;
  return f;
}

// The scenes 48 and 49 of series 7 speak of the same.
bool drought_scene_shown(const NewsPass& n) {
  for (size_t id = 0; id < n.w.scenes.size() && id < n.t.scenes.rows.size(); ++id)
    if (n.t.scenes.rows[id].series == 7 && (n.w.scenes[id].state == SceneRecord::Shown || n.w.scenes[id].state == SceneRecord::Repeated)) return id == 48 || id == 49;
  return false;
}

void runs(const Over& o) {
  if (!view::is_plain_league(o.w, o.m.reg)) return;
  NewsPass& n = o.n;
  const Form f = form_of(o);
  const int outcome = match_record_outcome(o.m, o.side);
  const auto man = n.speaker(o.own, 11, &o.m);
  if (!man) return;
  const TextValue dry{Kind::Number, uint64_t(f.without_win)};
  const auto tell = [&](int story, int variant) {
    std::vector<TextValue> title, body{o.us, o.name(*man)};
    switch (story) {
      case 36: title = {o.us}; if (variant == 4) body = {o.coach}; break;   // the original puts the team where its English text wants the number of wins
      case 37: title = {{Kind::Number, uint64_t(f.defeats)}}; if (variant == 3) body = {o.coach}; break;
      case 44: if (variant == 0) title = {o.us}; else body = {o.coach}; break;
      case 45: title = {o.us}; break;
      case 50: title = {o.us}; if (variant < 2) title.push_back({Kind::Number, uint64_t(f.wins)}); else body = {o.us, dry, o.coach}; break;
      case 164: if (variant == 0) title = {o.us}, body = {dry, o.us}; else body = {o.us, o.coach}; break;
    }
    o.about(n.tell(story, variant, std::move(title), std::move(body)), man);
  };
  const auto drawn = [&](int story) { if (const auto v = n.draw_variant(story)) tell(story, *v); };
  if (outcome == kWon) {
    if (f.wins >= 2) drawn(36);
    else if (f.defeats >= 3) drawn(37);
  } else if (outcome == kLost) {
    if (f.defeats > 0 && !f.dry) drawn(44);
    else if (f.defeats > 0) {
      const int k = std::min(int(n.rng.below(100)) / 14, 6);
      if (k < 5) tell(44, k); else tell(164, k - 5);
    } else if (f.dry) drawn(164);
    else if (f.wins >= 3) drawn(45);
  } else if (outcome == kDrawn && !drought_scene_shown(n)) {
    if (f.wins >= 3) tell(50, int(n.rng.below(2)));
    else if (f.dry) tell(50, int(n.rng.below(2)) + 2);
  }
}

void knockout(const Over& o) {
  constexpr int kQuarterFinal = 51, kSemiFinal = 52, kFinal = 53;
  if (!o.is_knockout()) return;
  NewsPass& n = o.n;
  const int leg = o.m.rules.leg, of_match = match_record_outcome(o.m, o.side);
  int outcome = team_match_outcome(o.w, int(o.m.record), o.own).value_or(kNotPlayed);
  if (outcome == kNotPlayed) outcome = of_match;
  const TextValue round{Kind::Round, uint64_t(uint32_t(o.m.reg)) | uint64_t(round_text(o.w, o.m, false).text) << 32};
  const auto man = n.speaker(o.own, 11, &o.m);
  if (outcome == kWon) {
    if (leg == kFirstLeg) return o.about(n.tell(38, 0, {round}, {o.us, round}), man);
    if (o.m.round == kQuarterFinal) return o.about(n.tell(39, 0, {o.competition}, {o.us, o.competition}), man);
    if (o.m.round == kSemiFinal) {
      uint32_t other = pes::competition::kInvalidTeamHandle;
      for (const Match& f : o.w.matches) if (f.reg == o.m.reg && f.round == kFinal) { other = f.home == o.own ? f.away : f.home; break; }
      return o.about(n.tell(40, 0, {o.competition}, {o.us, o.competition, {Kind::Team, other}}), man);
    }
    if (leg == kSecondLeg && of_match == kLost) o.interview(193, {});
    if (leg == kSecondLeg && of_match == kDrawn) o.interview(194, {});
  } else if (leg == kFirstLeg && outcome == kLost) {
    o.interview(46, {round});
  } else if (leg == kFirstLeg && outcome == kDrawn) {
    o.interview(51, {o.us});
  }
}

void result(const Over& o) {
  if (o.m.goals.pen_home != 0 || o.m.goals.pen_away != 0) return;
  NewsPass& n = o.n;
  int outcome = team_match_outcome(o.w, int(o.m.record), o.own).value_or(kNotPlayed);
  if (outcome == kNotPlayed) outcome = match_record_outcome(o.m, o.side);
  const bool neutral = match_venue_needed(o.w, o.m), second = o.m.rules.leg == kSecondLeg;
  const auto number = [](int v) { return TextValue{Kind::Number, uint64_t(v)}; };
  const TextValue home = o.side == 0 ? o.us : o.them, away = o.side == 0 ? o.them : o.us;
  const std::vector<TextValue> score{home, number(o.goals(0)), number(o.goals(1)), away};
  const int against = o.goals(1 - o.side);
  if (outcome == kLost) {
    const auto man = n.speaker(o.own, 11, &o.m);
    if (!man) return;
    if (against >= o.goals(o.side) + 2 || neutral || second) {
      const int chance = int(n.rng.below(100));
      const int variant = chance < 25 && !second ? 0 : chance < 50 ? 1 : chance < 75 && !second ? 2 : 3;
      o.about(n.tell(47, variant, score, {o.us, o.name(*man)}), man);
    } else {
      o.about(n.tell(47, 4, {o.them}, {o.competition, o.us, number(o.goals(0)), number(o.goals(1))}), man);
    }
  } else if (outcome == kDrawn) {
    if ((against >= 2 || neutral) && !o.is_knockout()) o.interview(52, score);
  }
}

}  // namespace

void news_after_match(NewsPass& n) {
  constexpr int kFriendly = 103, kPractice = 58;
  const World& w = n.w;
  const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.record == w.job.last_match && (x.played || x.recorded); });
  if (w.job.last_match == 0xFFFF || m == w.matches.end()) return;
  const auto his = [&](uint32_t team) { return team == w.manager_club || team == w.national_job; };
  if (!his(m->home) && !his(m->away)) return;
  const int side = his(m->home) ? 0 : 1;
  const uint32_t own = side == 0 ? m->home : m->away, opponent = side == 0 ? m->away : m->home;
  const Over o{n, w, *m, side, own, opponent, {Kind::Team, own}, {Kind::Team, opponent}, {Kind::Competition, uint64_t(m->reg)}};
  const bool counts = m->reg != kFriendly && m->reg != kPractice;
  if (counts) derby(o), runs(o);
  knockout(o);
  if (counts) result(o);
}

}  // namespace pes::ml::detail

#include "ml/played_match.h"

#include <algorithm>
#include <stdexcept>

#include "ml/career_view.h"
#include "ml/exhibition_sides.h"
#include "ml/match_exchange.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/morale.h"
#include "ml/popularity_awards.h"
#include "ml/regulation_queries.h"
#include "ml/user_dev_pass.h"
#include "ml/user_training.h"
#include "team/condition.h"
#include "team/injury.h"

namespace pes::ml {
namespace {

bool open_match_of_his(const World& w, const Match& m) {
  if (w.job.dismissed || m.date != w.date || m.played) return false;
  const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
  return h && a && (h->user || a->user);
}

// Our design: one number out of the generator's state and the match, so that the same career plays the same match again. Nothing is drawn.
uint64_t match_seed(const pes::competition::Xorshift128& rng, const Match& m) {
  uint64_t h = 0xCBF29CE484222325;
  for (const uint32_t v : {rng.s[0], rng.s[1], rng.s[2], rng.s[3], m.date, m.record}) h = (h ^ v) * 0x100000001B3;
  return h;
}

}  // namespace

const Match* match_of_today(const World& w) {
  for (const Match* m : detail::todays_matches(const_cast<World&>(w))) if (open_match_of_his(w, *m)) return m;
  return nullptr;
}

PlayedMatch play_match_of_his(World& w, const MlTables& t, const Match& m, const pes::competition::Xorshift128& rng, const MlOptions& opt, std::vector<std::string>* issues) {
  exhibition_side_match(w, t, m, issues);
  const pes::match::Setup setup = match_setup(w, t.development, m, match_seed(rng, m));
  PlayedMatch p{m.record, opt.play_match(setup)};
  if (const std::string fault = pes::match::report_fault(setup, p.report); !fault.empty()) throw std::invalid_argument("the match report is refused: " + fault);
  return p;
}

std::vector<PlayedMatch> play_matches_of_today(World& w, const MlTables& t, const pes::competition::Xorshift128& rng, const MlOptions& opt, std::vector<std::string>* issues) {
  std::vector<PlayedMatch> all;
  for (const Match* m : detail::todays_matches(w))
    if (open_match_of_his(w, *m)) all.push_back(play_match_of_his(w, t, *m, rng, opt, issues));
  return all;
}

std::optional<MatchInjury> match_injury(const pes::match::Harm& h, int resistance, int injured, pes::competition::Xorshift128& rng) {
  const auto draw = [&](int chance, uint32_t spread, uint32_t message) -> std::optional<MatchInjury> {
    if (int(rng.below(100)) >= chance) return std::nullopt;
    return MatchInjury{int(rng.below(spread)) + 7, message};
  };
  if (h.injured) {
    // The length of the other kinds is a draw from a bell curve between 7 and 239 days (0x141587180, read, not built).
    if (h.kind != 3) throw std::invalid_argument("match_injury: an injury whose length cannot be drawn yet");
    return draw(10 * (9 - resistance), 13, msg::kInjuryMatchLight);
  }
  if (h.left_hurt) return draw(10 * (9 - resistance), 6, msg::kInjuryMatch);
  if (h.first_mark) return draw(10 * (3 - resistance), 6, msg::kInjuryMatch);
  if (h.second_mark) return draw(10 * (3 - resistance), 6, msg::kInjuryMatchSecond);
  return draw(-10 * resistance - int(h.strain * -50.0f) - 3 * injured, 6, msg::kInjuryMatch);
}

void apply_played_match(World& w, const MlTables& t, Match& m, const pes::match::Report& r, pes::competition::Xorshift128& rng) {
  store_report(w, m, r);
  for (size_t side = 0; side < 2; ++side) {
    const Team& team = *w.team_of(side == 0 ? m.home : m.away);
    for (const uint32_t idx : team.roster) {
      Player& p = w.players[idx];
      const auto& entries = r.players[side];
      const auto e = std::find_if(entries.begin(), entries.end(), [&](const pes::match::ReportPlayer& x) { return x.player == idx; });
      const bool played = e != entries.end() && e->played;
      after_match_morale(w, t, idx, played, w.mode.kind != World::Mode::Kind::career || on_loan(p) ? -1 : int(rng.below(99)));
      after_match_loan(w, m, team, idx, played);
      if (!played) continue;
      add_popularity(p, 1);
      if (team.national) detail::add_cap(p);
      if (!team.user) continue;
      if (w.mode.tires()) p.stamina = pes::team::post_match_stamina(p.stamina, std::max(e->minutes, 1), w.dev[idx].f[0] == 0);
      if (!e->harm || !w.mode.hurts()) continue;  // the match does not know: no draw
      const int injured = int(std::count_if(team.roster.begin(), team.roster.end(), [&](uint32_t o) { return o != idx && w.players[o].days_out != 0; }));
      const auto hurt = match_injury(*e->harm, w.dev[idx].f[0x29], injured, rng);
      if (!hurt) continue;
      p.days_out = hurt->days;
      World::Message n = player_message(w, msg::kInjury, idx);
      n.w28 = uint16_t(hurt->message == msg::kInjuryMatchLight ? (hurt->days < 14 ? 4 : 5) : pes::team::injury_type(hurt->days, rng));
      n.team = team.handle;
      n.w2c = n.date = w.date;
      n.w30 = uint16_t(m.reg);
      post_message(w, n);
      n.id = hurt->message;
      post_message(w, n);
    }
  }
}

void training_after_match(World& w, const Match& m, std::vector<std::string>* issues) {
  const Team* club = w.user_team();
  if (!club || !m.has_result || (m.home != club->handle && m.away != club->handle)) return;
  const int result = match_record_result(m);  // 1 home, 2 away
  const bool won = result == (m.home == club->handle ? 1 : 2);
  std::vector<std::pair<World::TrainingEntry*, int>> no_role;  // and his rating
  int best = 0;
  for (const uint32_t idx : club->roster) {
    const Match::ResultEntry* line = nullptr;
    for (const auto& side : m.result)
      for (const auto& e : side) if (!line && view::player_of(e.ref) == idx) line = &e;
    World::TrainingEntry* own = line ? const_cast<World::TrainingEntry*>(find_training_entry(w, idx)) : nullptr;
    if (!own) continue;
    if (line->played && won) add_progress(w, idx, 1);
    own->appearances += line->played;
    own->since_phase += line->played;
    if (w.dev[idx].phase != 0) continue;
    no_role.push_back({own, line->rating});
    best = std::max(best, int(line->rating));
  }
  for (const auto& [own, rating] : no_role) own->top_ratings += rating == best;
  if (w.training_hold_key >> 32 != 0 && issues) issues->push_back("training_after_match: the role kept for a player (training_hold_key) is not given");
}

void squad_use_after_match(World& w) {
  constexpr int kNoMark = 20;
  const Team* club = w.user_team();
  if (!club) return;
  for (const Match& m : w.matches) {
    if (m.date != w.date || !m.has_result || (m.home != club->handle && m.away != club->handle) || m.reg == 103) continue;
    if (const World::RegWords* r = reg_of(w, m.reg); !r || r->w230) continue;
    std::erase_if(w.squad_use, [&](const World::SquadUse& u) { return std::ranges::find(club->roster, u.player) == club->roster.end(); });
    const auto& lines = m.result[m.home == club->handle ? 0 : 1];
    for (const uint32_t player : club->roster) {
      auto row = std::ranges::find(w.squad_use, player, &World::SquadUse::player);
      if (row == w.squad_use.end()) row = w.squad_use.insert(row, World::SquadUse{player});
      ++row->matches[0];
      const auto line = std::ranges::find_if(lines, [&](const Match::ResultEntry& e) { return e.played && view::player_of(e.ref) == player; });
      if (line == lines.end()) continue;
      ++row->played[0];
      if (line->rating > kNoMark) ++row->rated[0], row->marks[0] = uint16_t(std::min(row->marks[0] + line->rating, 0xFFFF));
    }
  }
}

void squad_use_new_season(World& w) {
  for (World::SquadUse& u : w.squad_use) u.matches = {0, u.matches[0]}, u.played = {0, u.played[0]}, u.rated = {0, u.rated[0]}, u.marks = {0, u.marks[0]};
}

}  // namespace pes::ml

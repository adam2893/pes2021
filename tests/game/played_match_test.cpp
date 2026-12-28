// The manager's match played outside the career (ml/played_match.h) in a career built from the game's files. A report that is wrong in any way, or a match
// that fails, leaves the career byte for byte as it was; a good one is taken once and does to it what the original does after a played match; the same
// career gives the same match again, also after it was saved and loaded on the day of the match. Skips (77) without PES_DATA.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

#include "match/stand_in.h"
#include "ml/career.h"
#include "ml/career_view.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/played_match.h"
#include "ml/scenes.h"
#include "ml/user_training.h"
#include "ml/world_save.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes::ml;
using pes::match::Report;
using pes::match::Setup;

static int bad = 0;
static void expect(bool ok, const std::string& what) {
  if (!ok) ++bad, std::printf("FAIL %s\n", what.c_str());
}
static constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;
static uint64_t mark(const Career& c) { return session_fingerprint(c.world, c.rng, c.alt); }

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  MlTables t = pes::platform::read_ml_tables(exe);
  t.competitions.grounds = pes::platform::read_grounds(data);
  pes::platform::CareerSettings settings;
  settings.coach = 136021;
  const auto built = pes::platform::construct_world(vfs, exe, 101, 0x049DA7B3u, World{}, settings);
  if (!built.ok() || !built.s0) { std::printf("the career was not created\n"); return 1; }
  Career c;
  c.world = built.world;
  c.rng.s = built.rng.s;
  c.alt = pes::competition::XorshiftAlt::from_seed(7);
  int asked = 0;
  std::optional<Setup> setup;
  const auto stand_in = [&](const Setup& s) { ++asked; setup = s; return pes::match::stand_in_match(s, t.development.rating); };
  c.play_match = stand_in;
  career_loaded(c.world, t, played_options(c));

  // To the next stop; scenes get their first answer, because a career with an open one cannot be saved.
  const auto go_on = [&] {
    const int steps = career_next(c, t, kFar).steps;
    for (int id; (id = career_scene(c, t)) >= 0;) close_scene(c.world, t, scene_asks(t.scenes, id) ? std::optional<int>(0) : std::nullopt, c.rng);
    return steps != 0;
  };
  const Match* m = nullptr;  // his first league match, on its day
  for (int k = 0; k < 200 && !m && go_on(); ++k)
    if (const Match* x = match_of_today(c.world); x && view::manager_view(c.world).league == x->reg) m = x;
  if (!m) { std::printf("no league match found\n"); return 1; }
  const uint32_t record = m->record, date = m->date;
  const uint64_t before = mark(c);

  // What the match is given: this match, the career's elevens, a ground.
  const Career kept = c;
  asked = 0;
  go_on();
  expect(asked == 1 && setup && setup->match == pes::match::MatchId{record, date}, "the match of the day is asked for");
  const uint64_t after = mark(c);
  const Setup given = *setup;
  for (size_t side = 0; side < 2; ++side) {
    const Team& team = *kept.world.team_of(given.sides[side].team);
    expect(given.sides[side].managed == team.user, "the manager's side");
    if (team.user)
      for (size_t k = 0; k < 11; ++k) expect(given.sides[side].squad.at(size_t(given.sides[side].places[k])).player == team.roster[team.slots[k]], "his eleven, place " + std::to_string(k));
  }
  expect(given.stadium == kept.world.team_of(given.sides[0].team)->stadium && given.stadium > 0, "a league match is played on the home team's ground");

  // The same again, and once more from a save made on the day.
  c = kept;
  asked = 0;
  go_on();
  expect(asked == 1 && mark(c) == after, "the same career plays the same match");
  WorldSave s = load_world(save_session(kept.world, kept.rng, &kept.alt));
  c.world = std::move(s.world), c.rng = *s.rng, c.alt = *s.alt;
  go_on();
  expect(mark(c) == after, "the same after save and load on the day of the match");

  // Wrong reports and failures.
  int refused = 0;
  const auto unchanged = [&](const std::string& what, const std::function<void(Report&)>& change) {
    c = kept;
    c.play_match = [&](const Setup& x) { Report r = pes::match::stand_in_match(x, t.development.rating); change(r); return r; };
    std::string why;
    try { career_next(c, t, kFar); } catch (const std::exception& e) { why = e.what(); }
    expect(!why.empty() && mark(c) == before && match_of_today(c.world) && match_of_today(c.world)->record == record, what + ": " + (why.empty() ? "taken" : why));
    ++refused;
  };
  unchanged("another match", [](Report& r) { ++r.match.record; });
  unchanged("another day", [](Report& r) { ++r.match.date; });
  unchanged("another version", [](Report& r) { ++r.version; });
  unchanged("broken off", [](Report& r) { r.finished = false; });
  unchanged("sides exchanged", [](Report& r) { std::swap(r.players[0], r.players[1]); });
  unchanged("a player twice", [](Report& r) { r.players[0][1].player = r.players[0][2].player; });
  unchanged("a player unknown", [](Report& r) { r.players[1][1].player = 0xFFFFFF; });
  unchanged("a goal too many", [](Report& r) { ++r.goals.home; });
  unchanged("extra time in a league", [](Report& r) { r.goals.et_home = 1; });
  unchanged("a list that does not fit", [](Report& r) { r.goal_list.emplace(size_t(r.goals.home + r.goals.away + 1)); });
  unchanged("an injury of unknown length", [](Report& r) { r.players[0][1].harm = pes::match::Harm{.injured = true, .kind = 2}; });
  unchanged("the match fails", [](Report&) { throw std::runtime_error("the match engine stopped"); });

  // A good one, step by step: the record, table, fitness by minutes, appearances, progress after a win, the best rating, popularity.
  c = kept;
  asked = 0;
  const uint32_t club = c.world.manager_club;
  const size_t his = given.sides[0].managed ? 0 : 1;
  c.play_match = [&](const Setup& x) {
    ++asked;
    Report r = pes::match::stand_in_match(x, t.development.rating);
    // 3:0 for him; one of his plays ten minutes only and one is hurt in the lighter way, which without luck passes: 30 in 100 of a resistance of 2.
    r.goals = {};
    (his == 0 ? r.goals.home : r.goals.away) = 3;
    for (auto& side : r.players) for (auto& p : side) p.goals = p.assists = 0, p.rating = 60;
    r.players[his][10].goals = 3, r.players[his][10].rating = 90;
    r.players[his][5].minutes = 10;
    r.players[his][4].minutes = 90;
    for (auto& p : r.players[his]) p.harm = pes::match::Harm{};
    r.players[his][6].harm->injured = true, r.players[his][6].harm->kind = 3;
    r.players[his][7].harm->left_hurt = true;
    return r;
  };
  std::map<uint32_t, World::TrainingEntry> entry_before;
  for (const uint32_t i : c.world.user_team()->roster) if (const auto* e = find_training_entry(c.world, i)) entry_before[i] = *e;
  // The day step alone: what happens on later days does not belong to the match.
  DayReport day;
  MlOptions o = played_options(c);
  Career one = c;
  run_day(one.world, t, one.rng, &day, o);
  const auto now = std::find_if(one.world.matches.begin(), one.world.matches.end(), [&](const Match& x) { return x.record == record && x.date == date; });
  expect(now != one.world.matches.end() && now->played && now->has_result && (his == 0 ? now->home_goals : now->away_goals) == 3 && match_record_result(*now) == (his == 0 ? 1 : 2), "the result is in the record");
  expect(asked == 1 && !match_of_today(one.world), "a match with a result is not asked for again");
  const auto who = [&](size_t k) { return given.sides[his].squad[size_t(given.sides[his].places[k])].player; };
  size_t steps = 0;
  for (size_t k = 0; k < 11; ++k) {
    const auto* e = find_training_entry(one.world, who(k));
    if (!e || !entry_before.count(who(k))) continue;
    ++steps;
    expect(e->appearances == entry_before[who(k)].appearances + 1, "one appearance more, place " + std::to_string(k));
  }
  expect(steps == 11, "all eleven have a training entry");
  int best = 0;
  for (const auto& [i, was] : entry_before) if (const auto* e = find_training_entry(one.world, i)) best += e->top_ratings - was.top_ratings;
  expect(best == (kept.world.dev[who(10)].phase == 0 ? 1 : best), "the best rating counts for one player: " + std::to_string(best));
  const int long_loss = kept.world.players[who(4)].stamina - one.world.players[who(4)].stamina, short_loss = kept.world.players[who(5)].stamina - one.world.players[who(5)].stamina;
  std::printf("stamina lost: %d in 90 minutes, %d in ten\n", long_loss, short_loss);
  expect(short_loss < long_loss, "ten minutes tire less than ninety");

  // Injuries: over many careers that differ in the generator only, both kinds happen, with both messages, and nobody without a mark is hurt.
  int light = 0, mark_hurt = 0, others = 0, silent = 0;
  constexpr int kTries = 60;
  for (int k = 0; k < kTries; ++k) {
    Career x = kept;
    x.play_match = c.play_match;
    x.rng.s[0] ^= uint32_t(k * 2654435761u);
    Match& y = *std::find_if(x.world.matches.begin(), x.world.matches.end(), [&](const Match& z) { return z.record == record && z.date == date; });
    const Setup same = given;
    apply_played_match(x.world, t, y, x.play_match(same), x.rng);
    for (const uint32_t i : x.world.user_team()->roster) {
      const int days = x.world.players[i].days_out;
      if (days == 0 || kept.world.players[i].days_out != 0) continue;
      const uint32_t id = i == who(6) ? msg::kInjuryMatchLight : msg::kInjuryMatch;
      ++(i == who(6) ? light : i == who(7) ? mark_hurt : others);
      const auto told = [&](uint32_t which) { return std::any_of(x.world.messages.begin(), x.world.messages.end(), [&](const World::Message& n) { return n.id == which && n.date == x.world.date && view::player_of(n.a) == i; }); };
      silent += !told(msg::kInjury) || !told(id);
    }
  }
  std::printf("%d of %d hurt in the lighter way, %d with a mark, %d without\n", light, kTries, mark_hurt, others);
  expect(light > kTries / 3 && mark_hurt > kTries / 3 && light < kTries && mark_hurt < kTries && others == 0 && silent == 0, "injuries and their messages (" + std::to_string(silent) + " silent)");

  // Without a function the day step simulates as before, and a dismissed manager has no match.
  c = kept;
  c.play_match = nullptr;
  asked = 0;
  go_on();
  expect(asked == 0 && mark(c) != before, "without a function the day step plays the match itself");
  c = kept;
  c.world.job.dismissed = true;
  expect(!match_of_today(c.world), "a dismissed manager has no match");
  (void)club;
  std::printf("played match: %d wrong reports refused, %s\n", refused, bad ? "FAILED" : "ok");
  return bad ? 1 : 0;
}

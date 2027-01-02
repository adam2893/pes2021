// The story scenes' frame (ml/scenes.h): the season reset, one pass over the 205 conditions, and what a scene leaves behind (followers, the point
// factor, morale, a new season objective). The conditions are in scene_tests.cpp. Read 2026-12-24 (IDA), FINDINGS "S1d packages E and F".
#include "ml/scenes.h"

#include <algorithm>

#include "ml/manager_posts.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/messages.h"
#include "ml/objectives_internal.h"
#include "ml/regulation_queries.h"
#include "scout/club_plan.h"

namespace pes::ml {

namespace {

constexpr int kSummerTournamentLine = 37, kEveryDayLine = 38;  // series whose scenes stay open when shown

bool objective_scene(int id) { return id >= 7 && id <= 15; }

void add_morale(World& w, uint64_t ref, int32_t delta) {  // Player_AddMorale: 0..100
  const uint32_t player = uint32_t(ref & 0xFFFF);
  if (ref >> 32 == 0 || player >= w.players.size()) return;
  detail::set_morale(w.players[player], std::clamp(w.players[player].morale + delta, 0, 100));
}

void add_points(World& w, int32_t delta) { w.followers.point_factor = uint8_t(std::clamp(int32_t(w.followers.point_factor) + delta, 0, 100)); }

// Club_Followers_AddPercent
void add_followers_percent(World& w, float percent, uint64_t player, uint32_t team) {
  followers_add(w, int32_t(float(w.followers.total) * (percent * 0.01f)), player, team);
}

// OwnerObjective_AssignSeason (0x140FB6C60): the active objectives end, and every pair of the key whose ids the club's tier offers starts today.
// `place`: the table place keys 4 and 5 ask for, as the record's byte (0xFF without one, of which 6 bits are kept, as in the game).
void assign_season(World& w, const MlTables& t, int key, uint32_t place = 0) {
  for (OwnerObjective& r : w.objectives)
    if (r.state == OwnerObjective::Active && r.flag == 0) reset_objective(r);
  const Team* club = detail::club_job_team(w);
  const ObjectiveMatch none;
  const ObjectiveContext c{w, t, none, w.date, club ? club->handle : 0xFFFFFFFFu, nullptr};
  uint32_t reg = 0xFFFF;
  if (key == 1 || key == 3)
    for (const auto& [kind, cup] : {std::pair{2, 4u}, {3, 6u}, {5, 10u}, {8, 16u}})
      if (detail::in_category(c, {kind})) { reg = cup; break; }
  const std::vector<int> offered = objective_tier_list(w);
  const auto has = [&](int id) { return std::find(offered.begin(), offered.end(), id) != offered.end(); };
  for (const auto& pair : t.finance.owner_pairs) {
    if (pair.key != key || !has(pair.id1) || (pair.id2 != 0 && !has(pair.id2))) continue;
    for (int id : {pair.id1, pair.id2}) {
      if (id <= 0 || size_t(id) >= w.objectives.size()) continue;
      OwnerObjective& r = w.objectives[size_t(id)];
      if (r.state == 4) continue;
      r.state = OwnerObjective::Active;
      r.started = w.date;
      r.reg = uint16_t(reg);
      r.team = 0xFFFFFFFFu;
      r.squad_ref = 0xFFFF;
      r.news = (r.news & ~0xFC0u) | (place & 0x3F) << 6;
      r.bits |= 1;
    }
  }
}

// ScenarioPostProcess of the objective scenes (0x140FA9BC0..0x140FAA300): the key each answer asks for; at mid-season one key for any answer.
void change_objective(World& w, const MlTables& t, int id, SceneRecord& r) {
  struct Choice { int key, place; };  // place: which of the record's two places goes along, -1 none
  static constexpr Choice kStart[9][3] = {
      {{3, -1}, {1, -1}, {2, -1}}, {{2, -1}, {4, 0}, {3, -1}}, {{2, -1}, {4, 0}, {5, 1}},   {{4, 0}, {5, 1}, {2, -1}}, {{5, 0}, {5, 1}, {2, -1}},
      {{6, -1}, {9, -1}, {5, 0}},  {{10, -1}, {5, 0}, {4, 1}}, {{8, -1}, {7, -1}, {2, -1}}, {{5, 0}, {5, 1}, {2, -1}},
  };
  const auto apply = [&](Choice c) { assign_season(w, t, c.key, c.place < 0 ? 0 : r.places[size_t(c.place)]); };
  if (objective_scene(id)) {
    if (r.answer < 3) apply(kStart[id - 7][r.answer]);
    return;
  }
  switch (id) {
    case 17: apply({2, -1}); break;
    case 18:
    case 22:
    case 26: apply({5, 0}); break;
    case 19: apply({3, -1}); break;
    case 21: apply({10, -1}); break;
    case 23: apply({7, -1}); break;
    default: apply({9, -1}); break;  // 27
  }
  r.objective_changed = true;
}

// The effect of a closed scene: the ScenarioPostProcess class of its id (docs/s1d-scenes.tsv, column effect_fn), else the default 0x140F47350.
void apply_effect(World& w, const MlTables& t, int id, pes::competition::Xorshift128& rng) {
  if (scene_dismisses(id)) return dismiss_manager(w, t.development, rng);  // 0x140FAABC0
  SceneRecord& r = w.scenes[size_t(id)];
  const SceneTables::Effect& e = t.scenes.effects[size_t(id)];
  const size_t column = e.answers == 0 || r.answer > 2 ? 0 : r.answer;
  const uint64_t player = e.credit == 2 ? r.player : 0xFFFF;
  const uint32_t team = e.credit == 1 ? r.team : 0xFFFFFFFFu;
  switch (id) {
    case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15:
    case 17: case 18: case 19: case 21: case 22: case 23: case 26: case 27:
      change_objective(w, t, id, r);
      return;
    case 29: case 30: case 31: case 32: return;
    // 0x140FAA520 means to add his mean mark in the tournament as a percentage. The mean (0x140FAA350) skips the matches he is in and counts those
    // he is not in, whose fallback entry (record +0x244) is all zero: the game adds nothing.
    case 37: case 38: case 39: return;
    case 41:  // 0x140FAA5A0: a word for the new players, or for the first of them
      if (r.answer > 1) return;
      add_points(w, e.points[column]);
      if (r.answer == 1 && r.player >> 32 != 0)
        add_followers_percent(w, float(detail::rating_of(w, uint32_t(r.player & 0xFFFF), t.development)) * 0.05f, player, team);
      return;
    case 117:
    case 119:  // 0x140FAAB90
      if (r.answer != 1) add_points(w, e.points[column]);
      return;
    case 118:  // 0x140FAAA40: his morale, the squad's, or a promise to the fans
      if (r.answer == 0) add_morale(w, r.player, e.morale[0]);
      else if (r.answer == 1) {
        if (const Team* club = detail::club_job_team(w))
          for (uint32_t p : std::vector<uint32_t>(club->roster)) detail::set_morale(w.players[p], std::clamp(w.players[p].morale + e.morale[1], 0, 100));
      } else if (r.answer == 2) {
        add_points(w, e.points[2]);
        add_followers_percent(w, e.followers[2], player, team);
      }
      return;
    default: break;
  }
  if (e.type != 1) return;
  add_followers_percent(w, e.followers[column], player, team);
  add_points(w, e.points[column]);
  add_morale(w, r.player, e.morale[column]);
}

}  // namespace

void scenes_reset_season(World& w, const SceneTables& t) {
  if (!t.complete()) return;
  w.scenes.assign(kSceneCount, {});
  for (size_t id = 0; id < kSceneCount; ++id) w.scenes[id].state = t.rows[id].open ? SceneRecord::Open : SceneRecord::Locked;
}

// One pass of InfoEventML_ShowScenes: judges its scenes in id order and leaves the shown ones open.
static void judge_pass(World& w, const MlTables& t, int pass, SceneReport& rep) {
  if (w.scenes.size() != kSceneCount || !t.scenes.complete() || w.job.dismissed) return;
  const auto& rows = t.scenes.rows;
  const ObjectiveMatch match = objective_match_today(w);
  bool tournament_shown = false;
  for (int id = 0; id < int(kSceneCount); ++id) {
    const SceneTables::Row& row = rows[size_t(id)];
    if (row.pass != pass || w.scenes[size_t(id)].state != SceneRecord::Open) continue;
    SceneOutcome o = scene_test(w, t, match, id);
    if (o.unsupported) rep.unsupported.push_back("story scene " + std::to_string(id));
    if (!o.shown || (row.series == kSummerTournamentLine && tournament_shown)) continue;
    tournament_shown |= row.series == kSummerTournamentLine;
    if (o.message != 0) {
      World::Message m = new_message(o.message);
      if (o.message == msg::kSceneNews) m.w28 = uint16_t(id);
      post_message(w, m);
    }
    SceneRecord& r = w.scenes[size_t(id)] = o.record;
    r.date = w.date;
    const bool stays_open = row.series == kSummerTournamentLine || row.series == kEveryDayLine;
    if (!stays_open) {  // 0x140F464A0 and 0x140F463D0
      r.state = SceneRecord::Shown;
      for (size_t k = 0; k < kSceneCount; ++k) {
        if (rows[k].series == row.series && int(k) != id) w.scenes[k].state = SceneRecord::SiblingShown;
        if (rows[k].series == row.next) w.scenes[k].state = SceneRecord::Open;
      }
    }
    if (row.series == 0) {
      World::Message m = new_message(msg::kSceneNews);
      m.w28 = uint16_t(id);
      post_message(w, m);
    }
    rep.shown.push_back(id);
    // The event screen takes the scene that was judged last (0x140BA9370); the second pass has room for one scene, which a later one replaces.
    if (pass == 1) w.scene_wait.open.clear();
    w.scene_wait.open.insert(w.scene_wait.open.begin(), id);
  }
}

int next_scene(World& w, const MlTables& t, SceneReport& rep) {
  SceneWait& wait = w.scene_wait;
  if (!w.august_start && w.scenes_day != w.date) {
    w.scenes_day = w.date;
    wait = {{}, 2};
  }
  while (wait.open.empty() && wait.passes_left > 0) judge_pass(w, t, 2 - wait.passes_left--, rep);
  return wait.open.empty() ? -1 : wait.open.front();
}

bool scene_asks(const SceneTables& t, int id) { return t.effects[size_t(id)].answers != 0 || objective_scene(id); }

bool scene_asks_again(int id) { return id >= 0 && id <= 5; }

bool scene_dismisses(int id) { return id == 33 || (id >= 151 && id <= 153); }

bool close_scene(World& w, const MlTables& t, std::optional<int> answer, pes::competition::Xorshift128& rng, std::optional<int> second) {
  if (w.scene_wait.open.empty()) return false;
  const int id = w.scene_wait.open.front();
  if (scene_asks(t.scenes, id) != answer.has_value() || (answer && (*answer < 0 || *answer > 2))) return false;
  if (second && (!scene_asks_again(id) || *second < 0 || *second > 2)) return false;
  if (answer) w.scenes[size_t(id)].answer = uint32_t(*answer);
  if (second) w.scenes[size_t(id)].second_answer = uint32_t(*second);
  if (id != 184) w.last_scene = id;   // 0x140BAA2C0, which leaves this one out in the Master League
  apply_effect(w, t, id, rng);
  w.scene_wait.open.erase(w.scene_wait.open.begin());
  return true;
}

std::optional<int> shown_scene(const World& w, const SceneTables& t, int series) {
  for (size_t id = 0; id < w.scenes.size() && id < t.rows.size(); ++id)
    if (t.rows[id].series == series && (w.scenes[id].state == SceneRecord::Shown || w.scenes[id].state == SceneRecord::Repeated)) return int(id);
  return std::nullopt;
}

std::optional<int> promised_style(const World& w, const SceneTables& t) {
  const auto id = shown_scene(w, t, 0);
  if (!id) return std::nullopt;
  const SceneRecord& r = w.scenes[size_t(*id)];
  const uint32_t said = scene_asks_again(*id) ? r.second_answer : r.answer;
  return said < SceneRecord::kNoAnswer ? std::optional<int>(int(said)) : std::nullopt;
}

bool scenes_waiting(const World& w) { return !w.scene_wait.open.empty() || w.scene_wait.passes_left > 0; }

void followers_setup(World& w, const MlTables& t) {
  const Team* club = detail::club_job_team(w);
  if (!club || t.scenes.star_followers[0] == 0) return;
  const int rank = std::min(scout::ranking_byte(w, club->handle), 9);
  const auto& stars = rank < 8 ? t.scenes.star_followers_low : t.scenes.star_followers;
  uint32_t total = uint32_t(int32_t(float(w.finance.fans) * t.scenes.follower_rank[size_t(rank)] + 0.5f));
  for (uint32_t p : club->roster) {
    const int32_t cls = w.dev[p].f[0x30];
    if (cls == 6) total += uint32_t(stars[2]);
    else if (cls > 6) total += uint32_t(stars[detail::rating_of(w, p, t.development) < 90 ? 1 : 0]);
  }
  w.followers.total = total;
  w.followers.previous = 0;
}

void followers_add(World& w, int32_t gained, uint64_t player, uint32_t team) {
  if (gained <= 0) return;
  World::Followers& f = w.followers;
  f.total = uint32_t(std::min<uint64_t>(uint64_t(f.total) + uint32_t(gained), 0xFFFFFFFFu));
  if (player >> 32 == 0 && team == 0xFFFFFFFFu) return;
  f.player = player;
  f.team = team;
  f.date = w.date;
}

int32_t followers_damped(const World& w, int32_t gained) {
  constexpr uint32_t kFull = 50000000, kNone = 100000000;
  if (gained <= 0) return 0;
  const uint32_t total = w.followers.total;
  const float share = total < kFull ? 1.0f : total <= kNone ? float(kNone - total) / 50000000.0f : 0.001f;
  return int32_t(float(gained) * share + 0.5f);
}

void followers_proceed(World& w) { w.followers.previous = w.followers.total; }

}  // namespace pes::ml

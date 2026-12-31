// The story scenes' frame (ml/scenes.h): the season's start state, the first stop of a career against the game's own records of that stop (probe 56:
// 1 August 2020, Arsenal, scenes 2 and 9 shown, first answers), a stop before and after its scenes (probe 115), and the followers' rules. The conditions themselves are compared with the original
// program by src/tools/oracle/spec_scenes.py. Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/objectives_cycle.h"
#include "ml/regulation_queries.h"
#include "ml/creation_job.h"
#include "ml/scene_automation.h"
#include "ml/scenes.h"
#include "ml/world_save.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> read(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {(std::istreambuf_iterator<char>(f)), {}};
}
template <class T> static T at(const std::vector<uint8_t>& b, size_t o) {
  T v;
  std::copy_n(b.begin() + std::ptrdiff_t(o), sizeof v, reinterpret_cast<uint8_t*>(&v));
  return v;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::vector<uint8_t> edit = read(std::string(priv) + "/probe56/editdata.bin"), runtime = read(std::string(priv) + "/probe56/owner_78.bin");
  constexpr size_t kRecords = 0x39A9F0, kRecord = 0x88;  // the scene records in the runtime block
  if (edit.empty() || runtime.size() < kRecords + 206 * kRecord) { std::printf("probe 56 dump missing: skipped\n"); return 77; }
  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.scenes.complete());

  const ml::World after = platform::load_ml_world(edit);
  ml::World w = after;  // the stop as it was before its scenes
  w.scene_active = false;
  w.followers.point_factor = 0;
  ml::reset_owner_objectives(w.objectives);
  for (ml::World::Message& m : w.messages) ml::message_clear(m);

  // The day step that reached 1 August had started the season's first objective.
  const auto start_objective = [&](ml::World& x) {
    ml::ObjectiveDayReport none;
    ml::objectives_day_step(x, t, ml::objective_match_today(x), none, ml::objective_classes(), nullptr);
  };
  start_objective(w);

  pes::competition::Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  ml::scenes_reset_season(w, t.scenes);
  using State = ml::SceneRecord::State;
  const auto count = [&](State s) { return std::count_if(w.scenes.begin(), w.scenes.end(), [&](const auto& r) { return r.state == s; }); };
  CHECK(count(State::Open) == 103 && count(State::Locked) == 102);  // probe 65, the career setup

  {  // nothing on the creation day of a career that starts in August
    ml::World creation = w;
    creation.august_start = true;
    ml::SceneReport rep;
    ml::run_stop_scenes(creation, t, ml::first_answer(), false, rng, rep);
    CHECK(rep.shown.empty() && creation.scenes == w.scenes);
  }
  ml::SceneReport rep;
  ml::run_stop_scenes(w, t, ml::first_answer(), false, rng, rep);
  CHECK((rep.shown == std::vector<int>{2, 9}) && rep.unsupported.empty());
  size_t states = 0;
  for (size_t id = 0; id < ml::kSceneCount; ++id) {
    const size_t o = kRecords + kRecord * id;
    states += uint32_t(w.scenes[id].state) == at<uint32_t>(runtime, o + 0xC);
    if (id != 2 && id != 9) continue;
    const ml::SceneRecord& r = w.scenes[id];
    CHECK(r.answer == at<uint32_t>(runtime, o + 0x14) && r.player == at<uint64_t>(runtime, o + 0x1C) && r.team == at<uint32_t>(runtime, o + 0x24));
    CHECK(r.reg == at<uint16_t>(runtime, o + 0x28) && r.date == at<uint32_t>(runtime, o + 0x2C));
    CHECK(r.places[0] == runtime[o + 0x3A] && r.places[1] == runtime[o + 0x3B]);
  }
  CHECK(states == ml::kSceneCount);
  CHECK(w.followers == after.followers);
  size_t objectives = 0;
  const auto same = [](const ml::OwnerObjective& a, const ml::OwnerObjective& b) {  // without the definition's bits, which the port's reset does not write
    return a.state == b.state && a.flag == b.flag && a.started == b.started && a.reg == b.reg && (a.news >> 6 & 0x3F) == (b.news >> 6 & 0x3F);
  };
  const auto same_objectives = [&](const ml::World& a, const ml::World& b) { return std::equal(a.objectives.begin(), a.objectives.end(), b.objectives.begin(), b.objectives.end(), same); };
  for (size_t i = 0; i < 89; ++i) objectives += same(w.objectives[i], after.objectives[i]);
  CHECK(objectives == 89);
  for (size_t i = 0; i < w.messages.size(); ++i) CHECK(w.messages[i].id == after.messages[i].id && w.messages[i].date == after.messages[i].date);
  CHECK(std::count_if(w.messages.begin(), w.messages.end(), [](const auto& m) { return m.id == ml::msg::kSceneNews && m.w28 == 2; }) == 1);

  // Probe 115, a career that starts on 1 August 2020: the dump of that stop before its scenes, and the next day's.
  const std::vector<uint8_t> first = read(std::string(priv) + "/probe115/out/c2/edit115_t0n0w1s1_20200801.bin");
  const std::vector<uint8_t> second = read(std::string(priv) + "/probe115/out/c2/edit115_t0n0w1s1_20200802.bin");
  if (first.empty() || second.empty()) { std::printf("probe 115 dumps missing: skipped\n"); return 77; }
  {
    ml::World before = platform::load_ml_world(first);
    const ml::World next = platform::load_ml_world(second);
    // The dump was written while the scenes were open: their messages are there, their effects are not.
    CHECK(std::count_if(before.messages.begin(), before.messages.end(), [](const auto& m) { return m.id == ml::msg::kSceneNews && m.w28 == 4; }) == 1);
    ml::scenes_reset_season(before, t.scenes);
    ml::World played = before;
    ml::SceneReport r;
    ml::run_stop_scenes(before, t, ml::first_answer(), false, rng, r);
    CHECK((r.shown == std::vector<int>{4, 11}) && r.unsupported.empty());
    CHECK(before.followers.point_factor == next.followers.point_factor);
    for (size_t i = 55; i < 89; ++i) CHECK(same(before.objectives[i], next.objectives[i]));

    // The same stop with a person: the career waits at each scene, and only its close changes something, as in the two dumps.
    const auto throws = [](auto&& f) { try { f(); } catch (const std::logic_error&) { return true; } return false; };
    const ml::World dump = played;
    ml::SceneReport seen;
    CHECK(ml::next_scene(played, t, seen) == 11 && ml::next_scene(played, t, seen) == 11 && (seen.shown == std::vector<int>{4, 11}));
    CHECK(ml::scenes_waiting(played) && played.followers == dump.followers && same_objectives(played, dump));
    CHECK(played.scenes[11].answer == ml::SceneRecord::kNoAnswer);
    const ml::World open = played;
    CHECK(ml::scene_asks(t.scenes, 4) && ml::scene_asks(t.scenes, 11));
    for (std::optional<int> wrong : {std::optional<int>{}, std::optional<int>{-1}, std::optional<int>{3}}) CHECK(!ml::close_scene(played, t, wrong, rng));
    CHECK(throws([&] { ml::save_career(played); }));
    const auto drawn = rng.s;
    CHECK(throws([&] { ml::run_day(played, t, rng, nullptr, ml::career_options(played)); }));  // a played career has no policy: the day does not pass
    CHECK(played.date == open.date && played.scenes == open.scenes && played.scene_wait == open.scene_wait && played.followers == open.followers && rng.s == drawn);
    CHECK(ml::close_scene(played, t, 0, rng) && ml::next_scene(played, t, seen) == 4 && same_objectives(played, before) && played.followers == dump.followers);
    CHECK(ml::close_scene(played, t, 0, rng) && played.followers.point_factor == next.followers.point_factor);
    CHECK(ml::next_scene(played, t, seen) == -1 && !ml::scenes_waiting(played) && !ml::close_scene(played, t, 0, rng));
    CHECK(played.scenes == before.scenes && played.followers == before.followers && same_objectives(played, before) && played.messages == before.messages);
    CHECK(!ml::save_career(played).empty());
  }

  {  // once per stop
    ml::World again = w;
    ml::SceneReport none;
    ml::run_stop_scenes(again, t, ml::first_answer(), false, rng, none);
    CHECK(none.shown.empty() && again.scenes == w.scenes && again.followers == w.followers);
  }
  {  // another answer, another objective: the third of scene 9 is key 5 with the record's second place
    ml::World other = after;
    ml::reset_owner_objectives(other.objectives);
    other.scene_active = false;
    start_objective(other);
    ml::scenes_reset_season(other, t.scenes);
    ml::SceneReport r2;
    ml::run_stop_scenes(other, t, ml::scripted_answers({}, 2), false, rng, r2);
    const ml::OwnerEvaluation e = ml::owner_evaluation(other, t.finance);
    CHECK(other.scenes[9].answer == 2 && e.key == 5 && e.target == other.scenes[9].places[1]);
  }
  {  // every answer of every scene that asks, on the state of the capture: the table's column of that answer, or its season objective
    size_t effects = 0, choices = 0;
    const int league = ml::first_league_regulation(after, after.manager_club);
    for (int id = 0; id < int(ml::kSceneCount); ++id) {
      if (!ml::scene_ported(id) || !ml::scene_asks(t.scenes, id)) continue;
      const auto& e = t.scenes.effects[size_t(id)];
      std::vector<std::pair<int, uint32_t>> keys;
      for (int answer : {0, 1, 2}) {
        ml::World x = after;
        x.followers.total = 1000000;
        x.followers.point_factor = 50;
        const uint32_t star = x.user_team()->roster[0];
        x.players[star].morale = 50;
        ml::SceneRecord& r = x.scenes.emplace_back();
        x.scenes.assign(ml::kSceneCount, r);
        ml::SceneRecord& rec = x.scenes[size_t(id)];
        rec.player = uint64_t(x.players[star].id30) << 32 | star;
        rec.team = x.manager_club;
        rec.places = {1, 2};
        if (id == 12)  // the meeting of a second-division club: his league as one, which alone offers its first two objectives
          for (auto& [reg, words] : x.reg_words) if (reg == league) words.w304 = (words.w304 & 0x3FFFFFFFu) | 0x80000000u;
        x.scene_wait.open = {id};
        CHECK(ml::close_scene(x, t, answer, rng) && x.scenes[size_t(id)].answer == uint32_t(answer));
        if (e.type == 1) {  // the default effect
          CHECK(int(x.followers.point_factor) == std::clamp(50 + e.points[size_t(answer)], 0, 100));
          CHECK(int64_t(x.followers.total) == 1000000 + std::max<int64_t>(0, int32_t(1000000.0f * (e.followers[size_t(answer)] * 0.01f))));
          CHECK(int(x.players[star].morale) == std::clamp(50 + e.morale[size_t(answer)], 0, 100));
          ++effects;
        } else if (id >= 7 && id <= 15) {
          const ml::OwnerEvaluation got = ml::owner_evaluation(x, t.finance);
          keys.push_back({got.key, got.key == 4 || got.key == 5 ? got.target : 0});
        }
      }
      if (keys.empty()) continue;
      ++choices;
      CHECK(keys[0] != keys[1] && keys[1] != keys[2] && keys[0] != keys[2]);  // three different objectives for the season
    }
    std::printf("answers: %zu table effects, %zu objective meetings with three choices\n", effects, choices);
    CHECK(effects > 0 && choices == 9);
    bool refused = false;
    try { ml::scripted_answers({{9, 3}}); } catch (const std::invalid_argument&) { refused = true; }
    CHECK(refused);
  }
  {  // followers: nothing for no gain, credited only when a player or a club is named, no wrap
    ml::World f = after;
    const auto before = f.followers;
    ml::followers_add(f, 0, 0x100000001ull, 7);
    CHECK(f.followers == before);
    ml::followers_add(f, 100, 0xFFFF, 0xFFFFFFFFu);
    CHECK(f.followers.total == before.total + 100 && f.followers.team == before.team && f.followers.date == before.date);
    ml::followers_add(f, 5, 0xFFFF, 1u << 14);
    CHECK(f.followers.team == 1u << 14 && f.followers.date == f.date && f.followers.previous == before.previous);
    f.followers.total = 0xFFFFFFF0u;
    ml::followers_add(f, 100, 0xFFFF, 0xFFFFFFFFu);
    CHECK(f.followers.total == 0xFFFFFFFFu);
    ml::followers_proceed(f);
    CHECK(f.followers.previous == 0xFFFFFFFFu);
  }
  std::printf("scenes: %zu of %zu states and %zu of 89 objective records as in the capture; %d fails\n", states, ml::kSceneCount, objectives, fails);
  return fails != 0;
}

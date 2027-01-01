// A career of the port's own with its story scenes, from 1 July 2020 over the first season switch to 10 July 2021:
//  * played: the career stops at every scene, a "person" closes it with the first answer and the run goes on;
//  * unattended: the first-answer policy (ml/scene_automation.h) does the same without a stop. Both must end in the same state;
//  * scripted: another answer in the first meeting about the season's objective gives another objective from that day on, and nothing before it.
// Needs PES_DATA; skips (77) without it.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/objectives_cycle.h"
#include "ml/scene_automation.h"
#include "ml/season_run.h"
#include "ml/world_state.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA missing: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  vfs::Vfs files;
  files.mount_game(data);
  const MlTables t = platform::read_ml_tables(exe);
  const auto made = platform::construct_world(files, exe, 101, 0x049DA7B3u, World{}, {136021, 2, true});
  CHECK(made.ok());
  struct Career { World w; competition::Xorshift128 rng; };
  const auto start = [&] { Career c{made.world, {}}; c.rng.s = made.rng.s; return c; };
  const auto options = [](const World& w) { MlOptions o = career_options(w); o.sim_user_matches = true; return o; };
  const uint32_t until = make_date(2021, 7, 10);

  // Played. The season's objective is first asked for in a meeting (scenes 7 to 15).
  Career played = start();
  int stops = 0, meeting = -1;
  uint32_t meeting_day = 0;
  std::vector<int> closed;
  while (date_before(played.w.date, until)) {
    const RunReport r = run_until(played.w, t, played.rng, until, options(played.w));
    if (r.waiting_scene < 0) break;
    ++stops;
    if (meeting < 0 && r.waiting_scene >= 7 && r.waiting_scene <= 15) meeting = r.waiting_scene, meeting_day = played.w.date;
    closed.push_back(r.waiting_scene);
    CHECK(close_scene(played.w, t, scene_asks(t.scenes, r.waiting_scene) ? std::optional<int>(0) : std::nullopt, played.rng));
  }
  CHECK(played.w.date == until && stops > 10 && meeting >= 0);

  Career unattended = start();
  std::vector<int> shown;
  MlOptions policy = options(unattended.w);
  policy.scene_answer = first_answer();
  run_until(unattended.w, t, unattended.rng, until, policy, [&](const RunEvent& e, const World&, const competition::Xorshift128&) {
    if (e.stage != RunStage::AfterDay) return;
    // The first round's scenes wait together and are closed from the last one judged; the second round keeps only its last one.
    std::vector<int> rounds[2];
    for (const int id : e.day->scenes.shown) rounds[t.scenes.rows[size_t(id)].pass].push_back(id);
    shown.insert(shown.end(), rounds[0].rbegin(), rounds[0].rend());
    if (!rounds[1].empty()) shown.push_back(rounds[1].back());
  });
  CHECK(shown == closed);
  CHECK(world_state::snapshot(played.w, played.rng) == world_state::snapshot(unattended.w, unattended.rng));

  const uint32_t after = date_from_day_number(day_number(meeting_day) + 1);
  std::vector<OwnerEvaluation> got;
  for (int answer : {0, 1, 2}) {
    Career c = start();
    MlOptions o = options(c.w);
    o.scene_answer = scripted_answers({{meeting, answer}});
    run_until(c.w, t, c.rng, after, o);
    CHECK(c.w.scenes[size_t(meeting)].answer == uint32_t(answer));
    got.push_back(owner_evaluation(c.w, t.finance));
  }
  const auto differ = [](const OwnerEvaluation& a, const OwnerEvaluation& b) { return a.key != b.key || a.target != b.target; };
  CHECK(differ(got[0], got[1]) && differ(got[1], got[2]) && differ(got[0], got[2]));
  std::printf("scene_career: %d stops, first meeting scene %d, objectives %d %d %d; %d fails\n", stops, meeting, got[0].key, got[1].key, got[2].key, fails);
  return fails != 0;
}

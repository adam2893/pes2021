// S1b D1: ml::apply_sample_marks (ML_PlayerDevelopment_DailySample's mark branch, 0x141328230) on a synthetic World.
#include <cstdio>

#include "ml/dev_pass.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  team::DevTables t;
  t.phase_rows.resize(23);
  t.phase_category.resize(23);
  for (int ph : {0x12, 0x13}) { t.phase_rows[size_t(ph)][0] = 6; t.phase_category[size_t(ph)] = 6; }  // category 6: progress mark 0xFF
  ml::World w;
  auto add = [&](int mark, int age, bool home, int state = 0, bool user = false, int phase = 4) {
    ml::Player p;
    p.team0 = 0x4000u;
    p.club164 = home ? 0x4000u : 0x8000u;
    w.players.push_back(p);
    team::DevSamplePlayer d;
    d.phase_mark = mark; d.f[0x2D] = age; d.state = state; d.user_club = user; d.phase = phase; d.bucket = 2; d.progress = 7;
    w.dev.push_back(d);
  };
  add(0x12, 30, true);           // 0: marked 0x12
  add(0x12, 30, false);          // 1: 0x12 needs the slot-0 team == +0x164
  add(0x13, 30, false);          // 2: 0x13 has no team test
  add(0x13, 29, true);           // 3: under 30
  add(0x12, 31, true, 3);        // 4: state 3 is skipped
  add(0x12, 31, true, 0, true);  // 5: the user team's
  add(0x92, 33, true);           // 6: mark is bits 0-6 (0x92 & 0x7F = 0x12)
  add(0x13, 33, true, 0, false, 0x12);  // 7: already phase 0x12: not changed
  add(1, 35, true);              // 8: other marks: not changed
  CHECK(ml::apply_sample_marks(w, t) == 3);
  CHECK(w.dev[0].phase == 0x12 && w.dev[0].progress == 0xFF && w.dev[0].bucket == 0);
  CHECK(w.dev[1].phase == 4 && w.dev[1].progress == 7 && w.dev[1].bucket == 2);
  CHECK(w.dev[2].phase == 0x13 && w.dev[2].progress == 0xFF && w.dev[2].bucket == 0);
  for (size_t i : {3u, 4u, 5u, 8u}) CHECK(w.dev[i].phase == 4 && w.dev[i].progress == 7);
  CHECK(w.dev[6].phase == 0x12 && w.dev[6].phase_mark == 0x92);  // the mark itself is kept
  CHECK(w.dev[7].phase == 0x12 && w.dev[7].progress == 7);
  std::printf(fails ? "FAILED\n" : "dev_marks ok\n");
  return fails ? 1 : 0;
}

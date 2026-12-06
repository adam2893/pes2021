// B10 step 3: the user training rules (ml/user_training.h) and the category helpers they share (ml/dev_phase.h). Acceptance criteria,
// written before the code, from the disassembly of 0x141534290, 0x14153FA50, 0x14153F950, 0x141537290, 0x1414DB870 and 0x1414DB900
// (private-reference/b10/notes.md):
//  1. set_category_score: second category stores v, first stores -v, both clamped to -100..100; -128 on a first category stays -128
//     before the clamp (so -100); a category in no pair changes nothing.
//  2. raise_category_capped: min(score + v, cap) with the cap from PlayerDev_CategoryScores; a negative v acts on the pair partner with
//     -v; a category >= 8 changes nothing.
//  3. training_amount: rows of the ability only; the entry kind for kind 0x1E unless raw; kind 0x16 sums weights x amount over rows of
//     kinds 0x17..0x1D; kinds 0x17..0x1D multiply their own rows; no entry: multiplier 1, no weights; `listed` set by any row of the
//     ability.
//  4. training_apply: no entry, no change; an entry whose amounts are all 0, no change; otherwise exactly the categories of the entries
//     with a non-zero amount move, never above their cap.
//  5. training_cap_pairs: style > 0x15 uses key 0; the row's four categories rise by 8 up to the cap.
//  6. With PES_DATA set: the exe tables load complete (364 amounts, 21 caps, 22 style keys), apply_scale = 0.2f, caps row 0 =
//     {1, 1, 2, 5, 7} and the style keys are a permutation of 0..21 (private-reference/b10/tables.txt).
//  7. training_default_kind (session 93, PS4 twins of MLUser_Training_DefaultKind/Helper): style key 0 -> 0, a style above 0x15 -> 0,
//     keys 14, 15, 17, 18 -> 15, 17, 18, 14, every other key 1..21 -> itself.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ml/dev_phase.h"
#include "ml/user_training.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

using pes::ml::DevBytes;
using pes::team::DevSamplePlayer;
using pes::team::DevTables;

// A synthetic table set: pairs (0,1) (2,3) (4,5) (6,7); no ability entries or skills, so the category scores are the age terms only:
// age 28 gives cats 1, 2, 5, 7 = 35 - 12 = 23 and cats 0, 3, 4, 6 = 35 - 13 = 22.
static DevTables tables() {
  DevTables t;
  t.pairs = {0, 1, 2, 3, 4, 5, 6, 7};
  for (int c = 0; c < 8; ++c) { DevTables::Row r; r.cat = c; r.factor = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f}; t.rows.push_back(r); }
  return t;
}
static DevSamplePlayer player() {
  DevSamplePlayer d;
  d.f[0x2D] = 28;
  return d;
}

int main() {
  const DevTables t = tables();
  // 1.
  {
    DevBytes b;
    pes::ml::set_category_score(b, t, 3, 40);
    CHECK(b.pair[1] == 40);
    pes::ml::set_category_score(b, t, 2, 40);
    CHECK(b.pair[1] == -40);
    pes::ml::set_category_score(b, t, 5, 120);
    CHECK(b.pair[2] == 100);
    pes::ml::set_category_score(b, t, 4, -128);
    CHECK(b.pair[2] == -100);
    const auto before = b.pair;
    pes::ml::set_category_score(b, t, 8, 50);
    CHECK(b.pair == before);
  }
  // 2.
  {
    DevSamplePlayer d = player();
    CHECK(pes::team::category_scores(d, t)[1] == 23 && pes::team::category_scores(d, t)[0] == 22);
    d.pairs = {10, 0, 0, 0};                               // cat 1 = 10, cat 0 = -10
    pes::ml::raise_category_capped(d, t, 1, 8);            // 18 <= 23
    CHECK(d.pairs[0] == 18);
    pes::ml::raise_category_capped(d, t, 1, 8);            // 26 > 23: the cap
    CHECK(d.pairs[0] == 23);
    pes::ml::raise_category_capped(d, t, 1, -5);           // partner cat 0 (-23) + 5 = -18 <= 22: pair byte 18
    CHECK(d.pairs[0] == 18);
    d.pairs = {0, 0, 0, 0};
    pes::ml::raise_category_capped(d, t, 0, 30);           // cat 0: min(30, 22) = 22: pair byte -22
    CHECK(d.pairs[0] == -22);
    const auto before = d.pairs;
    pes::ml::raise_category_capped(d, t, 8, 5);
    CHECK(d.pairs == before);
  }
  // 3.
  pes::ml::TrainingTables tt;
  tt.amounts = {{14, 3, 100}, {14, 0x17, 50}, {14, 0x18, 20}, {15, 3, 7}, {14, 5, 300}};
  tt.apply_scale = 0.2f;
  {
    pes::ml::World::TrainingEntry e;
    e.kind = 3;
    bool listed = false;
    CHECK(pes::ml::training_amount(&e, 14, 0x1E, false, tt, &listed) == 100 && listed);
    CHECK(pes::ml::training_amount(&e, 14, 0x1E, true, tt) == 0);          // raw: kind 0x1E itself
    CHECK(pes::ml::training_amount(&e, 99, 0x1E, false, tt, &listed) == 0 && !listed);
    CHECK(pes::ml::training_amount(nullptr, 14, 5, false, tt) == 300);
    e.kind = 0x16;
    e.weights = {2, 3, 0, 0, 0, 0, 0};
    CHECK(pes::ml::training_amount(&e, 14, 0x1E, false, tt) == 2 * 50 + 3 * 20);
    e.kind = 0x18;
    CHECK(pes::ml::training_amount(&e, 14, 0x1E, false, tt) == 20 * 3);   // weights[1] multiplies its own rows
    CHECK(pes::ml::training_amount(nullptr, 14, 0x18, false, tt) == 20);
  }
  // 4.
  {
    DevTables t4 = t;
    t4.ability_ids.assign(29, 99);
    t4.ability_ids[0] = 14;
    t4.entries = {{0, 0, 1, 2, 9, 8, 0xF}};               // slot 0 (ability id 14): categories 1, 2; 9 and 8 skipped
    pes::ml::World::TrainingEntry e;
    e.kind = 5;                                            // amount 300: a / 100 = 3
    DevSamplePlayer d = player();
    pes::ml::training_apply(d, nullptr, t4, tt);
    CHECK(d.pairs == (std::array<int8_t, 4>{}));
    e.kind = 7;                                            // no row of kind 7: amount 0
    pes::ml::training_apply(d, &e, t4, tt);
    CHECK(d.pairs == (std::array<int8_t, 4>{}));
    e.kind = 5;
    pes::ml::training_apply(d, &e, t4, tt);
    // cat 1: 8 x 3 x 1 x 0.2 = 4.8 -> 5; cat 2 (first of pair 1): 7 x 3 x 0.2 = 4.2 -> 4, pair byte -4
    CHECK(d.pairs[0] == 5 && d.pairs[1] == -4 && d.pairs[2] == 0 && d.pairs[3] == 0);
    for (int k = 0; k < 10; ++k) pes::ml::training_apply(d, &e, t4, tt);
    CHECK(d.pairs[0] == 23 && d.pairs[1] == -23);         // capped at 23 (cats 1 and 2)
  }
  // 5.
  {
    tt.style_keys.assign(22, 0);
    tt.style_keys[3] = 4;
    tt.caps = {{4, 0, 3, 5, 9}, {0, 6, 7, 8, 8}};
    DevSamplePlayer d = player();
    d.f[0x3B] = 3;
    pes::ml::training_cap_pairs(d, t, tt);
    CHECK(d.pairs[0] == -8 && d.pairs[1] == 8 && d.pairs[2] == 8 && d.pairs[3] == 0);
    d = player();
    d.f[0x3B] = 0x16;                                      // above 0x15: key 0
    pes::ml::training_cap_pairs(d, t, tt);
    CHECK(d.pairs == (std::array<int8_t, 4>{}));          // cat 6 to 8 (byte -8), then cat 7 from -8 to 0: the same pair
  }
  // 7.
  {
    tt.style_keys.resize(22);
    for (int k = 0; k < 22; ++k) tt.style_keys[size_t(k)] = k;  // style s has key s
    DevSamplePlayer d = player();
    const int want[22] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 17, 16, 18, 14, 19, 20, 21};
    for (int s = 0; s < 22; ++s) { d.f[0x3B] = s; CHECK(pes::ml::training_default_kind(d, tt) == want[s]); }
    d.f[0x3B] = 0x16;
    CHECK(pes::ml::training_default_kind(d, tt) == 0);
  }
  // 6.
  if (const char* data = std::getenv("PES_DATA")) {
    const auto x = pes::platform::read_training_tables(std::string(data) + "/../PES2021.exe");
    CHECK(x.complete());
    CHECK(x.apply_scale == 0.2f);
    CHECK(!x.caps.empty() && x.caps[0] == (std::array<int32_t, 5>{1, 1, 2, 5, 7}));
    auto k = x.style_keys;
    std::sort(k.begin(), k.end());
    bool perm = k.size() == 22;
    for (size_t i = 0; perm && i < k.size(); ++i) perm = k[i] == int32_t(i);
    CHECK(perm);
  } else {
    std::printf("PES_DATA not set: exe table checks skipped (criteria 1-5 ran)\n");
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}

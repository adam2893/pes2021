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
//  8. training_points_roll (session 93, Windows decompile of ML_UserClub_DailyPointsRoll): slot order; skipped when the record is not at
//     the user club (no write at all); target = kind -> style; a changed target clears both progresses; unchanged target 0 clears +0x15C
//     (and +0x160 only with a kind); progress 40 with StyleKey == target: nothing; != target: listed; kind 0 with StyleKey != 0 and
//     +0x160 at 40: listed; byte +0x148 set: skipped after the target update; progress below 40: `days` Below(100), progress unchanged,
//     an unsupported note; then one Below(100), and below 50 with a non-empty list one Below(list size) whose record gets
//     style_of_key[target]. Covered on two seeds (final draw below 50 and not).
//  7. training_default_kind (session 93, PS4 twins of MLUser_Training_DefaultKind/Helper): style key 0 -> 0, a style above 0x15 -> 0,
//     keys 14, 15, 17, 18 -> 15, 17, 18, 14, every other key 1..21 -> itself.
//  9. skill_training_step (0x1412E0CC0, 0x1412DCAE0, bonus 0x14153B020) with set_skill_training and drop_skill_targets: a skill of n sessions is learned
//     after exactly n days, n - 10 with trait 2 in his role, n - 5 with trait 3 in the club (both add); then the field is 1, kSkillLearned is posted once
//     with the player and the field, and the target is free. An injured player waits. One target in the squad; none for a skill he has or a player outside the
//     table. The season's sweep keeps the target of a player at the user's club only.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ml/career_contracts.h"
#include "ml/dev_phase.h"
#include "ml/messages.h"
#include "ml/user_training.h"
#include "scout/scout_day.h"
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
  // 8.
  uint32_t seen_pick = 0, seen_nopick = 0;
  for (uint32_t seed = 1; seed < 64 && !(seen_pick && seen_nopick); ++seed) {
    pes::ml::TrainingTables ts;
    for (int k = 0; k < 22; ++k) { ts.style_keys.push_back(k); ts.style_of_key.push_back(uint8_t(k)); }
    pes::ml::World w;
    pes::ml::Team ut; ut.handle = 7; ut.user = true; w.teams.push_back(ut);
    const int kinds[6] = {5, 15, 7, 9, 0, 20}, styles[6] = {5, 15, 7, 1, 0, 20}, rec_style[6] = {5, 14, 9, 2, 3, 20};
    for (uint32_t i = 0; i < 6; ++i) {
      pes::ml::Player p; p.id30 = 100 + i; p.team0 = i == 3 ? 8u : 7u; p.days_out = i == 5 ? 1 : 0; w.players.push_back(p);
      DevSamplePlayer d; d.f[0x3B] = rec_style[i]; w.dev.push_back(d);
      pes::ml::World::TrainingEntry e; e.ref = uint64_t(100 + i) << 32 | i; e.kind = kinds[i]; e.style = styles[i];
      e.style_progress = 40; e.style_progress0 = i == 4 ? 40 : 9; w.training.push_back(e);
    }
    w.training.push_back(pes::ml::World::TrainingEntry{});  // a free slot
    auto rng = pes::ml::creation_generator(seed);
    auto want = rng;
    std::vector<uint32_t> tr; rng.trace = &tr;
    std::vector<std::string> issues;
    const int picked = pes::ml::training_points_roll(w, ts, 2, rng, &issues);
    want.below(100); want.below(100);                       // entry 1: target 14 != 15, progress cleared: two draws
    const bool pick = want.below(100) < 50;                 // the final draw
    uint32_t j = pick ? want.below(2) : 0;
    CHECK(rng.s == want.s);
    CHECK(tr == (pick ? std::vector<uint32_t>{100, 100, 100, 2} : std::vector<uint32_t>{100, 100, 100}));
    CHECK(w.training[0].style == 5 && w.training[0].style_progress == 40 && w.training[0].style_progress0 == 9);
    CHECK(w.training[1].style == 14 && w.training[1].style_progress == 0 && w.training[1].style_progress0 == 0);
    CHECK(w.training[2].style == 7 && w.training[2].style_progress == 40);
    CHECK(w.training[3].style == 1 && w.training[3].style_progress == 40 && w.training[3].style_progress0 == 9);  // not at the user club
    CHECK(w.training[4].style == 0 && w.training[4].style_progress == 0 && w.training[4].style_progress0 == 40);  // kind 0 keeps +0x160
    CHECK(w.training[5].style == 20 && w.training[5].style_progress == 40);  // byte +0x148: skipped
    CHECK(issues.size() == 1 && w.training_news.size() == (pick ? 1u : 0u));
    if (pick) {
      const uint32_t idx = j == 0 ? 2 : 4;                  // the list: entry 2 (StyleKey 9 != 7), entry 4 (kind 0, StyleKey 3)
      CHECK(picked == int(idx) && w.dev[idx].f[0x3B] == (idx == 2 ? 7 : 0));
      CHECK(w.training_news[0] == (pes::ml::TrainingNews{pes::ml::TrainingNews::StyleLearned, w.training[idx].ref, idx == 2 ? 7 : 0}));
      ++seen_pick;
    } else {
      CHECK(picked == -1 && w.dev[2].f[0x3B] == 9 && w.dev[4].f[0x3B] == 3);
      ++seen_nopick;
    }
  }
  CHECK(seen_pick && seen_nopick);
  CHECK(pes::ml::training_kind_style(15) == 14 && pes::ml::training_kind_style(14) == 18 && pes::ml::training_kind_style(17) == 15 &&
        pes::ml::training_kind_style(18) == 17 && pes::ml::training_kind_style(3) == 3 && pes::ml::training_kind_style(0) == 0 &&
        pes::ml::training_kind_style(30) == 0 && pes::ml::training_kind_style(0x16) == 0);
  for (int s = 0; s < 22; ++s) {  // the two maps are inverse
    DevSamplePlayer d; pes::ml::TrainingTables ts; for (int k = 0; k < 22; ++k) ts.style_keys.push_back(k);
    d.f[0x3B] = s;
    const int k = pes::ml::training_default_kind(d, ts);
    CHECK(k == 0 ? s == 0 : pes::ml::training_kind_style(k) == s);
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
  // 9.
  {
    using namespace pes::ml;
    MlTables t;
    t.development.boost.cls.assign(23, 0);
    t.development.boost.traits.assign(23, {16, 16, 16, 16, 16});
    t.development.boost.traits[2][0] = 2;
    t.development.boost.traits[3][1] = 3;
    t.development.training.skill_sessions[79 - 60] = 60;
    t.development.training.skill_sessions[82 - 60] = 45;
    World w;
    w.teams.resize(2);
    w.teams[0].handle = 0x14000; w.teams[0].user = true; w.teams[0].roster = {0, 1};
    w.teams[1].handle = 0x18001; w.teams[1].roster = {2};
    w.players.resize(3);
    w.dev.resize(3);
    w.training.resize(4);
    w.messages.resize(4);
    for (auto& m : w.messages) message_clear(m);
    for (uint32_t i = 0; i < 3; ++i) {
      w.players[i].id30 = 100 + i;
      w.players[i].team0 = w.teams[i < 2 ? 0 : 1].handle;
      w.dev[i].phase = 1;
      w.training[i].ref = uint64_t(100 + i) << 32 | i;
    }
    const auto days_to_learn = [&](World x, int field) {
      int days = 0;
      while (days < 100 && x.training[0].skill != kNoSkill) { skill_training_step(x, t.development, 1); ++days; }
      const auto& m = x.messages[0];
      CHECK(x.dev[0].f[size_t(field)] == 1 && m.id == msg::kSkillLearned && uint32_t(m.a & 0xFFFF) == 0 && m.w28 == field && x.messages[1].id == 0xFF);
      return days;
    };
    CHECK(set_skill_training(w, 1, 82) && set_skill_training(w, 0, 82) && w.training[1].skill == kNoSkill && w.training[0].skill == 82);
    CHECK(days_to_learn(w, 82) == 45);
    CHECK(set_skill_training(w, 0, 79) && days_to_learn(w, 79) == 60);
    World x = w;
    x.dev[0].phase = 2;
    CHECK(days_to_learn(x, 79) == 50);
    x.dev[1].phase = 3;
    CHECK(days_to_learn(x, 79) == 45);
    x.players[0].days_out = 3;
    skill_training_step(x, t.development, 1);
    CHECK(x.training[0].acc[79] == 0 && x.training[0].skill == 79);
    x = w;
    // The training menu: a style needs one of its positions, balanced none; the focused training has five points.
    t.development.training.kind_positions = {{4, 1}, {16, 11}, {16, 12}};
    x.dev[0].f[12] = 1;
    CHECK(set_training_kind(x, 0, 16, t.development.training) && x.training[0].kind == 16 && !set_training_kind(x, 0, 4, t.development.training) && !set_training_kind(x, 3, 0, t.development.training));
    CHECK(!set_training_kind(x, 0, 22, t.development.training) && !set_training_kind(x, 0, -1, t.development.training) && x.training[0].kind == 16);
    CHECK(set_focused_training(x, 0, {2, 0, 0, 0, 1, 0, 0}) && x.training[0].kind == kFocusedTraining && x.training[0].weights[0] == 2 && x.training[0].b103 == 2);
    CHECK(!set_focused_training(x, 0, {2, 0, 0, 0, 4, 0, 0}) && !set_focused_training(x, 0, {-1, 0, 0, 0, 0, 0, 0}) && x.training[0].weights[4] == 1);
    CHECK(set_training_kind(x, 0, 0, t.development.training) && x.training[0].kind == 0);
    // The scouting menu: the position belongs to the group, the search starts its two weeks again.
    CHECK(!pes::scout::set_scout_order(x, 0, {}));
    x.date = make_date(2021, 9, 5);
    x.scout = pes::scout::scout_creation_block(make_date(2021, 7, 1));
    x.scout->records[1].flags |= 0xC00;
    CHECK(pes::scout::set_scout_order(x, 1, {true, 2, 11, 5, 1, false}));
    const auto& order = x.scout->records[1];
    CHECK(order.w1c == 1 && order.kind == 2 && order.position == 11 && order.flags == 0x805 && order.mode == 1 && order.last_day == x.date);
    CHECK(!pes::scout::set_scout_order(x, 1, {true, 4, 11, 5, 1, false}) && !pes::scout::set_scout_order(x, 1, {true, 1, 13, 19, 1, false}) &&
          !pes::scout::set_scout_order(x, 3, {}) && order.kind == 2);
    CHECK(pes::scout::set_scout_order(x, 1, {false, 5, 13, 0, 5, true}) && order.position == 0 && order.w1c == 0 && order.flags == 0x900);
    x.dev[0].f[82] = 1;
    CHECK(!set_skill_training(x, 0, 82) && !set_skill_training(x, 3, 82) && !set_skill_training(x, 0, 59) && x.training[0].skill == 79);
    CHECK(set_skill_training(x, 0, kNoSkill) && x.training[0].skill == kNoSkill);
    CHECK(set_skill_training(x, 2, 79));
    drop_skill_targets(x);
    drop_skill_targets(w);
    CHECK(x.training[2].skill == kNoSkill && w.training[0].skill == 79);
  }
  // 6.
  if (const char* data = std::getenv("PES_DATA")) {
    const auto x = pes::platform::read_training_tables(std::string(data) + "/../PES2021.exe");
    CHECK(x.complete());
    CHECK(x.apply_scale == 0.2f);
    CHECK(x.skill_sessions[67 - 60] == 30 && x.skill_sessions[79 - 60] == 60 && x.skill_sessions[82 - 60] == 45);
    CHECK(std::all_of(x.skill_sessions.begin(), x.skill_sessions.end(), [](int32_t n) { return n == 30 || n == 45 || n == 60; }));
    CHECK(!x.caps.empty() && x.caps[0] == (std::array<int32_t, 5>{1, 1, 2, 5, 7}));
    auto k = x.style_keys;
    std::sort(k.begin(), k.end());
    bool perm = k.size() == 22;
    for (size_t i = 0; perm && i < k.size(); ++i) perm = k[i] == int32_t(i);
    CHECK(perm);
    for (size_t i = 0; i < 22 && x.style_of_key.size() == 22; ++i)  // 0x142979060 inverts 0x142979080 (sub_1414C04A0 / PlayerDev_StyleKey)
      CHECK(x.style_of_key[size_t(x.style_keys[i])] == i);
  } else {
    std::printf("PES_DATA not set: exe table checks skipped (criteria 1-5 ran)\n");
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : std::getenv("PES_DATA") ? 0 : 77;
}

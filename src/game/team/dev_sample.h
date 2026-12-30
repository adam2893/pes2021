// ML_PlayerDevelopment_DailySample (game 0x141328230 sample pass, draws at 0x141328285 / 0x14132890D /
// 0x14132895B; confidence probable) and PlayerDev_ComputeRecord (0x1415396D0 with 0x1415399D0). fidelity: exact on
// probe 37 (tests/game/dev_sample_test.cpp): 593 of 593 draw bounds, +0x155 for 465 of 465, record bytes for
// 145 of 145 (models: src/tools/analysis/day37.py, devrecord37.py). Tables come from the exe via the platform layer.
// shortcut: the game compares the player's team with the user's team handle; the caller flags user_club instead.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>
#include "competition/league_order.h"
#include "team/rating.h"

namespace pes::team {

constexpr size_t kDevFields = 0x80;  // Player_GetField ids 0..0x7F (0x40..0x7F are single-bit skill flags)

struct DevTables {
  struct Row { int32_t cat = 0; std::array<float, 5> factor{}; };
  std::vector<std::array<int32_t, 7>> entries;   // 29 x {ability slot, kind, cat x4, position mask}   0x1429852A0
  std::vector<Row> rows;                         // 8 x {cat, 5 floats}                                0x1429855D0
  std::vector<std::array<int32_t, 5>> skills;    // 41 x {skill slot, cat a, delta a, cat b, delta b}  0x142985690
  std::vector<int32_t> ability_ids;              // 29 getter ids   0x142978FD0
  std::vector<int32_t> skill_ids;                // 41 getter ids   0x142979100
  std::vector<int32_t> pairs;                    // 4 x 2 category pairs   0x14297B0C0
  std::vector<int32_t> phase_category;           // 23 phase categories (byte 0 of PlayerDev_Phases rows, 0x1429848E0)
  // the 23 PlayerDev_Phases rows whole (0x30 bytes): +0 category, +4 four {category i32, flag u8} pairs of 8 bytes, +0x24 / +0x25
  // thresholds, +0x26 next-phase exclusion flag, +0x27 bucket flag, +0x28 candidate order, +0x2C rank
  std::vector<std::array<uint8_t, 0x30>> phase_rows;
  bool complete() const {
    return entries.size() == 29 && rows.size() == 8 && skills.size() == 41 && ability_ids.size() == 29 &&
           skill_ids.size() == 41 && pairs.size() == 8 && phase_category.size() == 23 && phase_rows.size() == 23;
  }
};

// The user training tables (ml/user_training.h; read by PlayerDev_TrainingAmount / _TrainingApply / _TrainingCapPairs).
struct TrainingTables {
  std::vector<std::array<int32_t, 3>> amounts;  // 364 x {ability getter id, training kind, amount}   0x142982B50
  std::vector<std::array<int32_t, 5>> caps;     // 21 x {style key, 4 categories}                    0x1429859D0
  std::vector<int32_t> style_keys;              // 22 style keys by playing style (field 0x3B)      0x142979080
  std::vector<uint8_t> style_of_key;            // 22 playing styles by style key (sub_1414C04A0)    0x142979060
  float apply_scale = 0.0f;                     // TrainingApply's last factor                       0x142598578
  std::array<int32_t, 48> skill_sessions{};     // days one skill takes, by field id - 60 (48 pairs) 0x1428C2EB0
  std::vector<std::array<int32_t, 3>> skill_needs;   // 88 x {skill's field id, ability's field id, least value}   0x1429843F0
  std::vector<std::array<int32_t, 2>> skill_before;  // 6 x {skill's field id, the skill he must have already}      0x142984810
  std::vector<std::array<int32_t, 2>> kind_positions;  // {training kind, field id of a position that may train it} 0x142983D90
  bool complete() const {
    return amounts.size() == 364 && caps.size() == 21 && style_keys.size() == 22 && style_of_key.size() == 22 && skill_sessions[0] != 0 &&
           skill_needs.size() == 88 && skill_before.size() == 6;
  }
};

struct DevSamplePlayer {
  bool present = true;      // record in use (+0x30 != 0)
  bool user_club = false;   // a player of the manager's club: worked out before each sample, not part of a saved career
  int state = 0;            // +0x13C & 0xF; 3 and 5 are not sampled
  int phase = 0;            // +0x150
  int bucket = 0;           // +0x140 >> 30
  int progress = 0;         // +0x155
  std::array<int32_t, kDevFields> f{};  // Player_GetField values by id (first kGetters are the rating inputs)
  // +0x151..+0x154: the four category-pair scores (signed, -100..100). Written by PlayerDev_ComputeRecord (dev_record) in the setup's
  // phase pass and on a daily-sample step, and by PlayerDev_SetSpecialPhase; read by the phase rules (ml/dev_phase).
  std::array<int8_t, 4> pairs{};
  // +0x140 bits 0-6: the phase PlayerDev_AssignTeamPhase marks (0x13 kept, 0x12 club icon, 1 for a home-club player left at phase 0;
  // 0 otherwise). Persistent: kept by the save format (FUN_1412E4C60) and read by ML_PlayerDevelopment_DailySample (mark 0x12, age 30
  // and over) and by PlayerDev_NextPhase's in-season helpers (FUN_14153D0A0, FUN_14153D440).
  int phase_mark = 0;
};

struct DevStep {
  size_t index = 0;         // player index
  bool stepped = false;
  int progress = 0;         // +0x155 after the pass
  std::array<int, 4> record{};  // +0x151..+0x154 as signed bytes, set when stepped
};

// PlayerDev_CategoryScores (0x1415399D0): the eight category scores (signed bytes) from abilities, age, skills and position group.
// Read by dev_record and by the user training rules (ml/user_training: FUN_141537290 caps a category's pair score at it).
std::array<int, 8> category_scores(const DevSamplePlayer& p, const DevTables& t);

// Development record bytes (signed, -100..100) from abilities, age, skills and position group.
std::array<int, 4> dev_record(const DevSamplePlayer& p, const DevTables& t);

// Sample pass: r = Below(n / 500), players with index % (n / 500) == r are visited in index order. A visited
// player may draw Below(4) (phase category 3, continues on >= 1) or Below(3) (category 5 with bucket < 2,
// continues on >= 2), then Below(100): >= min(100, registered rating) and progress < 0xFC steps +3 (cap 0xFF)
// and gets the record. Returns one entry per player that reached the last draw. Fewer than 500 players: no pass.
std::vector<DevStep> daily_dev_sample(std::span<const DevSamplePlayer> players, const DevTables& t,
                                      const RatingTables& rt, competition::Xorshift128& rng);

}  // namespace pes::team

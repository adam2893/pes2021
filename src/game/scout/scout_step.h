// ScoutComponent_Step (0x140F1E410): one scout record's daily search for the user club. The step collects the positions the user club
// should strengthen (the codes), walks every player record through the scout's filters, and writes the players it found into the
// record's result slots and the component's tracked table. Read from the decompile and disassembly of the step and of each helper named
// in scout_step.cpp (2026-12-01). Not wired into run_day (it moves the baseline).
// fidelity: exact on the paths probe 66f exercises (mode byte 0; record kinds 0 and 2; result modes 4 and 5; both filter kinds); every other
// branch reports an issue instead of guessing (ScoutStepReport::issues; a non-empty list means the block is not trustworthy).
// Mode byte 1 (read 2026-12-05, b3 notes "Step mode byte 1"): tier-1 players kept, FUN_140F1CB00 preference filter and grades 6/7/8,
// results shuffled (FUN_140F19E60) and only the first written, which becomes the record's player; no news post. Fidelity: exact on
// forced captures (manipulated inputs): probes 91-93 (no result) and 94 (one result, grade 6; scout_step_test M2/M2c). Grades 7/8, a
// preference rejection, a kept tier-1 player and the shuffle of more than one result are static read only: probable.
// Record mode 1 (+0x18 == 1, session 90): a player is taken when his rating at 0xD beats max(ratings[code], ratings[14]) of the component's
// table (dec1 lines 1040-1047). Static read plus scout_step_test R1 (constructed); no capture has record mode 1: probable.
// Byte coverage of a record (0x1E4 bytes): every byte belongs to a field below; w8, w1c and the entry pad are carried, never read.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "scout/club_plan.h"

namespace pes::scout {

// The game's squad ref: record index in the low 16 bits, the record's id (Player +0x30) in the high dword; invalid when the high dword is 0
// (SquadRef_Invalid = {0xFFFF, 0}; the exe's own invalid-high word reads 0 in every capture).
constexpr uint64_t kInvalidRef = 0xFFFF;
inline bool ref_valid(uint64_t r) { return (r >> 32) != 0; }

// A result, a record slot or a tracked-table entry (0x1C bytes).
struct ScoutEntry {
  uint64_t ref = kInvalidRef;  // +0
  uint32_t code = 0xD;         // +8 the position code the player was found for (0xD in the tracked table)
  uint32_t grade = 0;          // +0xC 6/7/8, set only by the mode-byte-1 path; stack garbage (0 in the captures) otherwise
  uint32_t date = 0xFFFF;      // +0x10 the day found (Date_Invalid in the tracked table)
  uint32_t club = 0xFFFFFFFFu; // +0x14 the player's slot-0 team handle
  uint8_t flag = 0;            // +0x18 1 for a result
  std::array<uint8_t, 3> pad{};  // +0x19, never written by the step
};

// One of the component's three scout records (0x1E4 bytes at component +0xA48).
struct ScoutRecord {
  uint64_t ref = kInvalidRef;  // +0 the record's chosen player (written by the mode-byte-1 path only)
  uint32_t w8 = 0;             // +8 carried
  uint32_t position = 0xD;     // +0xC position class: 0..12 a position, 0xD any
  uint32_t kind = 0;           // +0x10 how the codes are chosen (0 weakest lineup positions, 1 lineup players' positions, 2..5 fixed lists)
  uint32_t flags = 0;          // +0x14 low byte: nationality/league filter row key; 0x300: value and wage limits; 0x400, 0x800: no-result marks
  uint32_t mode = 0;           // +0x18 which players are accepted (1 rating, 2 age curve, 3 and 4 skills, other: the first)
  uint32_t w1c = 0;            // +0x1C carried (the caller's "active" flag)
  std::array<ScoutEntry, 16> slots{};  // +0x20 the found players, a free slot has an invalid ref
  uint32_t last_day = 0;       // +0x1E0 today's date after a step
};

// The scout component's block that the dumps hold, plus the list the step appends to.
struct ScoutBlock {
  std::array<ScoutRecord, 3> records{};
  std::array<ScoutEntry, 32> tracked{};  // block +0x5AC: players already found (ScoutComponent_IsTracked rejects them)
  std::vector<ScoutEntry> found;         // component +0xA68: every result of a step, appended in order (mode byte 1: the one kept)
  // Component +0xE8: the best current rating per position 0..12 of the user club, their maximum (13, never lowered) and the mean of the
  // non-zero positions (14). Runtime state: zero after a load (probe 81 leg A), rebuilt by scout_update_ratings; read by record mode 1.
  std::array<uint32_t, 15> ratings{};
};

// Data of the step that neither the World nor MlTables holds. `filter_rows` comes from the exe (0x1427EA780, 25 rows of 4 words: key,
// league area, two regions); the rest from EditData (platform/pc/editdata.h).
struct ScoutTables {
  std::array<std::array<uint32_t, 4>, 25> filter_rows{};
  bool filter_loaded = false;
  std::map<uint32_t, uint8_t> country_region;  // country id -> record +0x48 bits 22..24 (EditData +0x1843F20, 0x4C bytes each)
  uint8_t first_country_region = 0;            // the table's first record answers for an unknown id (EditData_GetCountryRecord)
};

struct ScoutStepInput {
  const ml::MlTables* tables = nullptr;
  const ScoutTables* scout = nullptr;
  const ClubPlan* plan = nullptr;  // the user club's agent plan (FUN_140EE1920): TierOf reads it
  uint8_t mode = 0;                // the step's mode byte (param_3)
};

struct ScoutStepReport {
  bool ran = false;               // the user club exists and the record index is valid
  size_t next_calls = 0;          // Random_Xorshift128_Next calls (the shuffles)
  size_t below_calls = 0;         // Random_Xorshift128_Below calls (the k draw at 0x140F1EABA)
  size_t found = 0;               // results written
  std::vector<std::string> issues;  // unported branches met
  // Diagnostics for tests: per player reaching the TierOf call (player index, tier), and the codes.
  std::vector<std::pair<uint32_t, int>> tiers;
  std::vector<uint32_t> codes;
  std::vector<uint32_t> candidates;  // the list L (player indices) before its shuffle
  std::vector<ScoutEntry> results;   // the result list R before the write-back (before the mode-byte-1 shuffle)
  size_t preference_calls = 0;     // FUN_140F1CB00 calls (mode byte 1)
  size_t code_shuffles = 0;          // players for whom the code list was shuffled
  size_t excluded = 0;               // the exclusion list's size
  uint32_t k = 0;
};

// FUN_140F1D080 (ScoutComponent_CallerB, on every gated day but the season start): the user club's XI as Team_AutoSelectLineup picks it in
// context mode 2 (the same lineup as the user's plan), each starter rated at his slot's position (condition 2). A position first met in
// this call takes the starter's rating, a repeated one keeps the higher; ratings[13] keeps the highest ever; ratings[14] becomes the mean
// of the non-zero positions 0..12. Positions outside the XI keep their old values. The branch over the club's matched transfer offers
// (they raise positions by max, FUN_140B195C0's container) is not ported. shortcut: the host models no transfer offers involving the
// user club, so the branch has no input; port it with the user transfer path. Fidelity: exact on probe 81 leg A (three days, no offers).
void scout_update_ratings(const ml::World& w, const ml::MlTables& t, ScoutBlock& block);

// Runs the step for record `index` (0..2) on `block`, drawing from `rng`. The World is read only.
ScoutStepReport scout_step(const ml::World& w, ScoutBlock& block, size_t index, const ScoutStepInput& in,
                           pes::competition::Xorshift128& rng);

// FUN_140F1BA30 (ScoutComponent_CallerB, every gated day, before the date check): per record, wipes the slots whose player is flagged
// (+0x13C bit 26), has changed club (slot-0 team != the slot's), or is in an open user-club negotiation (FUN_140F1CC60: status 1, 3 or
// 4 in the tracker's three lists); then, when more than 7 slots are filled, wipes the slots of the three oldest finds (stable by date).
// A wiped slot that is the record's chosen player clears that too. Draws nothing. `negotiating`: the refs of the user club's open
// negotiations. shortcut: the host models no user-club negotiations (T7 A7), so it passes none; feed them with the user transfer path.
// Fidelity: exact on probe 81 leg A (no change) and probe 90 (manipulated inputs: 9 cases byte for byte, every wipe path but the
// negotiation one, which stays read-only: probable).
void scout_upkeep(const ml::World& w, ScoutBlock& block, const std::vector<uint64_t>& negotiating);

// Native ref of player record `idx`: index | id << 32.
inline uint64_t native_ref(const ml::World& w, uint32_t idx) { return uint64_t(idx) | uint64_t(w.players[idx].id30) << 32; }

}  // namespace pes::scout

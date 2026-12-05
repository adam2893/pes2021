// The user club's scout component state (component +0xA48 records, block +0x5AC tracked table, +0xA68 list, +0xE8 ratings) and the
// step's static tables. Plain data: the World holds a ScoutBlock (World::scout) and MlTables the ScoutTables; the logic is in
// scout_step.h and scout_day.h. Field meanings: see the comments below and private-reference/b3/notes.md.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <vector>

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

}  // namespace pes::scout

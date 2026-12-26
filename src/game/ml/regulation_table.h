// Constructor stage K5a (docs/ml-constructor-plan-2026-11-20.md sections 14-15): the live regulation table a career runs on (EditData
// +0xC12E9C, 0x314-byte records, count +0xD0BCF4), as Competition_RegulationLoader_BuildTable (0x1414F1480) builds it at load from
// CompetitionRegulation.bin, Competition.bin, CompetitionKind.bin and CompetitionEntry.bin. Each record goes through
// Competition_RegulationLoader_ParseRecord (0x1414F7E80); its setters were mapped by emulation (src/tools/oracles/tab_setters.py).
//
// The rule (decompile, checked field by field against probe 54):
//   1. Every file row is a record (count = file rows). Main rows (u16 +6 == 0) are sorted by ((dword +0x10 >> 18) & 7) << 16 | comp << 20
//      | id; each links to its sorted neighbours: prev (+0x7A) is the previous main's id when its own stage bits are non-zero, next
//      (+0x78) the next main's id when that one's stage bits are non-zero (else 0xFFFF). Mains are parsed in that order.
//   2. A main's teams: the previous main's list when it is of the same competition, else the competition's CompetitionEntry rows in
//      (slot - 1) | comp << 8 order, as handles id << 14 (-1 for ids from 0x40000), at most 48. Its parent (+0x76) is -1.
//   3. Child rows (u16 +6 = parent id) are sorted by the same key and parsed after the mains: parent, next and prev from the parent's
//      row, no teams, +0x230 copied from the parent's record, and the 6-bit type remapped through RegulationRules::child_type.
//   4. The table is sorted by id.
// Fields: see build_regulation_table. Not built: the name (+2, language dependent), +0x2FE (left as is when the competition's field is
// 0), +0x310 to +0x313 (not read by the port).
#pragma once
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "formats/pesdb/pesdb.h"

namespace pes::ml {

struct RegulationRules {  // the exe's tables
  std::array<uint32_t, 4> pot_key{};   // 0x14297D290: +0x230 of a main by Competition.bin dword +4 >> 19 & 3
  std::array<uint32_t, 8> region{};    // 0x14297D270: w300 bits 25-28 by Competition.bin byte 6 & 7
  std::array<uint32_t, 2> w300_mid{};  // 0x14297D268: w300 bits 16-18 by regulation dword +0x10 >> 30 & 1
  std::vector<std::pair<uint32_t, uint32_t>> child_type;  // 0x142979AC0, 11 pairs: a child's file type -> its live type (no match: kept)
  // EditData owner +0x50 object +0x3FCCE, w300 bits 0-15 of every record: the ball id, set from the data by regulation_ball (0x16 on
  // vanilla data and in every dump; the default is that value for callers without data).
  uint16_t owner_word = 0x16;
  std::array<uint32_t, 8> no_link_types{};  // 0x142979EB8 (FUN_1414CFBC0): types that never take a linked regulation's teams (K5b)
};

struct Regulation {
  int id = 0;           // +0
  int comp = 0;         // +0x80
  int parent = -1;      // +0x76
  int next = -1;        // +0x78 (-1 = 0xFFFF)
  int prev = -1;        // +0x7A
  int link = -1;        // +0x7C: file u16 +4 when kind is 1 (0 -> -1)
  int below = -1;       // +0x7E: file u16 +0 when kind is 1 (0 -> -1)
  int kind = 0;         // +0x84: CompetitionKind.bin byte 1 bits (main 3-5, child 0-2) mapped 1->2, 2->3, 3->1, 4..6 kept, else 0
  uint32_t w230 = 0;    // +0x230
  uint32_t w2f4 = 0;    // +0x2F4: dword +0x10 >> 21 & 7
  uint32_t w2f8 = 0;    // +0x2F8: dword +0x10 >> 5 & 0xF (0 from 9)
  uint32_t w300 = 0, w304 = 0, w308 = 0, w30c = 0;  // packed words (bits per field in regulation_table.cpp)
  std::vector<uint32_t> teams;  // +0x170 handles; their count is w308 bits 16-22
};
inline int period_of(const Regulation& g) { return int(g.w308 >> 23 & 0x3F); }

// Records in table order (ascending id). Competition.bin rows are found by id (byte 5; the last row of an id wins), CompetitionKind.bin
// rows by id (byte 0).
std::vector<Regulation> build_regulation_table(const std::vector<pesdb::CompetitionRegulation>& regs,
                                               const std::vector<pesdb::Competition>& comps,
                                               const std::vector<pesdb::CompetitionKind>& kinds,
                                               const std::vector<pesdb::CompetitionEntry>& entries, const RegulationRules& rules);

// RegulationRules::owner_word as the Ball/BallCondition loader (0x1414F0710, the first step of the pesdb load) sets it: the ball id (u16 +0)
// of the last BallCondition.bin row (8 bytes) whose condition (byte +4 & 0x3F) is 0x1A; with no such row, the id (u16 +0) of the first
// ball record (0x8C bytes). Inputs are the unwrapped files.
uint16_t regulation_ball(const std::vector<uint8_t>& ball_condition, const std::vector<uint8_t>& ball);

}  // namespace pes::ml

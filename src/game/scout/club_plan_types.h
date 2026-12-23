// The CPU agent's plan of a club (built by scout/club_plan.h). Plain data: the World keeps the agent's plans (AgentState::plans).
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace pes::scout {

// Flag bits of a plan entry (+0x1C), as FUN_140F5DF70 and FUN_140F5D030 set them.
enum PlanFlag : uint32_t {
  kAboveAverage = 0x02,  // rating >= the starters' average + 5
  kStarter = 0x04,       // in the formation's first 11 slots
  kCover = 0x08,         // within 5 of the weakest starter he could replace, or better
  kBelowCover = 0x10,    // 5 to 10 under that starter
  kYoungAbove = 0x20,    // under 20 with a rating over 0x40
  kYoung = 0x40,         // under 20 with a rating of 0x40 or less
  kSurplus = 0x80,       // more than 10 under; cleared when another bit is also set (flags > 0x80)
};

struct PlanEntry {
  uint32_t player = 0;     // player index
  uint8_t slot = 0xFF;     // formation slot holding his squad index (0..39), 0xFF none
  uint8_t rating = 0;      // Player_GetPositionRating at his registered position (code 0xD), condition level 2
  int reg_pos = 0;         // Player_GetField 0: registered position (0..12)
  int slot_pos = 13;       // plan entry +0x14: a starter's formation position, else the position he covers (FUN_140F5D030; 13 = none)
  int age = 0;             // Player_GetField 0x2D
  uint32_t flags = 0;
};

struct ClubPlan {
  uint32_t team = 0xFFFFFFFFu;     // handle
  uint8_t tier = 0;                // the club-ranking byte +0xE (the first entry's when the club has none: FUN_140DE2310 returns the table)
  std::array<uint8_t, 13> starters_at{};  // plan +0x188: starters per formation position
  std::array<uint8_t, 13> low{};          // plan +0x195: the lowest starter rating per formation position (0x6D = none)
  uint8_t average = 0;             // plan +0x1A2
  std::vector<PlanEntry> squad;    // plan +8, squad order
  // Plan +0x20: the starters (squad indices), by formation slot. shortcut: the order of the game's starter list (FUN_140F5E120) is read as the
  // slot order; only ties between equal values in the layer processes' scans depend on it.
  std::vector<uint32_t> starters;
  // FUN_140F5D7F0: indices into `squad` sorted by rating, highest first (the MSVC introsort, so equal ratings keep the game's order).
  std::vector<uint32_t> by_rating;
  // FUN_140F5D4F0: the 13 per-position lists (indices into `squad`, in by_rating order): a starter in the list of his formation position,
  // a non-starter (formation position 13) in the list of his registered position.
  std::array<std::vector<uint32_t>, 13> by_pos;
  uint32_t id_sum = 0;             // sum of the squad's record ids when the plan was built (what the rebuild test 0x140F5DA70 compares)
};

}  // namespace pes::scout

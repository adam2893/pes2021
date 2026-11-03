// Season start: which events fire today and which regulations they bring in.
// Port of Competition_Season_EventDriver's selection step (FINDINGS 2026-11-03, include list source).
// fidelity: behavioural (decompile + one runtime capture; the game's vector growth and erase order are not reproduced).
#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace pes::competition {

// One row of the season event table (5 x i32 in the game data).
struct SeasonEvent {
  int32_t key = 0;
  int32_t day = -1, year = -1;    // first trigger: day of the year, year (-1 = any)
  int32_t day2 = -1, year2 = -1;  // second trigger
};

// One row of the include table: a regulation id and the event key that brings it in.
struct IncludeEntry {
  uint16_t regulation_id = 0;
  int32_t event_key = 0;
};

struct SeasonSelection {
  std::vector<int32_t> events, events2;      // keys whose first / second trigger fired
  std::vector<uint16_t> include, include2;   // regulation ids for each list, in table order
  bool empty() const { return events.empty() && events2.empty(); }
};

// The event loader (Competition_SeasonEvents_Load) adds 1 to year and year2 of key-13 rows when the
// date year is 2020 or 2021. Apply to the raw table before select_season.
// shortcut: the game also skips the bump when the packed date equals a runtime global
// (Competition_SeasonEvents_LastBumpDate, unread), upgrade when that global is known.
void apply_loader_year_bump(std::vector<SeasonEvent>& events, uint16_t date_year);

// Master League creation keeps a regulation unless (FINDINGS 2026-11-03 regulation drop):
// its id is 149, 150, 157, 158 or 177 (hard-coded in the game), or its 6-bit class is 0 or 49..53.
// shortcut: the game also checks two runtime-only conditions (an edit flag plus record bit 21, and a 6-bit
// field at record +0x30c bits 7-12 must be non-zero and not 0x1d); no row of the shipped data needs
// them, port them when a row does.
bool ml_keeps_regulation(uint16_t id, uint8_t ml_class);

// day: the save's day counter. year: calendar year. any_year: the game's "match any year" mode.
// existing: regulation ids present in the save; entries naming other ids are skipped.
// Before 2020 nothing fires (the game checks year > 2019).
SeasonSelection select_season(std::span<const SeasonEvent> events, std::span<const IncludeEntry> entries,
                              std::span<const uint16_t> existing, uint16_t day, uint16_t year, bool any_year);

}  // namespace pes::competition

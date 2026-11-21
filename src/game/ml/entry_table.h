// Constructor stage K5a (docs/ml-constructor-plan-2026-11-20.md sections 14-15): the competition-entry key table a career is built
// on (EditData +0xD0BD04, 123 key lists), as the pesdb loader Pesdb_BuildEntryTable (0x1414F6E20) builds it at load. Pure logic on plain
// data; the exe's tables come in through EntryRules. The setup does not change the table (probe 54 at Competition_MLSetup_Run entry
// equals probe 52 at creation, 123 of 123 keys).
//
// The rule (decompile, checked against probe 54):
//   1. Teams in name order (MSVC std::sort on the Team.bin name, +0x170). A team's key is EntryRules::category_key[category] for
//      categories below 10 (Team.bin +0x4C >> 28); where that is kNoKey, a national team (Team.bin dword +0x50 negative) gets its
//      confederation key (Country.bin byte 5: 2 -> 0, 5 -> 1, 6 -> 2, 4 -> 3, 3 and 7 -> 4; a country not in Country.bin uses the first
//      record's), and a non-national team of a confederation-5 country gets key 75. The team is appended to that key's list.
//   2. CompetitionEntry rows sorted (MSVC std::sort) by the 16-bit key (slot byte - 1) | competition << 8. Each competition, at its
//      first row, takes its key (`comp_key`); it fills that list only if the list is still empty then (the first competition to claim a
//      key wins), appending its rows' teams in sorted order.
//   3. The aggregate keys, in EntryRules order: each list is the sorted union (ascending, no duplicates) of its source keys' lists.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace pes::ml {

inline constexpr int kNoKey = 0x7B;  // 123 keys, 0..0x7A

struct EntryTeam {
  uint32_t id = 0;
  std::string name;        // Team.bin +0x170 (the sort key)
  int category = 0;        // Team.bin +0x4C >> 28
  bool national = false;   // Team.bin dword +0x50 < 0
  int confederation = -1;  // Country.bin byte 5 of the team's country (the first Country.bin record's when the country is unknown)
};
struct EntryRow {  // one CompetitionEntry.bin row
  uint32_t team = 0;
  int comp = 0;    // byte +8
  int slot = 0;    // byte +9
};
struct EntryRules {
  std::array<int, 10> category_key{};                       // exe table 0x14297D090
  std::vector<std::pair<int, std::vector<int>>> aggregates;  // destination key, source keys (exe tables 0x14297D0B8 ... 0x14297D240)
};

// The 123 key lists (keys absent from the map are empty). `comp_key`: competition id -> entry key (kNoKey or absent: no key).
std::map<int, std::vector<uint32_t>> build_entry_table(const std::vector<EntryTeam>& teams, const std::vector<EntryRow>& rows,
                                                       const std::map<int, int>& comp_key, const EntryRules& rules);

}  // namespace pes::ml

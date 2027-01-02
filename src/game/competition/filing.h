// Match filing draws: the kick-off slot (Competition_Calendar_PickMatchSlot) and the venue (Competition_Match_PickVenue)
// that Competition_Calendar_FileMatchOnDay draws for every match record it files (FINDINGS 2026-11-08 "match filing").
// Pure logic: the platform layer supplies the tables read from the exe and the stadium data from the edit data.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "competition/league_order.h"

namespace pes::competition {

// One row of Competition_KickoffConfig_Table: `share` (row +0x100) and kick-off lists (HHMM) by row offset: 0x70 and
// 0x80 for league-type regulations (share hit / miss), 0x90 0xA0 0xB0 0xC0 0xD0 0xF0 0xE0 for knockout rounds
// 0x2E 0x2F 0x30 0x33 0x34 0x35 0x36.
struct KickoffRow {
  int id = 0;
  int key = 0;              // row +4: the regulation's entry-table key (club slot), read by 0x1414CE170 through 0x1414FDD60
  uint32_t share = 0xFFFFFFFFu;
  bool in_cup = false;      // row +0x28: a stage of the cup when it is played for itself (0x1414CAB50); the qualifying ties are none
  bool awards = false;      // row +0x29: the competition gives season awards (0x1414CFB90)
  int promoted = 0, relegated = 0;  // row +0x30 / +0x34: clubs that go up from / down out of the league (0x1414CE140 / 0x1414CCBD0)
  uint32_t title = 0xFFFFFFFFu;     // row +0x40: a text of the game, what the competition's own page is called (0x1414CB830)
  uint32_t format = 0xFFFFFFFFu, eligibility = 0xFFFFFFFFu;  // row +0x44 / +0x48: texts of the game, how a league is played (0x1414CB630) and what its places give a right to (0x1414CB860)
  int music = 0;            // row +0x68: the kind of music of its menus (0x140E9FE70), 0: the list of songs
  std::map<int, std::vector<int>> lists;
  std::vector<int> prizes;  // row +0x18 pointer / +0x20 count: the stage prize list (units of 100 EUR), best first
  std::vector<int> links;   // row +8 pointer / +0x10 count: u16 regulation ids (0x1414CA4C0 takes the first live one of type 6)
};
// Rows in table order plus the alias table (child regulation ids that use their parent's row, 28 entries).
struct KickoffTable {
  struct Alias { int id = 0; std::vector<int> members; };
  std::vector<KickoffRow> rows;
  std::vector<Alias> aliases;
  const KickoffRow* find(int reg) const;  // Competition_KickoffConfig_Get: the first row with the id or an alias listing it
};

struct Slot { bool night = false; int hour = 0, minute = 0; };

// Competition_Calendar_PickMatchSlot: reg_type = regulation +0x84, round = match round bits. For types other than 3:
// Below(100) against the row share picks list 0x70 (below) or 0x80; type 3 picks the list of the round code. Then
// Below(list size) picks an HHMM entry; an empty list draws Below(2) for 15:00 or 19:00. night = hour > 16.
Slot pick_match_slot(const KickoffTable& t, int reg, int reg_type, int round, Xorshift128& rng);

struct VenuePair { uint16_t stadium = 0; int kind = 0; int weight = 0; };  // stadium table entry {id, regulation kind, weight}

struct VenueData {
  std::vector<uint16_t> stadiums;    // ids of existing stadiums
  std::vector<VenuePair> pairs;      // table order
};
// FUN_14154e6c0's two pick tables (resolved regulation 0x29: 4 stadiums; 0x2A round 0x33: 3), read from the exe.
struct VenueFixed { std::vector<int> pick4, pick3; };

// What the venue code reads of a match's regulation: +0x84 type, +0x80 kind, +0x76 parent id (-1 none), and for the
// resolved (parent else own) regulation its id and kind.
struct VenueReg { bool found = false; int type = 0, kind = 0, parent = -1, resolved_id = -1, resolved_kind = 0; };

// FUN_14154fc70: does the game pick a venue for this match? leg = match leg tag (2 = single leg).
bool venue_needed(const VenueReg& r, int round, int leg);

// Competition_Match_PickVenue for a match that needs one. home/away: team handles (kInvalidTeamHandle = side unknown),
// stadium: team record +0x294 (-1 for an unknown side). Returns a stadium id (0x1D when nothing fits).
int pick_venue(const VenueData& v, const VenueFixed& f, const VenueReg& r, int reg, int round, uint32_t home, uint32_t away, int home_stadium,
               int away_stadium, Xorshift128& rng);

}  // namespace pes::competition

// Constructor stage K6e (docs/ml-constructor-plan-2026-11-20.md section 27): the round fixture records the season build leaves in EditData
// (+0xD65F64: 2000 records of 0x208 bytes) and each regulation's round index list (+0x88), derived from the World instead of stored in it.
// Read 2026-11-22:
//  * Competition_FixtureRecord_Allocate (0x141579DB0): a (regulation, round) record takes the first free record (regulation -1, round code
//    0x37), appends its index to the regulation's +0x88 list and raises the round count; +0 = regulation, +0x204 = entry count | round
//    code << 26.
//  * An entry (16 per record, 0x20 bytes from +4): home, away, two match ids (+8, +0xA), a word regulation | round code << 16 | index << 22
//    (+0xC), and four link words (+0x10 next, +0x14 unused here, +0x18 / +0x1C the two earlier entries feeding it). The record clear
//    (0x140AF1DB0) leaves sides invalid, ids 0xFFFF and every word 0x07F7FFFF (index 0x1F = free).
//  * Leagues (Competition_FixtureBuilder_EmitLeague 0x1413F4430): per match in creation order, the entry of the same pair in either order
//    (0x1414E32C0), else the first free entry (0x1414E3430) with index = its position; the match id goes to +8 and +0xA becomes 0xFFFF
//    (0x1414D6420 mode 2).
//  * Knockouts (Competition_Knockout_EmitTie 0x1413F54B0): the entry whose index is the tie's bracket position (0x1413438C0), else the first
//    free one (0x1413F4910); the sides are set when the entry is new; leg 0 -> +8, leg 1 -> +0xA, single leg -> +8 and 0xFFFF.
//    Competition_Knockout_LinkRounds (0x1413F5B70): entry i links (+0x10) to entry i >> 1 of the first later round that has it, and that
//    entry links back at +0x18 (i even) or +0x1C (i odd).
// The match records are the World's (record index order = creation order); the knockout bracket positions come from the same
// competition::knockout_matches call refile_regulation makes. At creation every record is free, so records are numbered from 0 in
// allocation order.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

struct FixtureEntry {
  uint32_t home = 0xFFFFFFFFu, away = 0xFFFFFFFFu;
  uint16_t id8 = 0xFFFF, id10 = 0xFFFF;
  uint32_t word = 0x07F7FFFFu;
  std::array<uint32_t, 4> link{0x07F7FFFFu, 0x07F7FFFFu, 0x07F7FFFFu, 0x07F7FFFFu};
};

struct FixtureRecord {
  int reg = -1;
  uint32_t code = 0x37;  // the round code (+0x204 >> 26)
  std::vector<FixtureEntry> entries;  // in record order; the rest of the 16 are free
};

struct FixtureRecords {
  std::vector<FixtureRecord> records;               // record index = position (allocation order from a free table)
  std::map<int, std::vector<uint32_t>> round_index;  // regulation -> its +0x88 list
};

// The records of the regulations in `regs` (filing order), from w.matches and w.reg_teams.
FixtureRecords fixture_records(const World& w, const CompetitionTables& t, const std::vector<int>& regs);

// Competition_Season_OnCompetitionEntered's two competition lists, from its calls in order (`entered`, CreationBuildReport::entered) and
// the live lists (read 2026-11-22):
//  * 0x14134A920: each valid team of the regulation's live list gets the regulation in its list at team +0x2EC (15 entries of 0x14, id at
//    +0), unless already there or full, when 0x141548510 holds: type (+0x84) 1, 5 or 6, or id 9, 41, 77 or 104; else no child regulation
//    (+0x76 parent) and not type 4 with +0x230 == 0. (0x14134A540 then copies the +0x2EE byte between split-league stages: 0 at creation.)
//  * 0x1413AC0B0: the regulation joins each of 32 lists of 200 (EditData +0x178951C, stride 0x640, 8-byte entries, id at +4) unless
//    already there or full.
std::map<uint32_t, std::vector<int>> team_competitions(const World& w, const std::vector<int>& entered);  // team handle -> ids (at most 15)
std::vector<int> entered_competitions(const std::vector<int>& entered);                                  // one of the 32 lists (at most 200)

}  // namespace pes::ml

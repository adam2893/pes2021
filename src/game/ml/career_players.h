// Constructor stage K1 (docs/ml-constructor-plan-2026-11-20.md): the player records and development records of a new Master League career,
// built from installed-data inputs. Pure logic on plain data; src/platform/pc/career_files.h reads the inputs. Nothing here draws.
//
// Built from the files and checked against the probe 52 creation boundary (Arsenal, 1 July 2020; tests/game/career_players_test.cpp):
// age, Player_GetField values 0x00-0x28 and 0x29/0x2C/0x2D/0x30, the 44 skill flags, field27 (= getter 0x27), field28, the injury
// resistance, gk, nationality (f144), f149, the constants (stamina 100, condition 2, days out 0, nothing played), the creation fame and wage
// at the player's file club (before the setup's loan and transfer steps, as the game orders it), and the state nibble 0 for a player with a
// club. Everything else is a placeholder named in BuiltPlayers::provisional, never presented as the game's value.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/career_budgets.h"
#include "ml/ml_day.h"
#include "team/rating.h"

namespace pes::ml {

struct PlayerFile {  // one Player.bin record as the creation reads it, plus the club the files assign it to
  uint32_t id = 0;
  std::array<int32_t, pes::team::kGetters> getters{};  // Player_GetField 0x00..0x28
  int rating = 0;        // rating at the registered position (byte)
  int age = 0;
  int cls = 0;           // field 0x30
  int field28 = 0;
  int injury_res = 0;    // field 0x29
  int field_2c = 0;      // field 0x2C
  uint64_t skills = 0;   // fields 0x40..0x7F
  int nationality = 0;   // record +0x144 (f144)
  int value_bonus = 0;   // record +0x149
  uint32_t stored_wage = 0;
  uint32_t file_club = 0;  // Team.bin id of the first ranked club whose roster lists the player, 0 = none
};

struct BuiltPlayers {
  std::vector<Player> players;                   // in the order given
  std::vector<pes::team::DevSamplePlayer> dev;   // parallel to players
  std::set<std::string> provisional;             // compare_worlds field names holding placeholders (pass to compare_worlds)
  size_t state_unknown = 0;                      // players without a club: their state nibble (1 to 4 in the game) is a placeholder 1
  // Ids of the players without a club. The creation keeps only some of them (1,326 of 1,934 in probe 52) by a rule not known, so no file
  // field separates the kept ones: these players are not confirmed members of the career. Squads, transfers, the youth intake and
  // competition selection must not use them until the rule is read (the K3 decision).
  std::set<uint32_t> selection_unresolved;
};

// `clubs`: every ranked club (rank byte and tier for the fame and wage at the file club).
BuiltPlayers build_players(const std::vector<PlayerFile>& in_record_order, const std::map<uint32_t, CareerClub>& clubs);

}  // namespace pes::ml

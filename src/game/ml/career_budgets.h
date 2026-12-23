// A new Master League career's starting budgets for the user club, from installed-data inputs: the budget squad, each member's
// creation fame, wage and value, then initial_budgets (Finance_InitBudgets). Pure logic on plain data; the platform layer
// (src/platform/pc/career_budgets.h) fills the inputs from the game files. Nothing here draws or touches world state.
// fidelity: exact on the three probe 52 careers (Arsenal twice at 1 July 2020, Vasco da Gama at 1 January 2020), from game files
// only (tests/game/career_budgets_test.cpp), and on probes 58 and 60 (tests/game/creation_constructed_test.cpp).
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "ml/initial_budgets.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct CareerPlayer {      // one Player.bin record, with what the setup derives from it
  uint32_t id = 0;
  uint32_t loan_owner = 0;    // owning club team id while on loan in the file, 0 = none
  uint32_t loan_end = 0;      // YYYYMMDD
  uint32_t contract_end = 0;  // YYYYMMDD, 0 = none
  int rating = 0;             // rating at the registered position (byte)
  int age = 0;
  int position = 0;           // registered position
  int cls = 0;                // field 0x30
  int value_bonus = 0;        // record +0x149
  uint32_t stored_value = 0;  // record +0x174
  uint32_t stored_wage = 0;   // record +0x170
  uint32_t file_club = 0;     // the first ranked club whose PlayerAssignment roster lists the player, 0 = none
};

struct CareerClub {
  int rank_byte = 0;               // club_rank_byte of its rank in the club ranking built from the files (0 = not ranked)
  uint32_t rank = 0;               // its rank in that ranking (1 = best; 0 = not ranked)
  uint32_t strength = 0;           // the strength it is ranked by (competition::club_strength)
  int tier = 0;                    // Team.bin tier
  uint32_t preset = 0;             // Team.bin preset transfer budget (team record +0x644)
  std::vector<uint32_t> roster;    // PlayerAssignment roster, player ids
  uint32_t captain = 0;            // player id of the first roster row with the PlayerAssignment captain flag (0 = none)
};

// The squad Finance_InitBudgets (0x141566150, read 2026-11-22) values: the club's roster entries (team +0x14C, count +0x426) whose
// player is not on loan (+0x14A bit 0 clear: !on_loan), then every player in record order who is on loan (+0x14A bit 0)
// and whose +0x160 owner is the club. Player ids (+0x30), in that order. The World is the setup's (after the loan steps, K3).
std::vector<uint32_t> budget_squad(const World& w, uint32_t team_handle);

// Starting budgets of club `team_id`: fame (state 0, the player's file club), wage (creation_wage at the file club) and value
// (finance_player_value at the user club, stored bytes = current age and rating) per squad member, then initial_budgets.
// `clubs` holds every ranked club (the fame and wage use the rank byte and tier of the player's file club).
// `squad`: budget_squad's player ids.
InitialBudgets career_starting_budgets(const std::map<uint32_t, CareerPlayer>& players, const std::map<uint32_t, CareerClub>& clubs,
                                       uint32_t team_id, const std::vector<uint32_t>& squad, float level_factor);

}  // namespace pes::ml

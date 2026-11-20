// A new Master League career's starting budgets for the user club, from installed-data inputs: the budget squad, each member's
// creation fame, wage and value, then initial_budgets (Finance_InitBudgets). Pure logic on plain data; the platform layer
// (src/platform/pc/career_budgets.h) fills the inputs from the game files. Nothing here draws or touches world state.
// fidelity: exact on the three probe 52 careers (Arsenal twice at 1 July 2020, Vasco da Gama at 1 January 2020), from game files
// only (tests/game/career_budgets_test.cpp). See budget_squad for the one rule inferred from the user clubs only.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "ml/initial_budgets.h"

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
  int tier = 0;                    // Team.bin tier
  uint32_t preset = 0;             // Team.bin preset transfer budget (team record +0x644)
  std::vector<uint32_t> roster;    // PlayerAssignment roster, player ids
};

// The squad Finance_InitBudgets values: the club's roster members not on loan from another club, plus the players the club owns
// that are loaned out. An owned player whose loan ended before the start date is back at the club when he still has a contract,
// and without one he is a free agent and not counted (Arsenal's 5 loaned-out players of probe 52: 4 and 1).
// shortcut: inferred from the user clubs of probe 52 only; the setup's loan and transfer steps (unported) move about 790 other
// players, so this does not give CPU clubs' squads. Upgrade when those steps are ported.
std::vector<const CareerPlayer*> budget_squad(const std::map<uint32_t, CareerPlayer>& players, uint32_t team_id, const CareerClub& club,
                                              uint32_t start_date);

// Starting budgets of club `team_id`: fame (state 0, the player's file club), wage (creation_wage at the file club) and value
// (finance_player_value at the user club, stored bytes = current age and rating) per squad member, then initial_budgets.
// `clubs` holds every ranked club (the fame and wage use the rank byte and tier of the player's file club).
InitialBudgets career_starting_budgets(const std::map<uint32_t, CareerPlayer>& players, const std::map<uint32_t, CareerClub>& clubs,
                                       uint32_t team_id, uint32_t start_date, float level_factor);

}  // namespace pes::ml

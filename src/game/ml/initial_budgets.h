// The user club's starting transfer and wage budgets: Finance_InitBudgets (0x141566150), run when a Master League career
// is created (from Finance_UserClubSetup) and when a club is reset (from Finance_InitClub).
// fidelity: exact for the arithmetic (ported instruction by instruction: integer sums, the signed /16 of the value mean,
// single-precision float products and truncation), checked on the three probe 52 careers (tests/game/initial_budgets_test.cpp).
// Inputs the caller must supply: the squad's player values (Finance_Player_Value 0x141569090, not ported) and wages (+0x15C),
// the team's preset transfer figure (+0x644, writer unread), its tier (+0x63C bits 5-8) and the budget level factor
// (Finance_BudgetLevelFactor[level]). The function draws nothing and touches no world state.
#pragma once
#include <cstdint>
#include <vector>

namespace pes::ml {

struct InitialBudgets {
  int32_t transfer = 0;  // EditData +0x16ECBF4, units of 100 EUR
  int32_t wage = 0;      // EditData +0x16ECC08
};

// `values` and `wages` hold one entry per squad member (the club's own players not loaned out, then its players loaned out
// elsewhere), in any order; the game sorts both largest first and uses the first 16 of each.
// `preset` is the team's +0x644; when at least 1 it replaces the value mean. `tier` is 0..15 (0 = no tier adjustment).
// shortcut: with fewer than 16 squad members the game reads past the end of its arrays (heap contents); this port counts the
// missing entries as 0. Never seen in a probe; revisit if a club with a squad under 16 is ever captured.
InitialBudgets initial_budgets(std::vector<uint32_t> values, std::vector<uint32_t> wages, int32_t preset, uint32_t tier,
                               float level_factor);

}  // namespace pes::ml

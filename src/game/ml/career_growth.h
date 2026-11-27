// The setup's growth words: FUN_1412DBE20, which FUN_1412E2F50 (the first step of Competition_MLSetup_BuildRankings after
// MLSetup_NormalizeLoanEnds) runs for every player record in record order. The word is EditData +0x1676324 + 4 x index
// (Player::growth; Player::age_adj is its bits 24-27): bits 0-8 the growth factor x 100, bits 9-16 the decline factor x 100, bits 17-23
// the potential, bits 24-27 the age adjustment. One Random_Xorshift128_Below(100) per record with a valid ref (probe 65 / 65b: 17,289
// of FUN_1412E2F50's 18,842 advances). Read from the decompiles of FUN_1412DBE20, Player_AgeCurveHelper (0x141532120, with its second
// argument 0x6C) and Player_ClassCapped (0x141517BC0).
#pragma once
#include <array>
#include <cstdint>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::ml {

// One record's word. `old_word` is the record's word before the step (its age adjustment shifts the age-curve column); 0 at creation.
uint32_t creation_growth_word(const pes::team::DevSamplePlayer& d, int age, uint32_t old_word, const pes::team::RatingTables& rating,
                              const pes::team::RegenTables& regen, const GrowthTables& t, pes::competition::Xorshift128& rng);

// Every record with a valid ref (Player::id30 != 0), in record order: Player::growth and Player::age_adj.
void creation_growth(World& w, const MlTables& t, pes::competition::Xorshift128& rng);

// The rest of FUN_1412E2F50 in Master League: MLUser_Player_InitTraining(ref, 1) (0x1415305F0) for the user club's squad (roster
// order), then the records on loan (+0x14A bit 0) whose loan owner (+0x160) is the user club, then the records in state 3 (the list of
// FUN_140EEA000(10), record order). A player gets an entry in the 82-entry training table (+0x1676324 + 0x493EC, FUN_141530880) once;
// each new entry takes one Below(10000) per ability of the 28-id list (MLSeason_DevAbilityOrder's 25 and 0x1429829E0's 3), the five
// goalkeeper abilities (0x10, 0x1C-0x1F) only with the goalkeeper flag (field 0xD). Probe 65b: 66 entries, 1,553 advances.
// The table's values are not modelled (the World holds no training table; nothing in the host reads it): the draws are consumed. When the
// 82 entries are taken, MLUser_TrainingTable_Allocate (0x141530880) frees the first entry, in slot order, of a player outside the user
// team (team slot 0) who is neither in state 3 nor loaned; else of a loaned player whose loan owner (+0x160) is the user team; else of a
// loaned player at the user team; the new player takes that slot and draws. With none it gets no entry and no draw. Returns the number of
// evictions. fidelity: the eviction is read, not exercised by a capture (probes 52-65b hold 66 entries or fewer).
size_t creation_training_draws(const World& w, pes::competition::Xorshift128& rng);

}  // namespace pes::ml

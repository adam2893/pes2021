// The user training rules over the user player table (World::training, EditData +0x1676324 + 0x493EC): PlayerDev_TrainingAmount
// (0x141534290), PlayerDev_TrainingApply (0x14153FA50) and PlayerDev_TrainingCapPairs (0x14153F950), read from their disassembly
// (private-reference/b10/notes.md, FINDINGS "B10 step 3"). The user-team development pass (D2b, FUN_141328ED0) calls the last two on
// gate-A days. They write only the record's category-pair scores (+0x151..+0x154) and draw nothing. Fidelity: exact by static read;
// not yet checked against captures (the D2b acceptance does that).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "team/dev_sample.h"
#include "team/development.h"

namespace pes::ml {

using TrainingTables = pes::team::TrainingTables;

// UserPlayerTable_Find (0x140AC6840) with the record's own key (+0x2C: record index, player id): the player's entry, or nullptr when the
// record's id is 0 or no slot holds the key (slots compare the record index and the id only).
const World::TrainingEntry* find_training_entry(const World& w, uint32_t idx);

// PlayerDev_TrainingAmount(key, &ability, &listed, kind, raw) for a key whose entry is `e` (nullptr: not in the table). With raw false
// and kind 0x1E the entry's kind is used. Entry kind 0x16: each row of another kind in 0x17..0x1D adds weights[kind - 0x17] x amount;
// entry kinds 0x17..0x1D multiply their own rows by weights[kind - 0x17]; otherwise the multiplier is 1. Sum over the rows of the
// ability (`listed` set when any row names it).
int training_amount(const World::TrainingEntry* e, int ability, int kind, bool raw, const TrainingTables& tt, bool* listed = nullptr);

// PlayerDev_TrainingApply: for a player in the table, each of the 29 ability entries (DevTables::entries) whose amount a (ability id =
// ability_ids[slot], slot 0x1A when the slot is >= 0x1D; kind 0x1E) is not 0 raises its four categories c < 8 by
// trunc(round_half_away(float(8, 7, 6, 5 by slot) x float(a / 100) x factor[0] of c's row (1.0 when none) x apply_scale)), low byte,
// through raise_category_capped. Nothing for a player not in the table.
void training_apply(pes::team::DevSamplePlayer& d, const World::TrainingEntry* e, const pes::team::DevTables& t, const TrainingTables& tt);

// PlayerDev_TrainingCapPairs: the first caps row whose key is style_keys[field 0x3B] (key 0 for a style above 0x15); each of its four
// categories c < 8 is raised by 8 through raise_category_capped. Any player (no table lookup).
void training_cap_pairs(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t, const TrainingTables& tt);

// The table's lifecycle (private-reference/b10/notes.md "session 83"). Only the fields World::TrainingEntry holds are written; the entry's
// other bytes, the record word at +0x1676324 + 0x186A4 (FUN_141535470 / FUN_141535700) and the second table at +0x72B24 (FUN_14152FE10 /
// FUN_141531560) are not modelled.

// MLUser_TrainingTable_Allocate's eviction (0x141530880) when all 82 entries are taken: over the entries' players in slot order, the
// first who is outside `user_handle`'s team (team slot 0), not in state 3 and not loaned; else the first loaned player whose loan owner
// (+0x160) is that team; else the first loaned player at it. Returns the position in `occupants`, or occupants.size() when none.
size_t training_evict_slot(const World& w, const std::vector<uint32_t>& occupants, uint32_t user_handle);

// MLUser_TrainingTable_Remove (0x1415314D0): the player's entry, if any, becomes a free slot (clear 0x141534730: the invalid key and the
// fill's zeros). Called by MLUser_OnPlayerLeaves (0x140F069E0) for every message type but 1, and by FUN_140FABDB0 for a youth-list
// (state 3) player's move record of kind 5 to a team other than the user's. Fidelity: exact by static read (probe 48: 25 of 25 removals).
void training_remove(World& w, uint32_t idx);

// MLUser_Player_InitTraining (0x1415305F0): MLUser_TrainingTable_Allocate gives the player the first free entry in slot order (else the
// evicted one, training_evict_slot; else none); a NEW entry draws one Below(10000) per ability of MLUser_TrainingAbilityList (the five
// goalkeeper ids 0x10, 0x1C-0x1F only with field 0xD) into its accumulator (MLUser_TrainingTable_Accumulate from 0: the value itself),
// then sets the accumulator of each position field (FUN_1414E1FA0 order) to 10000 when the field is 2 and 5000 when 1, and of each
// skill field 60..107 that is set to 10000. Then, for any entry, MLUser_Training_SetKindWeights (FUN_141534940): weights 0, +0x103 and
// +0x104 = 5, kind = MLUser_Training_DefaultKind, whose body (relocated 0x144AE14D0) is not allowlisted: the kind is left as it was and
// *issue says so (unsupported). Returns whether a new entry was made. Fidelity: probe 48's 20 youth picks exact except the kind.
bool training_init(World& w, uint32_t idx, const pes::team::SeasonDevTables& season_dev, pes::competition::Xorshift128& rng, std::string* issue);

}  // namespace pes::ml

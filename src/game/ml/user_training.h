// The user training rules over the user player table (World::training, EditData +0x1676324 + 0x493EC): PlayerDev_TrainingAmount
// (0x141534290), PlayerDev_TrainingApply (0x14153FA50) and PlayerDev_TrainingCapPairs (0x14153F950), read from their disassembly
// (private-reference/b10/notes.md, FINDINGS "B10 step 3"). The user-team development pass (D2b, FUN_141328ED0) calls the last two on
// gate-A days. They write only the record's category-pair scores (+0x151..+0x154) and draw nothing. Fidelity: exact by static read;
// not yet checked against captures (the D2b acceptance does that).
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"
#include "team/dev_sample.h"

namespace pes::ml {

struct TrainingTables {
  std::vector<std::array<int32_t, 3>> amounts;  // 364 x {ability getter id, training kind, amount}   0x142982B50
  std::vector<std::array<int32_t, 5>> caps;     // 21 x {style key, 4 categories}                    0x1429859D0
  std::vector<int32_t> style_keys;              // 22 style keys by playing style (field 0x3B)      0x142979080
  float apply_scale = 0.0f;                     // TrainingApply's last factor                       0x142598578
  bool complete() const { return amounts.size() == 364 && caps.size() == 21 && style_keys.size() == 22; }
};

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

}  // namespace pes::ml

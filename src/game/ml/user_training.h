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
// What both handlers take from a player who leaves the manager's club or his youth list: the training entry and the squad-meter row (0x14156B920).
void user_player_gone(World& w, uint32_t idx);

// MLUser_Training_DefaultKind (Windows stub 0x141531250, relocated body 0x144AE14D0, not allowlisted) for a player SetKindWeights has
// already found in the record table: key = PlayerDev_StyleKey (style_keys[field 0x3B], 0 for a style above 0x15); key 0 or above 21 gives
// 0, keys 1..21 map through MLUser_Training_DefaultKindHelper's pair table (identity except 14 -> 15, 15 -> 17, 17 -> 18, 18 -> 14).
// Source: the PS4 eboot's twins (0x1B525F0, helper 0x1B52720, read-only tables 0x33AA6F0 / 0x33AA890; db/seeds/ps4/functions.tsv), read
// because the Windows bodies are not readable; DefaultKind's 30 (record not found) cannot occur behind SetKindWeights' gate. Windows
// corroboration: 4,233 user-table kinds in 64 probe dumps all equal this map, every key 0..21 present (private-reference/b10/diag_kind_all.txt).
// Fidelity: behavioural (PS4 reading + Windows captures), not a Windows static read.
int training_default_kind(const pes::team::DevSamplePlayer& d, const TrainingTables& tt);

// MLUser_Player_InitTraining (0x1415305F0): MLUser_TrainingTable_Allocate gives the player the first free entry in slot order (else the
// evicted one, training_evict_slot; else none); a NEW entry draws one Below(10000) per ability of MLUser_TrainingAbilityList (the five
// goalkeeper ids 0x10, 0x1C-0x1F only with field 0xD) into its accumulator (MLUser_TrainingTable_Accumulate from 0: the value itself),
// then sets the accumulator of each position field (FUN_1414E1FA0 order) to 10000 when the field is 2 and 5000 when 1, and of each
// skill field 60..107 that is set to 10000. Then, for any entry, MLUser_Training_SetKindWeights (FUN_141534940): weights 0, +0x103 and
// +0x104 = 5, kind = training_default_kind, style (+0x158) = PlayerDev_StyleKey, style_progress (+0x15C) = 0x28 when the style is
// non-zero, else 0 (style_progress0, +0x160, untouched). Returns whether a new entry was made. *issue is left untouched (no unsupported step remains).
// Fidelity: probe 48's 20 youth picks exact, kinds included (regen_test E1).
bool training_init(World& w, uint32_t idx, const pes::team::SeasonDevTables& season_dev, const TrainingTables& tt, pes::competition::Xorshift128& rng,
                   std::string* issue);

// The manager's choice of a training kind (0x140B390F0, called by the training menu 0x140B38A60; static): 0 balanced, 1 to 21 the way to a playing style.
// The menu offers a style only to a player who can play one of its positions (0x141534A60). False without a change otherwise, or without an entry.
bool training_kind_allowed(const World& w, uint32_t player, int kind, const TrainingTables& tt);
bool set_training_kind(World& w, uint32_t player, int kind, const TrainingTables& tt);
// Kind 0x16, focused training: up to five points on shooting, passing, dribbling, defence, speed, strength and goalkeeping (entry +0xFC, the points left
// at +0x103; 0x140B38C70). False without a change for a negative number or more than five in all.
inline constexpr int kFocusedTraining = 0x16, kFocusPoints = 5;
bool set_focused_training(World& w, uint32_t player, const std::array<int, 7>& points);

// The manager's choice of a skill to learn (World::TrainingEntry::skill; the menu 0x140C7AFD0 / 0x140BAD520 keeps one target in the squad): `field` 60..107,
// or kNoSkill to stop. False without a change for a player who is not in the table or already has the skill; who may learn it is ml/training_view.h's skill_candidates.
inline constexpr int kNoSkill = 0x6C;
bool set_skill_training(World& w, uint32_t player, int field);
// The end of MLSeason_DevelopAll (0x1412E2770, 1 July and 1 January): the target of a player who is not at the user's club any more goes.
void drop_skill_targets(World& w);

// The days a player needs for a skill (0x1415316A0 with 0x14153B020): the skill's, 10 fewer when his team role has trait 2, 5 fewer when a player of his
// club has trait 3.
int skill_training_days(const World& w, const DevelopmentTables& t, uint32_t player, int field);
// Skill training in ML_UserClub_DailyStep (0x1412E0CC0 with 0x1412DCAE0): the first entry with a target whose player is not injured gains 10000 / sessions
// for each of the step's days (sessions: skill_training_days); a rest smaller than one more day is given at once. At 10000 the player has the skill, kSkillLearned is posted and the target cleared.
void skill_training_step(World& w, const DevelopmentTables& t, uint32_t days);
// The days still to go for the skill an entry trains (0x1415316A0).
int skill_training_days_left(const World& w, const DevelopmentTables& t, const World::TrainingEntry& e);

// ML_UserClub_DailyPointsRoll (0x1412DF260; called by ML_UserClub_DailyStep 0x1412E3500 with its day span `days`; decompile read
// 2026-12-06, private-reference/b10b/notes_u9.md; probable). For each entry in slot order whose key's record exists and is at the user club
// (team slot 0, MLUser_WeeklyStep_PlayerTest 0x1412DC400): the target style is the DefaultKindHelper's style for the kind (kind -> style,
// the inverse of training_default_kind's map; 0 for kind 0, 30 or above 21). Unchanged target 0: +0x158 and +0x15C cleared and, kind
// non-zero, +0x160; a changed target is stored and both progresses cleared. Skipped: target 0 or 22 with a kind; kind 0 with StyleKey 0;
// record byte +0x148 set. Progress (+0x15C, or +0x160 when the kind is 0) at 40 or more: the key joins the list (kind 0 always; else when
// the record's StyleKey differs from the target). Below 40 the game takes `days` Below(100) draws against a threshold built from entry
// bytes +8..+0x15 and the match minutes (live match object, else the team tactic): neither input is modelled, so the draws are taken,
// the progress is left as it is and *issues says so (unsupported, no invented threshold). Then one Below(100); with a non-empty list and
// a draw below 50, Below(list size) picks a key whose record gets playing style style_of_key[target] (sub_1414C04A0); the Notify history
// append (sub_1412DB4D0, +0x16C6CF0) is World::training_news. Returns the picked record index, or -1.
int training_points_roll(World& w, const TrainingTables& tt, uint32_t days, pes::competition::Xorshift128& rng, std::vector<std::string>* issues);

// World::training_news (the queue +0x16C6CF0, 0x1412DB4D0), which the mails of the next stop tell. The end of ML_UserClub_DailyStep puts it in the order of
// the kinds (0x1412DB9A0); what the same step's end of a month appends after that stays last.
void sort_training_news(World& w);
// The end of a month (0x1412E2C10), called just before a date of the next month is reached: each player's rating against the one of a month ago, and whose
// skill will be learned within that month. In an August career the first one is at the end of July.
void month_training_report(World& w, const DevelopmentTables& t);

// MLUser_Training_DefaultKindHelper's kind -> style branch (PS4 0x1B52720, idx_by_kind table): kinds 1..21 -> their style key (the
// inverse of training_default_kind's map), anything else 0.
int training_kind_style(int kind);

}  // namespace pes::ml

// The manager's game plan: what the original's page changes, as rules on a working copy of his club's record. Read from the Windows binary (the page's
// object 0x1436F38A0; FINDINGS 2026-12-31, the game plan). fidelity: behavioural, static; the formations of the list are checked against the page itself.
//
// A page takes a copy of his Team, changes it by the functions below and gives it to set_game_plan when it is left, as the original writes the whole record.
// `block` is one of the three "Preset Tactics"; the eleven, the bench, the takers and the captain are common to them. A formation index above 0 counts only in
// a block that is fluid.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml::plan {

// The positions a player may take at a place, `none` where there is none: one at the wings (centre back, winger back or forward), one in the middle. A team has
// one of each full back, winger and side midfielder at most.
inline constexpr uint8_t kNoPosition = 13;
struct Positions { uint8_t side = kNoPosition, middle = kNoPosition; };
Positions positions_at(const pes::team::TacticBlock& block, size_t formation, size_t slot, uint8_t depth, uint8_t across);
// Moves a slot; false for the goalkeeper's, a place off the pitch's part for field players, or a position the place does not allow. In a block that is not
// fluid the three formations stay the same.
bool place_slot(pes::team::TacticBlock& block, size_t formation, size_t slot, uint8_t depth, uint8_t across, uint8_t position);
// Two slots other than the goalkeeper's change their places and positions: one is dropped upon the other. In this formation alone, also in a block that is
// not fluid: the original leaves the hidden two as they were (seen in the running game when "Fluid Formation" was switched on after it).
bool exchange_places(pes::team::TacticBlock& block, size_t formation, size_t a, size_t b);

// Whether a man may go from a position to another by the lines that are left: 2 to 5 defenders, 1 to 6 midfielders, 1 to 5 forwards.
bool lines_allow(const pes::team::TacticBlock& block, size_t formation, uint8_t from, uint8_t to);

// "4-2-3-1": the lines of the defenders, holding and other midfielders and forwards, without empty ones. whole: as the list has it, "4-5-1 ( 4-2-3-1 )".
std::string formation_text(const pes::team::TacticBlock& block, size_t formation, bool whole = false);

// The parts of the pitch that stay dark while a man is taken or dragged, because he can play none of their positions (`can_play` by position, 0: not).
struct Zone { uint8_t depth0, depth1, across0, across1; };   // both ends in it
std::vector<Zone> dark_zones(const std::array<int, 13>& can_play, bool dragged);

// "Formation Change". Row 0 is the formation he came with (`stored`). Then without the switch "Fluid Formation" the kChosenPresets formations, which all three
// formations of the block become; with it two rows that copy another formation of the block, and the list for the shown one alone.
size_t formation_rows(const pes::team::TacticBlock& block);
bool choose_formation(pes::team::TacticBlock& block, const pes::team::TacticBlock& stored, size_t shown, size_t row);

// "Simple Settings": the nine ready-made styles, 0 to 8 (the original counts from 3). Each sets formations and some of the instructions.
inline constexpr size_t kStyles = 9;
bool choose_style(pes::team::TacticBlock& block, size_t style);

// The codes of "Advanced Instructions" in the order of the original's list, 0 first: for the options 0 and 1 (attack), 2 and 3 (defence).
std::span<const uint8_t> instructions(size_t option);
enum class Names : uint8_t { nobody, own_player, opponent };
Names instruction_names(uint8_t code);   // whom an instruction has to name
// `player`: his roster index, a starter other than the goalkeeper. An instruction about an opponent needs a match and is refused here.
bool set_instruction(Team& plan, size_t block, size_t option, uint8_t code, std::optional<uint8_t> player = {});
// What the page does when it opens: an instruction about an own player who is no longer among the ten is taken back.
void drop_lost_instructions(Team& plan);

bool set_switch(pes::team::TacticBlock& block, size_t flag, bool on);
bool set_slider(pes::team::TacticBlock& block, size_t slider, uint8_t value);

// Two slots change their players; captain, takers and those who join the attack follow by the original's rules. False when a player who cannot play would come
// into the eleven.
bool exchange(const World& w, Team& plan, size_t block, size_t a, size_t b, const pes::team::RatingTables& rating);

// What the page writes at a man: his rating at a position (0 to 12) whatever his form, and how good he is for one of the six takers' roles or, kJoins, at
// joining the attack. `player`: his number in the career.
inline constexpr size_t kJoins = 6;
int rating_at(const World& w, uint32_t player, int position, const pes::team::RatingTables& rating);
int role_ability(const World& w, uint32_t player, size_t role, const pes::team::RatingTables& rating);

// "Player Settings". `player`: a roster index of the eleven.
bool set_captain(Team& plan, uint8_t player);
bool set_taker(const World& w, Team& plan, size_t role, uint8_t player, const pes::team::RatingTables& rating);
bool set_joins(Team& plan, size_t place, uint8_t player);   // kNoTaker: nobody

// "Auto-Select Lineup" and the choice by ability, form or without preference (match::kLineupByAbility ...); 1 repairs only. `cap`: the substitutes of the match.
void choose_lineup(const World& w, Team& plan, size_t block, int mode, const pes::team::RatingTables& rating, int cap = 0x17);

// "Data Management". Loading puts his men back where they still are in the squad and fills the rest by the repair.
World::StoredPlan store(const World& w, const Team& plan);
void load(const World& w, Team& plan, const World::StoredPlan& from, const pes::team::RatingTables& rating);
void restore_default(const World& w, Team& plan, const Team& stored, const pes::team::RatingTables& rating);  // "Default"

}  // namespace pes::ml::plan

namespace pes::ml {
// Writes the plan into his club's record. False, and nothing changes, when it is not his club's, or not a plan of its squad. In a
// world without a manager every team's counts as his.
bool set_game_plan(World& w, const Team& plan);
void set_simple_plan(World& w, bool simple);
bool store_game_plan(World& w, size_t place, const Team& plan);   // into one of his three places
}  // namespace pes::ml

// Private helpers shared by the Master League implementation files (src/game/ml/*.cpp). Not part of the public API (ml_day.h);
// a helper used by one file only stays in that file.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"
#include "team/development.h"
#include "transfer/transfer_model.h"

namespace pes::ml::detail {

// The player's rating from his abilities (team/rating.h player_rating over the world's dev fields).
int rating_of(const World& w, uint32_t idx, const MlTables& t);

// Morale lives in PlayerRecord +0x13C bits 18..24; Player::morale is its decoded copy. Every write goes through here so the two agree.
inline void set_morale(Player& p, int m) { p.morale = m; p.w13c = (p.w13c & ~(0x7Fu << 18)) | uint32_t(m) << 18; }

// The ids of the 25 abilities the development changes, in DevPlayer::ability order; to_dev / from_dev copy them between the world and a DevPlayer.
inline constexpr int kAbilityIds[pes::team::kDevAbilities] = {0xE, 0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                                                              0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
pes::team::DevPlayer to_dev(const World& w, uint32_t idx);
void from_dev(World& w, uint32_t idx, const pes::team::DevPlayer& d);

// The transfer model's view of the clubs, the budgets written back, and the deals applied to the world (player_moves.cpp).
pes::transfer::World transfer_world(const World& w, const MlTables& t);
void store_budgets(World& w, const pes::transfer::World& tw);
// mark: summer-window deals set +0x13C bits 4 and 5 on the mover.
size_t apply_deals(World& w, const MlTables& t, const std::vector<pes::transfer::Deal>& deals, bool mark = true);
int club_contract_month(const World& w, uint32_t team);

// The wage rule (finance.h player_value) for record `idx` at club `team` (-1 = none) with the rating given (season_switch.cpp).
int32_t wage_rule(const World& w, uint32_t idx, int rating, int32_t team);

// Sends the loans that have ended by `today` back to their owners; club_of is kept up to date (player_moves.cpp).
size_t return_loans_with(World& w, std::vector<int32_t>& club_of, uint32_t today);

// Competition record helpers shared by the competition rules and run_day (competition_rules.cpp): the winner of a decided tie from its last
// leg, one group child's table (complete when every record is played), dropping regulations' records (before_year: only records dated
// earlier), a season-table day's date, adding a record at the lowest free index, and a record's leg rules from its regulation.
uint32_t tie_winner(const Match& m);
std::vector<uint32_t> group_order(const World& w, int id, bool& complete);
void drop_regs(World& w, const std::vector<int>& regs, int before_year = 0);
uint32_t table_date(const World& w, int day);
uint32_t add_record(World& w, Match m);
void set_rules(const World& w, Match& m, int leg);

}  // namespace pes::ml::detail

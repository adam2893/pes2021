// The players' shirt numbers in their clubs and national teams (Player::shirt and nation_shirt; the original keeps them beside the squad, team +0x29A, one
// per place).
//
// A player who joins a club gets a number by the original's rule (0x141527490, called by MLTransfer_Player_AddToTeam 0x140F13E90): the number he had when
// the career was made (Player::shirt_wanted) when it is free, else the first free one of a short list for his position, else the lowest free one that is
// not kept for others. The manager exchanges numbers on the page "Edit Player Number" (0x140B7F4E0).
// Compared with captured careers: 129 of 129 players who joined between memory dumps one to three days apart (stage UI-4).
//
// A national team goes by the same rule with the number the player has there in the game's files (Player::nation_shirt_wanted); only the squads named when the
// career is made are numbered 1 to 23 (ml/national_squads.h).
//
// The computer clubs' coaches never change a number, as in the original (79,688 kept numbers of 79,688 in the same dumps).
#pragma once
#include <cstdint>
#include <map>
#include <utility>

#include "ml/ml_day.h"

namespace pes::ml {

inline constexpr uint16_t kHighestShirt = 998;     // the highest number the rule gives
inline constexpr uint16_t kNoShirtLeft = 999;      // what it gives when none is free

// The number the rule gives `player` in `team`, a club or a national team. Himself, when he is already in the squad, does not count as a holder.
uint16_t shirt_for(const World& w, const Team& team, uint32_t player);
// He has joined the club: Player::shirt by the rule.
void give_shirt(World& w, const Team& team, uint32_t player);

// A new career: every club player gets the number of his row in the game's files ((Team.bin id, player id) -> number), or one by the rule when he has none
// there, and wants to keep it (the setup, 0x14126C640). The national teams' rows give the number wanted there (0x141563F20), but only to
// players without a club: in a captured new career 1,141 have one and all 906 with a club and a national team have none.
void creation_shirts(World& w, const std::map<std::pair<uint32_t, uint32_t>, uint16_t>& file_numbers);
// A save from before the numbers were kept: every club player gets one by the rule, in the order of the squads.
void complete_shirts(World& w);
// The same for the national squads.
void complete_nation_shirts(World& w);

// The player takes `number` in `team`, his club or his national team; whoever has it gets his. False when he is not in its squad or the number is not 1 to 999.
bool change_shirt(World& w, const Team& team, uint32_t player, uint16_t number);

}  // namespace pes::ml

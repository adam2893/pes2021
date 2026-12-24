// What a player is able to do with the ball at this kick: one number for the ability and one for the opponents who disturb him.
// Ports AnimePlayer_GetKickAbility (0x14071D770) and AnimePlayer_GetKickPressure (0x140723320).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <array>
#include <optional>

#include "match/kick_spin.h"

namespace pes::match {

struct NearbyOpponent {
  float distance_squared = 0;  // metres
  float direction = 0;         // degrees, from the player to him
  float facing = 0;            // degrees
  uint8_t doing = 0;           // kind of action
  uint8_t state = 0;           // of his movement, see Kicker::state
  bool goalkeeper = false;
};
using NearestOpponents = std::array<std::optional<NearbyOpponent>, 3>;  // nearest first

// 0 to about 1: the ability that fits the kick, with skills, weak foot and the turn of the body.
float kick_ability(const Kicker& kicker, const KickSpinSetting& setting, bool stance_counts = true);

// 0 free to 1.
float kick_pressure(const Kicker& kicker, const KickSpinSetting& setting, const NearestOpponents& opponents);

}  // namespace pes::match

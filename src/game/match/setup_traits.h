// A player of the match engine from what a career hands over (match_interface.h).
#pragma once
#include "match/match_interface.h"
#include "match/player_frame.h"

namespace pes::match {

// His abilities as they stand in his data. Not in it: what his form, his place, his energy and a late entry change during a match (0x14092AF10, not
// ported), and what belongs to the user's controller (`help`, `skill_controls`).
PlayerTraits traits_of(const SetupPlayer& player);

}  // namespace pes::match

// One frame of one player who moves without touching the ball: what he is to do becomes steps on the pitch.
// Source: the order of the parts in PES2021.exe 1.01.00 is in docs/me/slice-b.md ("Path of a steered player").
// fidelity: the parts as their headers say. Behavioural here: the feet, which only decide on which side some turns begin, are taken as beside each
// other, because the engine does not pose skeletons.
#pragma once

#include "match/match_state.h"
#include "match/player_command.h"

namespace pes::match {

// What stays the same during a match.
struct MoveSetting {
  const anim::AnimationData& animation;
  const MoveConstants& constants;
};

// A player as his data and condition have him in this frame.
struct PlayerTraits {
  Runner runner;
  float height = 180.0f;  // cm
};

// Moves the player as `order` asks. `match`: the state of play and the pitch; the ball's path is taken from the state.
void move_player_frame(MatchState& state, int player, const MoveOrder& order, const PlayerTraits& traits, const MoveMatch& match, const MoveSetting& setting);

// The same for a player whom a user steers with a controller; `order_from` gives the order.
PlayerOrder steer_player_frame(MatchState& state, int player, const Pad& pad, const PlayerTraits& traits, const MoveMatch& match, const MoveSetting& setting);

}  // namespace pes::match

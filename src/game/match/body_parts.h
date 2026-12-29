// What the ball meets of the players: rods on their bones, and which of them it flies through.
// Source: PES2021.exe 1.01.00: 0x1408C42B0 (whose plain body counts), 0x1404641B0 and 0x1404644D0 (who gets the finer one), 0x14081DA30 (the state of each
// part), 0x141B999E0 (how the parts move).
// fidelity: on the original's poses pelvis, trunk and legs lie where its own do, within 1 mm. Arms, neck and head are a few centimetres off, as his running
// form and the looks of his head are not ported.
// shortcut: how long a rod of the finer body is follows from his size; the original takes his own proportions, up to 4 mm more or less. Upgrade: his looks.
#pragma once

#include <array>
#include <span>
#include <vector>

#include "match/ball_collision.h"
#include "match/ball_contacts.h"
#include "match/player_frame.h"

namespace pes::match {

// Whose bodies they are.
struct Cast {
  std::span<const PlayerTraits, kPlayers> traits;
  const anim::AnimationData& animation;
  float rate;  // frames of the match per second
  Performer performer(size_t player) const;
};

// Three players at a time who are close to somebody get a finer body. After everybody has moved.
void share_finer_bodies(MatchState& state, const Cast& cast);

// All rods the ball can meet in this frame, in the order the original has them. `finer_before`: MatchState::finer_body of the last frame. `holder`: the
// player who has the ball in his hands; it flies through everybody else.
std::vector<BodyPart> rods_at_ball(const MatchState& state, const std::array<float, kPlayers>& finer_before, const Cast& cast, int holder = kNoPlayer);

// MatchState::limbs. After everybody has moved and before the ball does.
void follow_limbs(MatchState& state, const MoveMatch& match, const Cast& cast);
// The last step of a part in metres per frame; none for a part that the plain body does not have.
Vec3 limb_step(const LimbMotion& limbs, int32_t part);

// How the parts are turned that answer the ball by their own direction.
Limbs limbs_of(const PlayerBody& body);
Hips hips_of(const PlayerBody& body, const Performer& performer);

}  // namespace pes::match

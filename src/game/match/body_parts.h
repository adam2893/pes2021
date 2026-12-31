// What the ball meets of the players: rods on their bones, and which of them it flies through.
// Source: PES2021.exe 1.01.00: 0x1408C42B0 (whose plain body counts), 0x1404641B0 and 0x1404644D0 (who gets the finer one), 0x14081DA30 (the state of each
// part), 0x141B999E0 (how the parts move).
// fidelity: on the original's poses pelvis, trunk and legs lie where its own do, within 1 mm. Arms, neck and head are a few centimetres off, as his running
// form and the looks of his head are not ported.
// A goalkeeper's plain body has forearms and hands, too: the original's own rows, compared with its rods in a recorded save, all within 0.1 mm.
// shortcut: how long a rod of the finer body is follows from his size; the original takes his own proportions, up to 4 mm more or less. Upgrade: his looks.
#pragma once

#include <array>
#include <optional>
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
std::vector<BodyPart> rods_at_ball(const MatchState& state, const std::array<float, kPlayers>& finer_before, const Cast& cast, const std::array<int32_t, 2>& goalkeepers, int holder = kNoPlayer);

// One player and what of him is there for the ball.
struct BallBody {
  const PlayerBody& body;
  const Performer performer;
  bool goalkeeper = false, finer = false;
};
// The parts he plays the ball with (BallParts::takes) that it meets on its way in this frame, a bit for each.
uint32_t parts_met(const BallBody& him, const BallParts& parts, const Vec3& from, const Vec3& to, float rate);

// A joint on the pitch, turned as the original has it: x along the bone, of a hand to the fingers. 
struct BodyJoint {
  Vec3 at;
  anim::Rotation turned;
  Vec3 with(const Vec3& spot) const;           // a point that is fixed to it, metres
};
bool has_joint(int32_t part);                  // 0x14351E540: the original keeps none for a thigh, an upper arm or a forearm
std::optional<BodyJoint> joint_of(const PlayerBody::Shown& shown, int32_t part, const Performer& performer);
Vec3 palm_of(const PlayerBody::Shown& shown, bool left, const Performer& performer);   // 0x1406EAEB0

// How a part lies to the ball and how far it has moved in this frame. 0x1406E6D10
struct PartAtBall { Vec3 normal{0, 0, 1}, step; };
PartAtBall part_at_ball(const BallBody& him, int32_t part, const Vec3& ball);

// MatchState::limbs. After everybody has moved and before the ball does.
void follow_limbs(MatchState& state, const MoveMatch& match, const Cast& cast);
// The last step of a part in metres per frame; none for a part that the plain body does not have.
Vec3 limb_step(const LimbMotion& limbs, int32_t part);
// The same up to the pose of this frame, which `follow_limbs` only sees after everybody has moved. The original settles a touch after the poses (0x1409F17EB).
Vec3 limb_step_in_touch(const MatchState& state, size_t player, const Performer& performer, int32_t part);

// How the parts are turned that answer the ball by their own direction.
Limbs limbs_of(const PlayerBody& body);
Hips hips_of(const PlayerBody& body, const Performer& performer);

}  // namespace pes::match

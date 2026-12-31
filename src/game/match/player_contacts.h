// The players of a match meet: who is pushed how far, and who staggers or falls from it.
// Source: PES2021.exe 1.01.00, 0x140933AD0 with 0x140844CB0 (asked before the players act), 0x1406F9B70 (balance), 0x1408C48C0 (the push after they have moved).
// A frame: everybody is judged by the contact that the last frame left and acts; then the bodies that overlap in their new poses push each other.
// fidelity: the rules as their headers say. Behavioural here: how far the joints are carried off counts as the push itself (the original's physics adds up to
// half of it in the frames after the first). Not ported: referee, goal frame and boards.
// Legs: three players at a time who are close to somebody have a finer body with shins and feet (MatchState::finer_body); it holds the pose of the frame
// before and meets the other's finer body in the same pose, but his trunk in the new one. Everybody else has two shins, 1 cm thicker, in the new pose. On the
// original's poses all 11 contacts of finer legs that were compared agree within 3 mm, and those of plain shins within 4 mm (docs/me/slice-c.md).
// shortcut: shoulders and chests of two finer bodies that touch (end of 0x1408C31C0) are missing. Matters in a crowd.
#pragma once

#include <array>
#include <optional>
#include <span>
#include <vector>

#include "match/body_parts.h"
#include "match/contact_record.h"
#include "match/player_frame.h"
#include "match/stagger_start.h"

namespace pes::match {

// The part of him that is to touch the ball in his clip, the last one stays when it is over; 19: none.
inline constexpr int32_t kNoLimb = 19;
int32_t limb_at_ball(const anim::MotionInfo& info, const PlayerMovement& motion, int32_t touch);
// The part whose movement counts for the ball: that of the clip's first touch, also at the second one; in a clip without a touch, as a run is, part 1. 0x1406B0180 as 0x1406E6D10 asks it
int32_t limb_with_ball(const anim::MotionInfo& info, const PlayerMovement& motion);
// He reaches out with a leg that brings others down. `frame`: of his clip.
bool reaches_out(const anim::MotionInfo& info, const PlayerMovement& motion, const PlayerAction& action, int32_t frame, float rate);

class PlayerContacts {
 public:
  // `published`: a copy of the state before anybody acts in this frame.
  PlayerContacts(const MatchState& published, std::span<const PlayerTraits, kPlayers> traits, const MoveMatch& match, const PlayerSetting& setting)
      : state_(published), traits_(traits), match_(match), setting_(setting) {}

  // What the last contact does to him; for move_player_frame. What only his own rules know (gait, fade) is filled in there.
  std::optional<StaggerSituation> judge(int player) const;
  // After everybody has moved.
  void push(MatchState& state) const;
  // The rods the ball can meet, for AroundBall::rods. Last of all. `holder`: rods_at_ball.
  std::vector<BodyPart> rods(MatchState& state, int holder = kNoPlayer) const;

 private:
  bool plays(size_t player) const { return state_.bodies[player].now.clip >= 0; }
  Vec3 step(size_t player) const { return state_.motion[player].position - state_.motion[player].position_before; }
  Vec3 joint(size_t player, const Vec3& in_body) const;
  int32_t frame(size_t player) const;
  Collider collider(size_t player) const;
  Collision collision(size_t player) const;
  Reach reach(size_t player, size_t other) const;
  ContactStance stance(const MatchState& state, size_t player) const;
  BodyInContact body(size_t player) const;
  struct Limb { int32_t part; Rod rod; };
  std::vector<Limb> legs(const MatchState& state, size_t player) const;
  // How far the contact of the frame before moves him back along his way, before anybody is pushed in this one.
  Vec3 set_back_by_contact(const MatchState& state, size_t player) const;
  ContactRecord meet(const MatchState& state, size_t player, std::span<const TrunkContact> trunks) const;

  const MatchState& state_;
  std::span<const PlayerTraits, kPlayers> traits_;
  const MoveMatch& match_;
  const PlayerSetting& setting_;
};

// Mark 2 of an action's state: he lies or crouches (0x1406F6CE0).
bool near_ground(const PlayerMovement& motion, const PlayerBody& body, float size);
// Whether his movement has him in the air in this frame of its clip: the jump of a clip, or for one who staggers the place where he was hit. 0x1406F9B70 (0x1406FA154)
bool is_in_the_air(const anim::MotionInfo& info, const PlayerMovement& motion, const PlayerAction& action, int32_t frame, float rate);

}  // namespace pes::match

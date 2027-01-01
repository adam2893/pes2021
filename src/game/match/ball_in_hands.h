// The ball in a goalkeeper's hands: where it is in every frame, and how it goes from the hold of one movement to that of the next.
// Source: PES2021.exe 1.01.00, 0x1406EF340 (its place), 0x140748470 (a hand takes it), the end of 0x1406B8340 (while he walks).
// fidelity: behavioural, compared with recorded saves, throws and punts (docs/me/slice-c.md).
#pragma once

#include "match/match_state.h"
#include "match/player_frame.h"

namespace pes::match {

inline constexpr int32_t kPassesOver = 220;   // clip of both arms, with which the ball goes from one hand to the other or to a new hold
inline constexpr float kPassTime = 0.1f;      // seconds of it until the new hold has the ball

// Clips in which he stands or walks with the ball in his hands. 0x1406B8340, 0x14074A3E0
constexpr bool walks_with_ball(int32_t clip) { return clip == 1718 || clip == 1720 || clip == 1727 || clip == 1731 || clip == 1735; }

// The part of him that holds the ball in a clip, by the number of the hold. 0x1406B0840
int32_t holding_part(const anim::MotionInfo& info, int32_t clip, bool mirrored, int32_t hold);
// The present clip's hold has the ball from now on, if that is one of a hand. 0x140748470
void take_in_hand(CaughtBall& caught, const PlayerMovement& motion, const anim::MotionInfo& info);

// What the arms do to pass the ball on; told before move_body.
struct ArmsOrder {
  enum What { nothing, begins, ends } what = nothing;
  bool mirrored = false;
};
void order_arms(const ArmsOrder& order, CaughtBall& caught, PlayerBody& body, float rate);
bool passes_over(const CaughtBall& caught, const PlayerBody& body);   // the clip runs and has not been told to end

// A frame of ordinary movement with the ball in his hands, once its clip is known and before move_body. With another style than that for it he lets go of the ball.
ArmsOrder walk_with_ball(CaughtBall& caught, const PlayerBody& body, const PlayerMovement& motion, const Performer& performer);

// While he saves, picks up or plays the ball he does not take it out of his penalty area or over the goal line with him: his step of this frame when it would go there. 0x1407558C0
// `from_line`: how much farther than the ball itself he stays away from the goal line.
std::optional<BodyOrder::Glide> stays_in_area(const PlayerAction& action, const PlayerMovement& motion, const Vec3& ball, const PitchMeasures& pitch, float from_line);

// A goalkeeper keeps the ball no longer than his next step begins: out of his penalty area with it by more than a metre (or behind the goal line by three), or on his feet with it for ten seconds. 0x1406EE3D0, 0x1406E5FC0
bool gives_up_ball(int32_t action, const Vec3& place, const MoveMatch& match);

// At the end of every frame of a player: where the ball that he holds is now.
void carry_ball(MatchState& state, int player, const PlayerTraits& traits, const anim::AnimationData& animation, float rate);

}  // namespace pes::match

// Whether a body clip brings a player to the ball: where he has to stand at the touch, how far his own movement would carry him by then, and whether
// the difference is small enough to be hidden in his steps. Used for every movement that is made to meet the ball.
// Source: PES2021.exe 1.01.00, 0x1406ECBB0 with 0x1406E9050, 0x1406E9800, 0x1406E8E60, 0x1406E8690, 0x1406E6AB0, 0x1406E8B70, 0x1406E8480.
// fidelity: exact against the original functions run in the emulation oracle.
#pragma once

#include <cstdint>
#include <optional>

#include "match/pitch_math.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

// How he stands and moves when the clip would begin.
struct ReachStart {
  Vec3 position;
  float facing = 0;
  Vec3 step;            // of the last frame, metres
  float body = 1.0f;    // height / 180 cm
  float rate = 54.0f;   // frames of the match per second
};

struct BallReach {
  int32_t clip = 0;
  bool mirrored = false;
  int32_t touch = 0;
  Vec3 ball;                         // at the touch
  float turn = 0;                    // of the body until then, degrees
  int32_t frames = 0;                // of the match until then
  // By how much his speed may be changed for it, km/h.
  float faster = 0, backwards = 0, slower = 0;       // ahead: speeding up, going over to back steps, slowing down
  float to_left = 0, to_right = 0, sideways_slower = 0;  // which is left and which right is probable
  // How far off the ball may be at the touch, metres in the player's axes. Without them the ball has to be where the clip has it.
  struct Margins { float ahead = 0, behind = 0, left = 0, right = 0; };
  std::optional<Margins> margins;
  std::optional<float> steady_kmh;   // he passes evenly into this speed on the way he goes, instead of into the clip's own way
  float clip_share = 0;              // with a steady speed: how much of the clip's own way he goes nevertheless, 0 to 1
  std::optional<Vec3> drift;         // he goes the clip's way and so much more in every frame, metres on the pitch
  std::optional<Vec3> ball_before;   // the ball may as well be met on its way from here to `ball`
  bool turns_at_once = false;        // at the start instead of evenly on the way: the clip leads him that way, and the changes of speed count in the axes he then has
  bool along_way = false;            // the changes of speed count along and across the way he goes, not his front
  // Where he comes to by himself and where he has to be, when the caller has worked them out.
  struct Places { Vec3 end, need; };
  std::optional<Places> places;
  // What the ball may be off beyond that change of speed, metres to his sides; the hidden rest stays in the place that is reported.
  // `to_ball`: instead of them so far towards the ball, whichever way that is.
  struct Slack { float left = 0, right = 0, to_ball = 0, ahead = 0, behind = 0; };
  Slack slack;
  float play_speed = 1.0f;
  float fade = 0.2f;                 // seconds
};

struct ReachResult {
  bool reaches = false;
  int32_t reason = 0;   // 0: reaches; 3 sideways, 4 to 6 ahead (faster, backwards, slower), 10 to 12 the same and sideways
  Vec3 place;           // where he then stands at the touch, as close to the wanted place as he gets; without height
  Vec3 change;          // of his speed that it takes, km/h in his axes, without what the slack hides
};

// Where his own movement carries him in the frames of `wanted`: by the clip, and at the steady speed; 0x1406E9050, 0x1406E9800.
// `way`: of the clip in that time, in the axes he has at its start.
Vec3 place_by_way(const Vec3& way, const BallReach& wanted, const ReachStart& from, const anim::AnimationData& animation);
Vec3 place_by_clip(const BallReach& wanted, const ReachStart& from, const anim::AnimationData& animation);
Vec3 place_at_speed(const ReachStart& from, float kmh, int32_t steps);
// The way of a clip until its touch, in the axes he has at its start; 0x1406E8690.
Vec3 clip_way(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body);
Vec3 whole_way(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body);  // until it is over; 0x1406E72A0
Vec3 way_to_exit(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body);  // until it may first be left for another one; 0x1406E7830
Vec3 way_after_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body);  // from its last touch until it is over; 0x1406E8790
Vec3 way_to_let_go(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body);  // from its last touch until it may first be left; 0x1406E8930
// From where the ball is at one touch of the clip to where it is at the next, in the same axes. 0x1406EA5A0
Vec3 way_to_next_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body);
// Where he has to stand to have the ball where the clip has it, turned that way; 0x1406E85B0.
Vec3 place_for_ball(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, const ReachStart& from, float facing, const Vec3& ball);

ReachResult reach_ball(const BallReach& wanted, const ReachStart& from, const anim::AnimationData& animation);

float clip_stride(float body);  // a clip carries small and tall players a little less far apart than their height is
// The ball seen from the player at the touch of a clip, metres in the axes he has at the start of the clip: from where he is then, or from where he began.
Vec3 ball_from_body(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body);  // 0x1406E8B70
Vec3 ball_from_start(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body); // 0x1406E8CC0
// The step a clip makes in its first frame, metres per frame of the match; 0x1406E6AB0.
Vec3 first_step(const anim::AnimationData& animation, int32_t clip, bool mirrored, float play_speed, float body, float rate);
// And in the frame of its touch.
Vec3 step_at_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float play_speed, float body, float rate);  // 0x1406E8480

}  // namespace pes::match

// Whether a body clip brings a player to the ball: where he has to stand at the touch, how far his own movement would carry him by then, and whether
// the difference is small enough to be hidden in his steps. Used for every movement that is made to meet the ball.
// Source: PES2021.exe 1.01.00, 0x1406ECBB0 with 0x1406E9050, 0x1406E9800, 0x1406E8E60, 0x1406E8690, 0x1406E6AB0, 0x1406E8B70, 0x1406E8480.
// fidelity: exact against the original functions run in the emulation oracle. The two ways of 0x1406ECBB0 that dribbling does not use stop the caller's test.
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
  float play_speed = 1.0f;
  float fade = 0.2f;                 // seconds
};

struct ReachResult {
  bool reaches = false;
  int32_t reason = 0;   // 0: reaches; 3 sideways, 4 to 6 ahead (faster, backwards, slower), 10 to 12 the same and sideways
  Vec3 place;           // where he then stands at the touch, as close to the wanted place as he gets; without height
};

ReachResult reach_ball(const BallReach& wanted, const ReachStart& from, const anim::AnimationData& animation);

float clip_stride(float body);  // a clip carries small and tall players a little less far apart than their height is
// The ball seen from the player at the touch of a clip, metres in the axes he has at the start of the clip: from where he is then, or from where he began.
Vec3 ball_from_body(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body);  // 0x1406E8B70
Vec3 ball_from_start(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body); // 0x1406E8CC0
// The step a clip makes in the frame of its touch, metres per frame of the match.
Vec3 step_at_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float play_speed, float body, float rate);  // 0x1406E8480

}  // namespace pes::match

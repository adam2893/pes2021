// When a goalkeeper in a save plays the ball, and with which parts of him.
// Source: PES2021.exe 1.01.00, the end of 0x14076ECB0 (as he begins), 0x14075FC60 with 0x1406EC430, called by 0x140772040 and 0x140772BB0 (when the clip comes to its
// touch), 0x1407536F0 (the ball is near enough).
// fidelity: the timing and the nearness exact against the original functions run in the emulation oracle, with made-up situations; the beginning behavioural, compared with recorded saves.
#pragma once

#include <cstdint>

#include "anim/animation_data.h"
#include "match/ball_parts.h"
#include "match/body_parts.h"
#include "match/save_clips.h"
#include "match/save_order.h"

namespace pes::match {

struct SaveBegins {
  SaveKind kind = SaveKind::deflects;
  int32_t clip = 0;
  bool mirrored = false;
  SaveClass wanted;
  int32_t first_step = anim::kNoClip;        // the clip of the step before it
  bool may_hold = false;                     // SaveOrder::may_hold
  bool late_block = false, penalty_shot = false;   // the order; the ball comes from the spot
  float ball_metres = 0, ball_kmh = 0;
};
// Whether he keeps a ball that his hands meet: until then it flies through him.
bool parts_as_save_begins(const SaveBegins& s, BallParts& parts);

struct SaveInTime {
  const anim::MotionInfo& info;
  SaveKind kind = SaveKind::deflects;
  int32_t clip = 0;
  bool mirrored = false, late_block = false;
  float seconds = 0, step = 0, rate = 54.0f;   // of the clip: now, in the last frame
  int32_t frame = 0, began = 0, until = 0;   // of the match; SaveOrder::until
  int32_t touched = 0;                       // frame of the last touch before the save
  struct { bool own = false; int32_t frame = 0, kind = 0; } touch;   // the last one now
  int32_t part() const;                      // that the clip meets the ball with
};
void parts_in_time(const SaveInTime& s, BallParts& parts);

// Without a contact of the bodies: is the ball where the clip means to have it? `joint`: of part(). `s.seconds`: of this frame.
bool near_enough(const SaveInTime& s, const BodyJoint& joint, const Vec3& ball);

}  // namespace pes::match

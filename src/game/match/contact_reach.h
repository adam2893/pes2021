// What a player does to another one without a recorded collision: balance lost shoulder to shoulder, a swung leg, an overhead kick.
// Source: PES2021.exe 1.01.00, 0x140844CB0 (order of the questions and the reach of the nearest opponent), 0x1406F9B70 (balance).
#pragma once

#include <array>
#include <cstdint>

#include "match/contact_judge.h"

namespace pes::match {

inline constexpr int32_t kFullBalance = 1000000;
// One frame of balance: it falls while two run shoulder to shoulder and comes back in three seconds. Below 0 he staggers.
// own_step, other_step: metres in this frame with what others pushed; way_to_other, way_to_own: directions between the two.
int32_t next_balance(int32_t balance, const Collider& own, const Collider& other, const Collision& met, const Vec3& own_step, const Vec3& other_step, float rate);

struct Upset {
  enum class Kind : uint8_t { kNone, kStagger, kFall };
  enum class Cause : uint8_t { kNone, kTangled = 1, kShove = 2, kOwnOverhead = 3, kHandInFace = 4, kPull = 5, kOtherOverhead = 6, kPushed = 7 };  // names: from the rules, probable
  Kind kind = Kind::kNone;
  int32_t cause = 0;                                   // the original's number: that of Cause, for a recorded collision how hard it was
  int32_t by = 255;                                    // 255: nobody
  bool operator==(const Upset&) const = default;
};

struct Reach {
  std::array<Vec3, 2> hands;                           // of the opponent (joints 14 and 18), metres
  bool tackles = false;                                // the opponent does
  bool pulls = false;                                  // the opponent; mark 28
  bool nimble = false;                                 // own skill 21 (probable): a hand counts from further away
  int32_t since_stagger = 255;                         // own: PlayerAction::since_stagger
  float own_speed = 0;                                 // km/h
  Vec3 foot_3, foot_6, belly, chest, head;        // own joints 3, 6, 7, 8 and 10
  Vec3 step;                                           // own, metres in this frame
  Vec3 ball_next, ball_later;                          // in 1 frame, and in frames_of(8) + 1 frames
};
// other: the nearest opponent; not for goalkeepers. result.by stays empty: the caller knows whom it asked about.
Upset reached_by(const Collider& own, const Collider& other, const Reach& reach, float rate);

}  // namespace pes::match

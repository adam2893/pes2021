#include "match/ball_pick_up.h"

#include <cmath>

#include "match/ball_reach.h"
#include "match/pitch_math.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr int32_t kAhead = 1883, kTurned = 1882, kOnTheRun = 3891, kBehindSlowly = 3892, kBehind = 99;

// How much further or nearer than in the clip the ball may be.
struct Room { float more, less; };
constexpr Room room_of(int32_t clip) { return clip == kBehindSlowly ? Room{0.8f, 0.5f} : clip == kOnTheRun ? Room{0.4f, 0.4f} : Room{1.0f, 1.0f}; }

}  // namespace

PickUp choose_pick_up(const PickUpSituation& s) {
  PickUp p;
  const auto takes = [&](int32_t clip) {
    p.clip = clip, p.touch = anim::match_frames(s.animation.info.touches.at(clip).frame, kPickUpSpeed, s.rate), p.meets = s.ball.point(p.touch + 1).position;
  };
  p.mirrored = s.left_footed;
  takes(kAhead);
  const float turn = math::turn(s.facing, direction(s.place, p.meets)), far_round = std::fabs(turn);
  if (far_round >= 90.0f) {
    const bool slow = kmh_from(level({}, s.ball.step(0, s.rate)), s.rate) < 2.5f;
    if (far_round >= 170.0f && slow) takes(static_cast<uint32_t>(s.others_time) > static_cast<uint32_t>(s.rate) ? kBehind : kBehindSlowly);
    else p.mirrored |= turn < 0.0f, takes(kTurned);
  } else if (far_round <= 20.0f && kmh_from(math::turned(s.step, -s.facing).z, s.rate) > 11.0f && level(s.place, p.meets) > 1.5f) {
    takes(kOnTheRun);
  }

  const float reach = level({}, ball_from_start(s.animation, p.clip, p.mirrored, 0, s.body)), far = level(s.place, p.meets);
  const Room room = room_of(p.clip);
  if (far > room.more + reach) p.refusal = PickUp::Refusal::too_far;
  else if (reach - room.less > far) p.refusal = PickUp::Refusal::too_near;
  else if (p.meets.y >= 0.21737187f) p.refusal = PickUp::Refusal::too_high;   // twice the ball's radius

  p.way = direction(s.place, p.meets);
  if (p.clip == kBehindSlowly) p.way = math::wrapped_degrees(p.way + 180.0f);
  float begins = p.way;                      // he faces so that the clip's own turn ends on the way to the ball
  if (p.clip == kTurned) {
    const float own = static_cast<float>(s.animation.info.turns.at(p.clip).angle) * (p.mirrored ? -1.0f : 1.0f);
    begins = wrapped_sum(s.facing, turn_between(s.facing + own, p.way));
  }
  p.place = place_for_ball(s.animation, p.clip, p.mirrored, 0, {.position = s.place, .facing = s.facing, .step = s.step, .body = s.body, .rate = s.rate}, begins, p.meets);
  if (s.others_time < p.touch) p.refusal = PickUp::Refusal::others_first;
  return p;
}

}  // namespace pes::match

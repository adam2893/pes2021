#include "match/clip_times.h"

#include <cmath>

#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

std::optional<float> facing_for_ball(const ClipTimes& now, bool left_footed, const Vec3& ball, float per_second, float fast) {
  const PlayerMovement& p = now.p;
  const MoveSituation& s = now.s;
  float side = left_footed ? -0.15000001f : 0.15000001f;
  if (const int32_t other = nearest_opponent(s, p.facing, 2.0f, 45.0f, 157.5f); other <= 21)
    side = math::turn(p.facing, direction(p.position, s.players[static_cast<size_t>(other)].position)) < 0.0f ? -0.2f : 0.2f;
  const Vec3 target = ball + math::turned({side, 0.0f, 0.0f}, direction(now.ball_in(1), now.ball_in(2)));
  const float way = direction(p.position, target), off = math::turn(p.facing, way), wide = std::fabs(off);
  if (wide > 90.0f && std::fabs(math::turn(math::direction_degrees(now.last_step()), way)) > 90.0f) return {};
  if (wide <= 5.0f) return way;
  const float most = per_second / now.rate() * 0.5f, usual = most - (most - 0.25f * most) * math::ramp_up(s.kmh, 10.0f, fast);
  return math::wrapped_degrees(p.facing + (off >= 0.0f ? 1.0f : -1.0f) * std::min(wide, usual));
}

}  // namespace pes::match

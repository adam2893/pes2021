#include "match/numbers_at_back.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"
#include "math/angle.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::Vec3;

namespace {
constexpr int32_t kNobody = 255;

// From `margin` metres before the ball back to the goal, a strip as wide as the penalty area and turned towards the goal. 0x140A8FF10
struct Strip {
  Strip(const NumbersSight& s, int32_t up)
      : ball(s.ball), back(static_cast<float>((static_cast<double>(s.ball.z) * 0.3 + 90.0) * static_cast<double>(up) * -1.0)), half(std::fabs(s.ball.z) + s.penalty_area_half_width), depth(s.goal_line) {}
  bool holds(const Vec3& place, float margin) const {
    const Vec3 v = math::turned({place.x - ball.x, place.y - ball.y, place.z - ball.z}, math::wrapped_degrees(-back));
    return v.x > -half && half > v.x && v.z > -margin && depth > v.z;
  }
  const Vec3& ball;
  float back, half, depth;
};

// The one who looks after him stands between him and the goal, near him as the ball sees it.
bool is_covered(const NumbersSight& s, const Vec3& he, const Vec3& follower) {
  const Vec3 goal{s.goal_line, 0.0f, 0.0f};  // the same goal for both sides: the original's own slip
  return level(goal, follower) <= level(goal, he) && level(s.ball, follower) <= level(s.ball, he) && angle(direction(s.ball, he), direction(s.ball, follower)) <= 25.0f;
}
}  // namespace

void count_at_back(const NumbersSight& s, NumbersAtBack& memory) {
  const bool touched = s.who_has_ball != kNobody;
  for (auto& he : memory.counts_on)
    for (int8_t& frames : he) frames = touched && frames != 0 ? static_cast<int8_t>(frames - 1) : int8_t{0};
  const auto second = static_cast<int8_t>(s.rate + 0.5f);
  for (size_t side = 0; side < 2; ++side) {
    const Strip strip(s, s.up[side]);
    int32_t own = 0, others = 0;
    for (size_t p = 0; p < s.men.size(); ++p) {
      const NumbersSight::Man& man = s.men[p];
      if (!man.on_pitch) continue;
      auto& [attacks, defends] = memory.counts_on[p];
      if (p / 11 == side) {
        const bool counts = strip.holds(man.place, 2.0f) && s.goalkeeper[side] != static_cast<int32_t>(p % 11);
        if (defends > 0) ++own;
        else if (counts) ++own, defends = second;
        continue;
      }
      if (static_cast<int32_t>(p) == s.who_has_ball || man.gets_pass || attacks > 0) {
        ++others;
        continue;
      }
      const bool follower = man.follower < 22;
      if (strip.holds(man.place, 2.0f) || (strip.holds(man.place, 5.0f) && !(follower && is_covered(s, man.place, s.men[static_cast<size_t>(man.follower)].place)))) ++others, attacks = second;
    }
    const int32_t level = s.attack_level[side];
    const int32_t margin = (level < 0 || level > 2 ? 0 : level == 2 ? 1 : 2) + (memory.outnumbered[side] != 0 ? 1 : 0);
    memory.outnumbered[side] = own <= 3 ? own < others + margin : own <= 5 && own < others + margin - 1;
  }
}

}  // namespace pes::match

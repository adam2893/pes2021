// The net of a goal: what it does to a ball inside the goal, and to one that falls on it from outside.
// Ports 0x1404AA790 with the faces of the net (0x1404AA610, 0x1404BECE0), the test of one face (0x140A93A70) and the choice of the goal
// (0x140456290).
// fidelity: exact against the original function run in the emulation oracle (docs/me/slice-a.md has the numbers and the limits).
// Not ported: the cloth that is drawn. The ball never feels it.
#pragma once

#include <array>
#include <optional>
#include <span>

#include "match/ball_path.h"
#include "match/pitch_measures.h"
#include "math/vector.h"

namespace pes::match {
using math::Vec3;

class GoalNet {
 public:
  struct Motion {
    Vec3 position, velocity, angular_momentum;
  };

  explicit GoalNet(const PitchMeasures& pitch);
  // False when the ball is not at the net; its motion has to stay as it was then.
  bool touch(Motion& ball, GoalSide side, float steps_per_second) const;

 private:
  struct Face {
    std::array<Vec3, 3> corners;
    Vec3 normal;
    std::optional<float> met(const Vec3& from, const Vec3& way) const;
  };
  float half_width_, height_, front_, back_at_top_;  // front: the plane of the posts, back: under the bar's height
  std::array<Face, 48> inside_;
  std::array<Face, 32> outside_;
};

}  // namespace pes::match

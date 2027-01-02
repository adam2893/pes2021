// Sizes of the pitch and its goals in metres. x runs along the pitch and z across it, both from the middle.
#pragma once

#include <cmath>

#include "math/vector.h"

namespace pes::match {

struct GoalFrame {
  float line = 0;        // from the middle of the pitch: half its length
  float half_width = 0;  // between the posts
  float height = 0;
  float bar_thickness = 0, post_thickness = 0;
};

struct PitchMeasures {
  GoalFrame goal;
  float half_width = 0;
  float goal_area_x = 0, goal_area_half_width = 0;        // where the area begins, and how far it reaches to both sides
  float penalty_area_x = 0, penalty_area_half_width = 0;
  float net_height = 0, net_back_at_top = 0, net_back_at_ground = 0;  // the backs as x
  float middle = 0;                                       // half the side of the square that counts as the middle of the pitch
  float penalty_mark_x = 0;
};

// The place, or the nearest one so many metres inside the lines. 0x140A544D0
inline math::Vec3 within(math::Vec3 place, const PitchMeasures& pitch, float metres) {
  const float line = pitch.goal.line - metres, half = pitch.half_width - metres;
  if (std::fabs(place.x) > line) place.x = std::copysign(line, place.x);
  if (std::fabs(place.z) > half) place.z = std::copysign(half, place.z);
  return place;
}

}  // namespace pes::match

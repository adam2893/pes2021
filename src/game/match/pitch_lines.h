// Lines and lanes on the pitch, as many rules measure them.
// Source: PES2021.exe 1.01.00, 0x140A90D30, 0x140A90D80, 0x140A90FD0, 0x140A8FF10, 0x1406F6CE0.
// fidelity: exact against the original functions run in the emulation oracle, as parts of the rules that use them.
#pragma once

#include <optional>
#include <utility>

#include "match/pitch_math.h"
#include "match/pitch_measures.h"

namespace pes::match {

// Where two ways cross, each from its first place to its second; nothing when they do not. 0x140A90D30
std::optional<Vec3> crossing(const Vec3& a, const Vec3& a_end, const Vec3& b, const Vec3& b_end);
// The same, but ways that only touch each other do not cross, and the place has a height. 0x140A90D80 with 0x140A900E0
std::optional<Vec3> ways_cross(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d);
// Where a way comes closest to a place, seen from above, and not below the ground; nothing when that is beyond one of its ends. 0x140A90FD0
std::optional<Vec3> foot_on(const Vec3& a, const Vec3& b, const Vec3& place);
// The shares of the way from a to b at which it enters and leaves the circle; may lie outside of it. 0x140A907C0
std::optional<std::pair<float, float>> circle_crossings(const Vec3& a, const Vec3& b, const Vec3& centre, float radius);
// Whether a place lies in a lane that begins somewhere, or `back` metres before it, and goes one way. 0x140A8FF10
bool in_lane(const Vec3& place, const Vec3& from, float way, float half_width, float length, float back = 0.0f);
// Where somebody is who may have run across the line of a goal: 0 on the pitch, 1 in the goal, 2 beside or behind it. `before`: what he was; he counts as beside the goal, or in it again, only once he
// is a metre further. 0x1406F6CE0
int32_t behind_goal_line(int32_t before, const Vec3& at, const PitchMeasures& pitch);

// Which of the 33 strips of two metres a place is in, counted from the touch line at +z. 0x140A71560
inline constexpr int kStrips = 33;
int strip_of(const PitchMeasures& pitch, float z);

}  // namespace pes::match

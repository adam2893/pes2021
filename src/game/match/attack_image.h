// What the man with the ball has in mind: the kind of attack he pictures to himself, and where it leads him. His picture lasts for many frames; what he does with the ball (holder_choice.h) goes by it.
// Source: PES2021.exe 1.01.00, 0x14211D710 with 0x14211D9C0, 0x14211E2D0, 0x14211E210 and 0x14211E650. The names of the plans are those of the original's classes (ImageUnitBasic ... ImageUnitBackDFLine);
// what the numbers of the routes and the bits of a man's traits stand for is probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (holder_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/holder_ground.h"
#include "match/holder_mates.h"
#include "match/holder_sight.h"
#include "match/holder_space.h"

namespace pes::match {

enum class AttackPlan : int32_t { basic, breakthrough, middle_shot, curve_shot, pass_through, cross, long_ball, side_change, pass_from_goal, behind_line };
// Where a plan leads him.
enum class Route : int32_t { none, to_goal, forwards, to_side, to_goal_line, to_left_corner, to_right_corner, to_goal_too, to_mate };

struct AttackImage {
  AttackPlan plan = AttackPlan::basic;
  int32_t frames = 0;                        // since the route changed last
  Vec3 began;                                // where he was then
  Vec3 aim;
  float way = 0;                             // that he wants to go for it now, degrees
  Route route = Route::forwards, before = Route::forwards;
  int32_t mate = kNobodyInShape;             // whom the plan is for, if it is for one
  float turn = 0, turn_from_attack = 0;      // from the way that he dribbles to `way`, and to the attack's
  int32_t blocked = false;                      // he is pressed, or cannot dribble where he wants to
  int32_t free = false;                         // hardly anybody is on his way
  int32_t on_way = 0;                        // so many of the others are
  // What the single plans remember.
  Route basic_route = Route::forwards, curve_route = Route::forwards;
  int32_t through_clear = false, through_behind = false;      // nobody is before him in the next second; and the man to get the pass is behind the line already
  int32_t cross_clear = false;
  int32_t through_to = kNobodyInShape, long_to = kNobodyInShape, side_to = kNobodyInShape, behind_to = kNobodyInShape;
};

// What he has seen in this frame, or in one of the last.
struct HolderView {
  const HolderSight& sight;
  const Holder& he;
  const HolderMoment& moment;
  const Mates& mates;
  const HolderSpace& space;
  const DefenceLine& line;
  const std::array<PlaceWorth, kShapeMen>& worth;
  const ShotZones& zones;
  bool pressed = false;
  AttackStage stage = AttackStage::keeps_ball;
  bool chance = false;                       // has_chance()
  const Surroundings& room() const { return space.mine(); }
};
// `dribbles`: the way of the dribble that he has chosen for the case that he does nothing else. Not at a restart.
void renew_image(AttackImage& image, const HolderView& view, std::optional<float> dribbles);

// A rectangle of the pitch, without its edges. 0x140698950
struct PitchZone {
  float x = 0, z = 0, length = 0, width = 0;
  bool holds(const Vec3& place) const { return place.x > x - length * 0.5f && length * 0.5f + x > place.x && place.z > z - width * 0.5f && width * 0.5f + z > place.z; }
};
PitchZone middle_lane(const PitchMeasures& pitch);               // the middle third of its width, over the whole length
PitchZone attacking_third(const PitchMeasures& pitch, float up);
PitchZone corner_zone(const PitchMeasures& pitch, float up, bool right);   // from where one crosses; `right` as he sees it who attacks (probable)

}  // namespace pes::match

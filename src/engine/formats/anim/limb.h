// Legs and arms bent so that a foot or hand is where it should be, and points of the foot.
// Source: PES2021.exe 1.01.00, 0x141B27F20 (HumanLegIk) and 0x141B25970 (HumanArmLIk, HumanArmRIk) with 0x1415C0390, and 0x141B2AE20 (HumanLookAtIk). fidelity: behavioural; checked against joints of
// recorded matches (docs/me/slice-c.md).
//
// Places are seen from the root, metres for a body of normal size. `spot`: a point of the foot from its ankle, in the axes of the game's foot joint: x to the toes
// (and down at rest), y up, z to the right.
#pragma once
#include "formats/anim/clip.h"

namespace pes::anim {

Point hip_of(const Pose& pose, const Skeleton& skeleton, bool left);  // where the leg begins
Point foot_point(const Pose& pose, const Skeleton& skeleton, bool left, const Point& spot);
// Turns thigh and shin so that `spot` comes to `target`, or as near as the leg reaches; the foot keeps its angle to the shin and the knee its side. `share`: how much
// of that shows, 0 to 1.
void lead_foot(Pose& pose, const Skeleton& skeleton, bool left, const Point& target, const Point& spot, float share);
// The same for upper arm and forearm: the wrist comes to `target`; the hand keeps its angle to the forearm and the elbow its side.
void lead_hand(Pose& pose, const Skeleton& skeleton, bool left, const Point& target, float share);
// Turns the pelvis to the left (above 0) or right while both ankles stay where they are. The knee of the side that he turns to goes along.
void turn_pelvis(Pose& pose, const Skeleton& skeleton, float radians);
// He leans sideways: the pelvis with everything above it, a little lower the farther he leans. The leg he leans away from stays a bit upright, and its foot does not go into the ground.
// Source: 0x141B29550 (HumanSlantIk); its numbers are the same in all 22 layers of a running match.
void lean(Pose& pose, const Skeleton& skeleton, float degrees);
// A wide stance: the hips go by `hips`, each ankle by `apart` to its own side from where it was, not into the ground. `share`: how much of that shows.
// Source: 0x141B2D690 (HumanModifyLowerIk) as far as the wide stance uses it.
void stand_wide(Pose& pose, const Skeleton& skeleton, const Point& hips, float apart, float share);

}  // namespace pes::anim

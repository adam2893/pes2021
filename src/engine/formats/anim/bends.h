// Whole degrees by which parts of the body are turned in front of what a clip gives them: arms that give way to the ball, a trunk that leans back.
// Source: PES2021.exe 1.01.00, the layer AnimModifyPlugin (0x141B17910, 0x141B17960). fidelity: exact, bit for bit, for the parts named here
// (src/tools/me/bend_check.py: 1,400 made-up postures with all their angles). The original has 25 angles; three that lean the trunk sideways are not here, nothing in the port sets them.
#pragma once
#include <array>

#include "formats/anim/clip.h"

namespace pes::anim {

// Each about a fixed axis of the bone as it lies in the body at rest (RestTurns); the name says where a positive angle takes it.
struct Bends {
  float hips_back = 0, belly_back = 0, chest_back = 0, neck_back = 0, head_back = 0;  // the legs stay when the hips lean
  float turned = 0;           // hips, belly and chest each about his length, positive to his right
  struct Arm {
    float ahead = 0, up = 0;  // the upper arm
    float turned = 0;         // about its length; which way is not established
    float closed = 0;         // the elbow; it does not open beyond the straight arm
    struct Hand { float turned = 0, ahead = 0, up = 0; } hand;
  };
  std::array<Arm, 2> arms;    // left, right
};

Pose bent(Pose pose, const RestTurns& rest, const Bends& bends);

}  // namespace pes::anim

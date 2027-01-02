// The bends of arms and trunk (formats/anim/bends.h) for bend_check.py and match_port_test. Tools only.
#include <array>
#include <span>

#include "formats/anim/bends.h"
#include "port_memory.h"

// Blocks: the 20 turns at rest, the 25 angles in the original's order in degrees, the 20 turns of the pose.
void run_bend(std::span<const PortBlock> b) {
  using namespace pes::anim;
  RestTurns rest;
  std::array<float, 25> a;
  Pose pose;
  Memory(b[0], false)(0, rest), Memory(b[1], false)(0, a), Memory(b[2], false)(0, pose.turns);
  const auto arm = [&](size_t hand, size_t upper) {
    return Bends::Arm{.ahead = a[upper + 1], .up = a[upper + 2], .turned = a[upper], .closed = a[hand + 3], .hand = {.turned = a[hand], .ahead = a[hand + 1], .up = a[hand + 2]}};
  };
  pose = bent(pose, rest, {.hips_back = a[0], .belly_back = a[3], .chest_back = a[6], .neck_back = a[23], .head_back = a[24], .turned = a[1], .arms = {arm(9, 13), arm(16, 20)}});
  Memory(b[2], true)(0, pose.turns);
}

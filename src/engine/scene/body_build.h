// The build of a player: how his height, weight and the fourteen sliders of the player editor change the size of his bones.
// Evidence: rules and lists read in the program; height, weight and sliders of three men drawn in a captured match are found again, all three without a
// difference, in the game's own Player.bin and PlayerAppearance.bin (docs/gfx/plan.md, G4). Compared with the program's own code in the emulation oracle
// (src/tools/oracle/spec_player_joints.py, tests/engine/player_joints_golden_test.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "formats/anim/rotation.h"
#include "formats/skl/skl.h"

namespace pes::scene {

// In the order of PlayerAppearance.bin.
enum Slider : size_t { neck_length, neck_thickness, shoulder, shoulder_width, chest_size, waist, arm_length, arm_thickness, thigh_thickness, calf, leg_length, head_length, head_width, head_depth, kSliders };

struct Build {
  float height = 180;  // centimetres
  float weight = 0;    // -1 to 1: from the lightest over the usual to the heaviest man of his height
  std::array<float, kSliders> sliders{};  // -1 to 1, seven steps each way
};

float weight_for(float height, float kilograms);  // Build::weight
std::array<float, kSliders> sliders_of(std::span<const uint8_t, 8> row);  // from the bytes 4 to 11 of a row of PlayerAppearance.bin

// What the build does to each bone of the skeleton, along the bone's own axes. Empty lists: nothing.
struct Figure {
  float size = 1;                    // of the whole man
  std::vector<anim::Point> carries;  // by how much the places of the bones that hang on it move away
  std::vector<anim::Point> drawn;    // the size in which the bone itself is drawn
  std::vector<anim::Point> grow;     // for HelperBones::follow
};
Figure figure_of(const Build& build, const skl::Skeleton& body);  // throws std::runtime_error when a bone is missing

}  // namespace pes::scene

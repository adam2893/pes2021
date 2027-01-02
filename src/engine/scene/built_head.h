// Heads that the original puts together from parts, for everybody who has no model of his own (nine of ten players): which hair and
// which colours. The face itself: built_face.h.
#pragma once
#include <cstdint>
#include <span>
#include <string>

#include "formats/fmdl/fmdl.h"

namespace pes::scene {

using AppearanceRow = std::span<const uint32_t, 14>;  // the numbers behind a player's own in PlayerAppearance.bin

// The files of somebody's hair, below face/edithair: the folder of the model, the picture on the scalp, the picture of the strands (empty: a shaved head has
// none) and the name that the other pictures of the scalp begin with.
struct Hair {
  std::string model, scalp, strands, wave;
  bool operator==(const Hair&) const = default;
};
// As at 0x141AD9BF0. Numbers that no hair has give the original's usual one.
Hair hair_of(AppearanceRow);

// What the materials of the hair get, as at 0x141A7CF90. `band`: of a cloth in long hair.
struct HairColours { fmdl::Float4 colour, screen, multiply, band; };
HairColours hair_colours(AppearanceRow);
int eye_colour(AppearanceRow);  // 0 to 10; of those with a model of their own too

}  // namespace pes::scene

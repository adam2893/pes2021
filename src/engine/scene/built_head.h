// Heads that the original puts together from parts, for everybody who has no model of his own (nine of ten players). So far: which hair.
#pragma once
#include <cstdint>
#include <span>
#include <string>

namespace pes::scene {

// The files of somebody's hair, below face/edithair: the folder of the model, the picture on the scalp, the picture of the strands (empty: a shaved head has
// none) and the name that the other pictures of the scalp begin with.
struct Hair {
  std::string model, scalp, strands, wave;
  bool operator==(const Hair&) const = default;
};
// From the fourteen numbers behind a player's own in the table of appearances, as at 0x141AD9BF0. Numbers that no hair has give the original's usual one.
Hair hair_of(std::span<const uint32_t, 14> appearance);

}  // namespace pes::scene

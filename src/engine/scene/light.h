// The light of a stadium, read from its light package: settings by the hour, and how light becomes a picture. What each field does and which questions are open:
// docs/formats/light.md.
#pragma once
#include <memory>
#include <string>

#include "scene/stadium.h"

namespace pes::scene {

// `stadium`: e.g. "st002", mounted by stadium(). Null when the game files at hand have no such light or lack a program of it.
std::shared_ptr<const Finish> finish_of(Assets& assets, const std::string& stadium, const Occasion& occasion);

}  // namespace pes::scene

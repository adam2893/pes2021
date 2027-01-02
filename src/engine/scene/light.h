// The light of a stadium, read from its light package: settings by the hour, and how light becomes a picture. What each field does and which questions are open:
// docs/formats/light.md.
#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "formats/fox2/fox2.h"
#include "scene/stadium.h"

namespace pes::scene {

// The scene file of the stadium's light, e.g. of "st002", mounted by stadium(). None when the game files at hand have no such file.
std::optional<fox2::File> light_file(Assets& assets, const std::string& stadium, const Occasion& occasion);
// The time of day, in hours, for which the sun of such a match is counted.
std::optional<double> clock_of(const fox2::File& file, const Occasion& occasion);

// The lamps that burn in such a match. Every number is as the original hands it to its programs (all 374 lamps of two captured pictures, to one in a million).
std::vector<Lamp> lamps_of(const fox2::File& file, const Occasion& occasion);

// How bright what shines by itself is in such a match; it takes the place of the number in the material.
struct Shine { float screens = 0, boards = 0, adverts = 0; };
std::optional<Shine> shine_of(const fox2::File& file, const Occasion& occasion);

// `stadium`: e.g. "st002", mounted by stadium(). Null when the game files at hand have no such light or lack a program of it.
std::shared_ptr<const Finish> finish_of(Assets& assets, const std::string& stadium, const Occasion& occasion);

}  // namespace pes::scene

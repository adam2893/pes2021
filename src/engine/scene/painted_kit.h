// A kit that the original paints itself: one picture from white patterns, each in its own colour over those before it (0x1419E1750), and its letters and digits,
// white too, in theirs. Described in docs/formats/kit.md.
#pragma once
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "formats/kit/kit.h"
#include "scene/scene.h"

namespace pes::scene {

// `file`: a picture of the folder uniform/edit by its name; null when there is none, and the layer is then passed over.
using PatternFile = std::function<Picture(const std::string& name)>;
Picture painted(std::span<const kit::Layer> layers, const PatternFile& file);   // 1024 x 1024, without gaps
Picture coloured(const kit::Layer& letters, const PatternFile& file);           // as opaque as the file; null without it
// Blue, green, red and opacity of every point as a picture with every smaller size down to one point, each the middle of four.
Picture with_levels(uint32_t width, uint32_t height, std::vector<uint8_t> bgra);

}  // namespace pes::scene

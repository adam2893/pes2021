// Name and numbers of a shirt and the number on the shorts: one picture put together from the sheets of letters and digits, as the original does it, and where
// that picture lies on the clothes. Described in docs/formats/kit.md; the renderer does the drawing.
#pragma once
#include <array>
#include <vector>

#include "formats/kit/kit.h"
#include "scene/letters.h"
#include "scene/scene.h"

namespace pes::scene {

struct Sheets { Picture back, chest, leg, name, name_more; };  // digits and letters of a kit; name_more: with accents, or null

// 1600 x 256: the name from 0 to 0.64 across, the number of the back to 0.88, that of the chest above the small badge in the rest. `name`: may be empty.
std::shared_ptr<const Marking> shirt_marking(const kit::Kit& kit, const Sheets& sheets, int number, const std::vector<const Letter*>& name);
// 128 x 128: the number alone. Null when the kit has none.
std::shared_ptr<const Marking> shorts_marking(const kit::Kit& kit, const Sheets& sheets, int number);

}  // namespace pes::scene

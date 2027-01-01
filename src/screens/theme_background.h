// The footballers and the coloured rings that the title and the main menu share, in the pictures of a theme.
// Evidence: FINDINGS 2026-12-28 (three menu screens), 2027-01-01 (themes).
#pragma once
#include <cstdint>
#include <string>

#include "ui/library.h"
#include "ui/scene.h"

namespace pes::screens {

// `pictures`: the number in the name of the theme's package, 0 for the game's own. The original draws lots for the other two.
struct Background {
  int pictures = 0, footballer = 0, colours = 1;   // colours: 0 or 1
  int footballers() const { return pictures ? 5 : 4; }   // the package of the game's own theme holds a fifth, which never comes
};

void open_background(ui::Library& lib, int pictures);
// `rings` and `player`: the parts that hold the two layouts; `label`: their movement.
void show_background(ui::Scene& s, const std::string& rings, const std::string& player, const Background& b, const char* label, uint32_t now);

}  // namespace pes::screens
